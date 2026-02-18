/**
 * @file ipc_comm.c
 * @brief V2 Bionic Palate — Inter-Processor Communication (App ↔ Net Core)
 *
 * Uses OpenAMP / RPMsg over shared memory to exchange HID reports
 * between the application core (sensor processing) and the network
 * core (BLE radio controller).
 *
 * Message format: 4-byte packed HID report
 *   [0] buttons  [1] x_delta  [2] y_delta  [3] wheel_delta
 *
 * Copyright (c) 2026 V2 Bionic Palate Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/ipc/ipc_service.h>
#include <zephyr/device.h>
#include "include/v2_bionic_palate.h"

LOG_MODULE_REGISTER(ipc_comm, LOG_LEVEL_INF);

/* ── IPC Endpoint ────────────────────────────────────────── */
static struct ipc_ept hid_ept;
static volatile bool ipc_bound;

/* ── IPC Callbacks ───────────────────────────────────────── */
static void ipc_ept_bound(void *priv)
{
	LOG_INF("IPC endpoint bound to network core");
	ipc_bound = true;
}

static void ipc_ept_recv(const void *data, size_t len, void *priv)
{
	/*
	 * Network core → App core messages are reserved for future use
	 * (e.g. connection status, pairing events, RSSI reports).
	 */
	if (len >= 1) {
		const uint8_t *msg = (const uint8_t *)data;
		LOG_DBG("IPC recv: cmd=0x%02x len=%zu", msg[0], len);
	}
}

static struct ipc_ept_cfg hid_ept_cfg = {
	.name = "hid_report",
	.cb = {
		.bound = ipc_ept_bound,
		.received = ipc_ept_recv,
	},
};

/* ── Public: Send HID Report to Network Core ─────────────── */
void send_hid_report_to_network_core(const hid_report_t *report)
{
	if (!ipc_bound) {
		return;
	}

	uint8_t buf[4] = {
		report->buttons & 0x07,
		(uint8_t)(report->x & 0xFF),
		(uint8_t)(report->y & 0xFF),
		(uint8_t)(report->wheel & 0xFF),
	};

	int err = ipc_service_send(&hid_ept, buf, sizeof(buf));
	if (err && err != -ENOMEM) {
		LOG_WRN("IPC send failed (err %d)", err);
	}
}

/* ── Initialisation ──────────────────────────────────────── */
int ipc_comm_init(void)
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

	/* Wait for the network core to bind (up to 1 second) */
	for (int i = 0; i < 100 && !ipc_bound; i++) {
		k_sleep(K_MSEC(10));
	}

	if (!ipc_bound) {
		LOG_WRN("IPC endpoint not bound — network core may not be running");
		return -ETIMEDOUT;
	}

	return 0;
}
