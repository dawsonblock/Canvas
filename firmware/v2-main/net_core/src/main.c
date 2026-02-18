/**
 * @file main.c
 * @brief V2 Bionic Palate — Network Core (BLE Controller)
 *
 * Runs on the nRF5340 network processor. Responsibilities:
 *   - Manage BLE radio and link layer
 *   - Handle Bluetooth encryption/pairing at the controller level
 *   - Maintain connection parameters (low-latency for HID)
 *   - Schedule radio transmissions
 *   - Forward HID reports received from app core via IPC → BLE air
 *
 * The network core runs a minimal HCI controller; the BLE host stack
 * (GATT, HID service, etc.) lives on the application core.
 *
 * Copyright (c) 2026 V2 Bionic Palate Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci_raw.h>
#include <zephyr/ipc/ipc_service.h>
#include <zephyr/device.h>

LOG_MODULE_REGISTER(net_core, LOG_LEVEL_INF);

/* ── IPC Endpoint (receive HID reports from app core) ────── */
static struct ipc_ept hid_ept;
static volatile bool ipc_bound;

static void ipc_ept_bound(void *priv)
{
	LOG_INF("IPC endpoint bound to application core");
	ipc_bound = true;
}

static void ipc_ept_recv(const void *data, size_t len, void *priv)
{
	/*
	 * Receive packed HID report from app core:
	 *   [0] buttons  [1] x  [2] y  [3] wheel
	 *
	 * In HCI raw mode the app core drives the host stack directly,
	 * so we don't need to re-process HID here. This channel is
	 * reserved for future net-core-side processing if needed
	 * (e.g. radio parameter tuning based on report rate).
	 */
	if (len >= 4) {
		const uint8_t *buf = (const uint8_t *)data;
		LOG_DBG("HID via IPC: btn=0x%02x x=%d y=%d w=%d",
			buf[0], (int8_t)buf[1], (int8_t)buf[2],
			(int8_t)buf[3]);
	}
}

static struct ipc_ept_cfg hid_ept_cfg = {
	.name = "hid_report",
	.cb = {
		.bound = ipc_ept_bound,
		.received = ipc_ept_recv,
	},
};

/* ── IPC Initialisation ──────────────────────────────────── */
static int ipc_init(void)
{
	const struct device *ipc_dev =
		DEVICE_DT_GET(DT_NODELABEL(ipc0));

	if (!device_is_ready(ipc_dev)) {
		LOG_ERR("IPC device not ready");
		return -ENODEV;
	}

	int err = ipc_service_open_instance(ipc_dev);
	if (err && err != -EALREADY) {
		LOG_ERR("IPC open failed (err %d)", err);
		return err;
	}

	err = ipc_service_register_endpoint(ipc_dev, &hid_ept, &hid_ept_cfg);
	if (err) {
		LOG_ERR("IPC endpoint register failed (err %d)", err);
		return err;
	}

	return 0;
}

/* ── Main ────────────────────────────────────────────────── */
int main(void)
{
	int err;

	LOG_INF("===========================================");
	LOG_INF(" V2 Bionic Palate — Network Core");
	LOG_INF("===========================================");

	/* Initialise BLE HCI controller (raw mode) */
	static const struct device *hci_dev;
	err = bt_enable_raw(&hci_dev);
	if (err) {
		LOG_ERR("BLE HCI raw enable failed (err %d)", err);
		return err;
	}
	LOG_INF("BLE controller initialised (HCI raw mode)");

	/* Open IPC channel to application core */
	err = ipc_init();
	if (err) {
		LOG_ERR("IPC init failed (err %d)", err);
		return err;
	}
	LOG_INF("IPC channel to app core: OK");

	/* Network core main loop — the BLE controller runs in ISR context,
	 * so this thread just idles and handles any deferred work. */
	while (1) {
		k_sleep(K_FOREVER);
	}

	return 0;
}
