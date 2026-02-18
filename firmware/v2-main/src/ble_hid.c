/**
 * @file ble_hid.c
 * @brief V2 Bionic Palate — BLE HID Mouse Emulation
 *
 * Implements a Bluetooth Low Energy Human Interface Device (HID) service
 * that presents the palate device as a standard wireless mouse to any
 * BLE-capable host (Windows, macOS, Linux, Android, iOS).
 *
 * HID Report format: 8 bytes
 *   [0] Report ID
 *   [1] Buttons (bit 0=left, 1=right, 2=middle)
 *   [2] X delta (signed 8-bit, relative)
 *   [3] Y delta (signed 8-bit, relative)
 *   [4] Wheel delta (signed 8-bit)
 *   [5-7] Reserved
 *
 * Copyright (c) 2026 V2 Bionic Palate Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/services/bas.h>
#include <zephyr/settings/settings.h>
#include "include/v2_bionic_palate.h"

LOG_MODULE_REGISTER(ble_hid, LOG_LEVEL_INF);

/* ── State ───────────────────────────────────────────────── */
static struct bt_conn *current_conn;
static bool hid_notifications_enabled;

/* ── HID Report Map ──────────────────────────────────────── */
/* Describes this device as a 3-button relative mouse with scroll wheel */
static const uint8_t hid_report_map[] = {
	0x05, 0x01,        /* Usage Page (Generic Desktop) */
	0x09, 0x02,        /* Usage (Mouse) */
	0xA1, 0x01,        /* Collection (Application) */
	0x09, 0x01,        /*   Usage (Pointer) */
	0xA1, 0x00,        /*   Collection (Physical) */

	/* Buttons (3 bits) */
	0x05, 0x09,        /*     Usage Page (Button) */
	0x19, 0x01,        /*     Usage Minimum (Button 1) */
	0x29, 0x03,        /*     Usage Maximum (Button 3) */
	0x15, 0x00,        /*     Logical Minimum (0) */
	0x25, 0x01,        /*     Logical Maximum (1) */
	0x75, 0x01,        /*     Report Size (1) */
	0x95, 0x03,        /*     Report Count (3) */
	0x81, 0x02,        /*     Input (Data, Variable, Absolute) */

	/* Padding (5 bits to fill byte) */
	0x75, 0x05,        /*     Report Size (5) */
	0x95, 0x01,        /*     Report Count (1) */
	0x81, 0x03,        /*     Input (Constant) */

	/* X, Y movement (signed 8-bit relative) */
	0x05, 0x01,        /*     Usage Page (Generic Desktop) */
	0x09, 0x30,        /*     Usage (X) */
	0x09, 0x31,        /*     Usage (Y) */
	0x15, 0x81,        /*     Logical Minimum (-127) */
	0x25, 0x7F,        /*     Logical Maximum (127) */
	0x75, 0x08,        /*     Report Size (8) */
	0x95, 0x02,        /*     Report Count (2) */
	0x81, 0x06,        /*     Input (Data, Variable, Relative) */

	/* Scroll wheel (signed 8-bit relative) */
	0x09, 0x38,        /*     Usage (Wheel) */
	0x15, 0x81,        /*     Logical Minimum (-127) */
	0x25, 0x7F,        /*     Logical Maximum (127) */
	0x75, 0x08,        /*     Report Size (8) */
	0x95, 0x01,        /*     Report Count (1) */
	0x81, 0x06,        /*     Input (Data, Variable, Relative) */

	0xC0,              /*   End Collection (Physical) */
	0xC0,              /* End Collection (Application) */
};

/* ── HID Report Storage ──────────────────────────────────── */
static uint8_t hid_input_report[HID_REPORT_SIZE];
static uint8_t hid_protocol_mode = 0x01; /* Report protocol (not Boot) */

/* ── GATT Read Callbacks ─────────────────────────────────── */
static ssize_t read_report_map(struct bt_conn *conn,
			       const struct bt_gatt_attr *attr,
			       void *buf, uint16_t len, uint16_t offset)
{
	return bt_gatt_attr_read(conn, attr, buf, len, offset,
				 hid_report_map, sizeof(hid_report_map));
}

static ssize_t read_input_report(struct bt_conn *conn,
				 const struct bt_gatt_attr *attr,
				 void *buf, uint16_t len, uint16_t offset)
{
	return bt_gatt_attr_read(conn, attr, buf, len, offset,
				 hid_input_report, sizeof(hid_input_report));
}

static ssize_t read_protocol_mode(struct bt_conn *conn,
				  const struct bt_gatt_attr *attr,
				  void *buf, uint16_t len, uint16_t offset)
{
	return bt_gatt_attr_read(conn, attr, buf, len, offset,
				 &hid_protocol_mode, sizeof(hid_protocol_mode));
}

static ssize_t write_protocol_mode(struct bt_conn *conn,
				   const struct bt_gatt_attr *attr,
				   const void *buf, uint16_t len,
				   uint16_t offset, uint8_t flags)
{
	if (len != 1) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
	}
	hid_protocol_mode = ((const uint8_t *)buf)[0];
	return len;
}

/* ── CCCD Changed (notifications enable/disable) ─────────── */
static void input_ccc_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
	hid_notifications_enabled = (value == BT_GATT_CCC_NOTIFY);
	LOG_INF("HID notifications %s",
		hid_notifications_enabled ? "enabled" : "disabled");
}

/* ── HID Information (mandatory characteristic) ──────────── */
static const uint8_t hid_info[] = {
	0x11, 0x01,  /* HID version 1.11 */
	0x00,        /* Country code: Not localized */
	0x02,        /* Flags: Normally connectable */
};

