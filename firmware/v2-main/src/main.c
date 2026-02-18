/**
 * @file main.c
 * @brief V2 Bionic Palate — Application Core Entry Point
 *
 * Initialises all subsystems on the nRF5340 application processor:
 *   - IPC channel to network core (OpenAMP / RPMsg)
 *   - BLE HID service (mouse emulation)
 *   - Sensor drivers (BMI323 IMU, capacitive touch ADC)
 *   - TinyML inference engine (Edge Impulse saliva rejection)
 *   - Power management (NFC charging, sleep states)
 *   - Haptic feedback driver (BOS1901 piezo)
 *
 * Copyright (c) 2026 V2 Bionic Palate Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/gpio.h>
#include "include/v2_bionic_palate.h"

LOG_MODULE_REGISTER(v2_main, LOG_LEVEL_INF);

/* ── Thread objects ──────────────────────────────────────── */
static K_THREAD_STACK_DEFINE(tinyml_stack, TINYML_STACK_SIZE);
static struct k_thread tinyml_thread_data;

static K_THREAD_STACK_DEFINE(sensor_stack, SENSOR_STACK_SIZE);
static struct k_thread sensor_thread_data;

static K_THREAD_STACK_DEFINE(power_stack, POWER_STACK_SIZE);
static struct k_thread power_thread_data;

/* ── Forward declarations ────────────────────────────────── */
extern void tinyml_inference_thread(void *p1, void *p2, void *p3);
extern void sensor_polling_thread(void *p1, void *p2, void *p3);
extern void power_monitor_thread(void *p1, void *p2, void *p3);

/* ── Main ────────────────────────────────────────────────── */
int main(void)
{
	int err;

	LOG_INF("===========================================");
	LOG_INF(" V2 Bionic Palate — Application Core");
	LOG_INF(" Firmware %s", V2_FW_VERSION_STRING);
	LOG_INF("===========================================");

	/* 1. IPC to network core (must be first) */
	err = ipc_comm_init();
	if (err) {
		LOG_ERR("IPC init failed (err %d)", err);
		return err;
	}
	LOG_INF("IPC to network core: OK");

	/* 2. BLE HID service */
	err = ble_hid_init();
	if (err) {
		LOG_ERR("BLE HID init failed (err %d)", err);
		return err;
	}
	LOG_INF("BLE HID service: OK");

	/* 3. Sensor drivers (IMU + ADC) */
	err = sensor_fusion_init();
	if (err) {
		LOG_ERR("Sensor init failed (err %d)", err);
		return err;
	}
	LOG_INF("Sensor fusion: OK");

	/* 4. TinyML model */
	err = tinyml_init();
	if (err) {
		LOG_WRN("TinyML init failed (err %d) — running without ML", err);
		/* Non-fatal: device can still work in raw-touch mode */
	} else {
		LOG_INF("TinyML saliva rejection: OK");
	}

	/* 5. Power management */
	err = power_mgmt_init();
	if (err) {
		LOG_ERR("Power management init failed (err %d)", err);
		return err;
	}
	LOG_INF("Power management: OK");

	/* 6. Haptic feedback */
	err = haptic_init();
	if (err) {
		LOG_WRN("Haptic init failed (err %d) — no feedback", err);
	} else {
		LOG_INF("Haptic driver: OK");
		haptic_click(HAPTIC_CONNECT_DURATION_MS);
	}

	/* ── Spawn worker threads ────────────────────────────── */
	k_thread_create(&sensor_thread_data, sensor_stack, SENSOR_STACK_SIZE,
			sensor_polling_thread, NULL, NULL, NULL,
			SENSOR_THREAD_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&sensor_thread_data, "sensor_poll");

	k_thread_create(&tinyml_thread_data, tinyml_stack, TINYML_STACK_SIZE,
			tinyml_inference_thread, NULL, NULL, NULL,
			TINYML_THREAD_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&tinyml_thread_data, "tinyml_infer");

	k_thread_create(&power_thread_data, power_stack, POWER_STACK_SIZE,
			power_monitor_thread, NULL, NULL, NULL,
			POWER_THREAD_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&power_thread_data, "power_mgr");

	LOG_INF("All subsystems initialised — device is live");

	/* Main thread: idle watchdog + diagnostics */
	while (1) {
		power_state_t state = power_get_state();
		if (state == POWER_STATE_CHARGING) {
			LOG_DBG("Charging via NFC field");
		}
		k_sleep(K_SECONDS(1));
	}

	return 0;
}
