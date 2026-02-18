/**
 * @file power_mgmt.c
 * @brief V2 Bionic Palate — Power Management + NFC Charging
 *
 * Manages device power states:
 *   ACTIVE      → Full operation (sensors + BLE + ML)
 *   IDLE        → Reduced sensor polling after inactivity
 *   DEEP_SLEEP  → Minimal draw; wake on IMU interrupt or NFC field
 *   CHARGING    → NFC field detected; battery charge in progress
 *
 * NFC charging is detected via the ST25DV energy-harvesting output
 * (analog voltage on a GPIO / ADC pin).
 *
 * Copyright (c) 2026 V2 Bionic Palate Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/pm/pm.h>
#include <zephyr/pm/device.h>
#include <zephyr/drivers/gpio.h>
#include "include/v2_bionic_palate.h"

LOG_MODULE_REGISTER(power_mgmt, LOG_LEVEL_INF);

/* ── State ───────────────────────────────────────────────── */
static power_state_t current_state = POWER_STATE_ACTIVE;
static uint32_t last_activity_ms;

/* Battery level (estimated from voltage, 0-100%) */
static uint8_t battery_pct;

/* ── NFC field detection ─────────────────────────────────── */
/*
 * The ST25DV EH output is wired to a GPIO with external pull-down.
 * When an NFC field is present the pin goes HIGH.
 * TODO: replace with real ADC voltage measurement for charge current.
 */
#define NFC_FIELD_PIN  6   /* P0.06 — placeholder, adjust to actual wiring */

static const struct device *gpio0_dev;
static bool nfc_field_present;

static int read_nfc_field(void)
{
	if (!gpio0_dev) {
		return -ENODEV;
	}
	int val = gpio_pin_get(gpio0_dev, NFC_FIELD_PIN);
	nfc_field_present = (val > 0);
	return 0;
}

/* ── Battery Voltage Estimation ──────────────────────────── */
/*
 * Ensurge SSB: 3.0V (empty) → 3.7V (nominal) → 4.1V (full)
 * For EVT with the DK, we estimate from USB voltage presence.
 * TODO DVT: add real battery ADC measurement path.
 */
static uint8_t estimate_battery_pct(void)
{
	if (nfc_field_present) {
		/* Assume charging → report "charging" pseudo-level */
		return 99;
	}
	/* Placeholder: always report 80% on DK (USB-powered) */
	return 80;
}

/* ── Public API ──────────────────────────────────────────── */
power_state_t power_get_state(void)
{
	return current_state;
}

uint8_t power_get_battery_pct(void)
{
	return battery_pct;
}

void power_report_activity(void)
{
	last_activity_ms = k_uptime_get_32();

	if (current_state != POWER_STATE_ACTIVE &&
	    current_state != POWER_STATE_CHARGING) {
		current_state = POWER_STATE_ACTIVE;
		LOG_INF("Wake → ACTIVE");
	}
}

/* ── Power Monitor Thread ────────────────────────────────── */
void power_monitor_thread(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	LOG_INF("Power monitor started (idle timeout = %d s)",
		POWER_IDLE_TIMEOUT_SEC);

	while (1) {
		uint32_t now = k_uptime_get_32();
		uint32_t idle_ms = now - last_activity_ms;

		/* Check NFC charging field */
		read_nfc_field();
		battery_pct = estimate_battery_pct();

		if (nfc_field_present) {
			if (current_state != POWER_STATE_CHARGING) {
				current_state = POWER_STATE_CHARGING;
				LOG_INF("NFC field detected → CHARGING");
				haptic_buzz(100, 200);
			}
		} else if (idle_ms > (POWER_IDLE_TIMEOUT_SEC * 1000U)) {
			/* Transition to idle after timeout */
			if (current_state == POWER_STATE_ACTIVE) {
				current_state = POWER_STATE_IDLE;
				LOG_INF("Idle timeout → IDLE (reducing poll rate)");
			}

			/* After 3× idle timeout, enter deep sleep */
			if (idle_ms > (POWER_IDLE_TIMEOUT_SEC * 3000U) &&
			    current_state == POWER_STATE_IDLE) {
				current_state = POWER_STATE_DEEP_SLEEP;
				LOG_INF("Extended idle → DEEP_SLEEP");
				/*
				 * In deep sleep the system PM subsystem will
				 * gate clocks. Wake sources:
				 *   - IMU INT1 (jaw tap)
				 *   - NFC field presence (GPIO edge)
				 */
			}
		} else {
			if (current_state == POWER_STATE_IDLE ||
			    current_state == POWER_STATE_DEEP_SLEEP) {
				current_state = POWER_STATE_ACTIVE;
				LOG_INF("Activity resumed → ACTIVE");
			}
		}

		/* Update BLE Battery Service level */
		/* bt_bas_set_battery_level(battery_pct); */

		k_sleep(K_MSEC(POWER_NFC_CHARGE_DETECT_MS));
	}
}

/* ── Initialisation ──────────────────────────────────────── */
int power_mgmt_init(void)
{
	gpio0_dev = DEVICE_DT_GET_OR_NULL(DT_NODELABEL(gpio0));
	if (gpio0_dev && device_is_ready(gpio0_dev)) {
		gpio_pin_configure(gpio0_dev, NFC_FIELD_PIN,
				   GPIO_INPUT | GPIO_PULL_DOWN);
		LOG_INF("NFC field detect pin: P0.%02d", NFC_FIELD_PIN);
	} else {
		LOG_WRN("GPIO0 not ready — NFC charge detection disabled");
	}

	last_activity_ms = k_uptime_get_32();
	current_state = POWER_STATE_ACTIVE;
	battery_pct = estimate_battery_pct();

	LOG_INF("Battery estimate: %d%%", battery_pct);
	return 0;
}