static ssize_t read_hid_info(struct bt_conn *conn,
			     const struct bt_gatt_attr *attr,
			     void *buf, uint16_t len, uint16_t offset)
{
	return bt_gatt_attr_read(conn, attr, buf, len, offset,
				 hid_info, sizeof(hid_info));
}

/* ── GATT Service Definition ─────────────────────────────── */
BT_GATT_SERVICE_DEFINE(hid_svc,
	/* Primary Service: HID */
	BT_GATT_PRIMARY_SERVICE(BT_UUID_HIDS),

	/* HID Information */
	BT_GATT_CHARACTERISTIC(BT_UUID_HIDS_INFO,
			       BT_GATT_CHRC_READ,
			       BT_GATT_PERM_READ_ENCRYPT,
			       read_hid_info, NULL, NULL),

	/* Report Map */
	BT_GATT_CHARACTERISTIC(BT_UUID_HIDS_REPORT_MAP,
			       BT_GATT_CHRC_READ,
			       BT_GATT_PERM_READ_ENCRYPT,
			       read_report_map, NULL, NULL),

	/* Protocol Mode */
	BT_GATT_CHARACTERISTIC(BT_UUID_HIDS_PROTOCOL_MODE,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE_WITHOUT_RESP,
			       BT_GATT_PERM_READ_ENCRYPT | BT_GATT_PERM_WRITE_ENCRYPT,
			       read_protocol_mode, write_protocol_mode, NULL),

	/* Input Report (mouse data — notifiable) */
	BT_GATT_CHARACTERISTIC(BT_UUID_HIDS_REPORT,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_READ_ENCRYPT,
			       read_input_report, NULL, NULL),
	BT_GATT_CCC(input_ccc_changed,
		     BT_GATT_PERM_READ_ENCRYPT | BT_GATT_PERM_WRITE_ENCRYPT),

	/* Report Reference descriptor for the Input Report */
	BT_GATT_DESCRIPTOR(BT_UUID_HIDS_REPORT_REF,
			   BT_GATT_PERM_READ_ENCRYPT,
			   NULL, NULL,
			   (&(uint8_t[2]){0x00, 0x01})), /* ID=0, Type=Input */

	/* HID Control Point (mandatory) */
	BT_GATT_CHARACTERISTIC(BT_UUID_HIDS_CTRL_POINT,
			       BT_GATT_CHRC_WRITE_WITHOUT_RESP,
			       BT_GATT_PERM_WRITE_ENCRYPT,
			       NULL, NULL, NULL),
);

/* ── Connection Callbacks ────────────────────────────────── */
static void connected_cb(struct bt_conn *conn, uint8_t err)
{
	if (err) {
		LOG_ERR("Connection failed (err 0x%02x)", err);
		return;
	}

	current_conn = bt_conn_ref(conn);
	LOG_INF("Connected as HID mouse");

	haptic_click(HAPTIC_CONNECT_DURATION_MS);
}

static void disconnected_cb(struct bt_conn *conn, uint8_t reason)
{
	LOG_INF("Disconnected (reason 0x%02x)", reason);

	if (current_conn) {
		bt_conn_unref(current_conn);
		current_conn = NULL;
	}
	hid_notifications_enabled = false;
}

static void security_changed_cb(struct bt_conn *conn, bt_security_t level,
				enum bt_security_err err)
{
	if (err) {
		LOG_ERR("Security change failed (err %d)", err);
	} else {
		LOG_INF("Security level: %d", level);
	}
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected = connected_cb,
	.disconnected = disconnected_cb,
	.security_changed = security_changed_cb,
};

/* ── Advertising Data ────────────────────────────────────── */
static const struct bt_data ad[] = {
	BT_DATA_BYTES(BT_DATA_FLAGS,
		      (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
	BT_DATA_BYTES(BT_DATA_UUID16_ALL,
		      BT_UUID_16_ENCODE(BT_UUID_HIDS_VAL),
		      BT_UUID_16_ENCODE(BT_UUID_BAS_VAL)),
};

static const struct bt_data sd[] = {
	BT_DATA(BT_DATA_NAME_COMPLETE, "Bionic_Palate_V2", 16),
};

/* ── Public API ──────────────────────────────────────────── */

int ble_hid_send(const hid_report_t *report)
{
	if (!current_conn || !hid_notifications_enabled) {
		return -ENOTCONN;
	}

	/* Pack report into wire format */
	hid_input_report[0] = report->buttons & 0x07;
	hid_input_report[1] = (uint8_t)report->x;
	hid_input_report[2] = (uint8_t)report->y;
	hid_input_report[3] = (uint8_t)report->wheel;

	/* Notify connected host */
	return bt_gatt_notify(current_conn,
			      &hid_svc.attrs[8], /* Input Report characteristic */
			      hid_input_report,
			      4);
}

int ble_hid_init(void)
{
	int err;

	/* Enable Bluetooth */
	err = bt_enable(NULL);
	if (err) {
		LOG_ERR("Bluetooth enable failed (err %d)", err);
		return err;
	}

	/* Load bonding information from NVS */
	if (IS_ENABLED(CONFIG_SETTINGS)) {
		settings_load();
	}

	/* Start advertising */
	err = bt_le_adv_start(BT_LE_ADV_CONN, ad, ARRAY_SIZE(ad),
			      sd, ARRAY_SIZE(sd));
	if (err) {
		LOG_ERR("Advertising start failed (err %d)", err);
		return err;
	}

	LOG_INF("BLE HID advertising started as \"Bionic_Palate_V2\"");
	return 0;
}
