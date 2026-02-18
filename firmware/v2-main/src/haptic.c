/**
 * @file haptic.c
 * @brief V2 Bionic Palate — Haptic Feedback Driver (BOS1901 Piezo)
 *
 * Drives the BOS1901 piezoelectric actuator via a GPIO enable pin.
 * In EVT the driver toggles the enable pin at the desired frequency
 * to produce vibrotactile feedback through the palate (bone conduction).
 *
 * For DVT/PVT the BOS1901 SPI register interface will be used to
 * generate precise waveforms.
 *
 * Copyright (c) 2026 V2 Bionic Palate Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/gpio.h>
#include "include/v2_bionic_palate.h"

LOG_MODULE_REGISTER(haptic, LOG_LEVEL_INF);

/* ── Hardware ────────────────────────────────────────────── */
#define HAPTIC_EN_PIN  30  /* P0.30 — BOS1901 enable line */

static const struct device *gpio0_dev;
static bool haptic_ready;

/* Mutex to serialise haptic patterns */
static K_MUTEX_DEFINE(haptic_mutex);

/* ── Low-level control ───────────────────────────────────── */
static inline void haptic_on(void)
{
	if (haptic_ready) {
		gpio_pin_set(gpio0_dev, HAPTIC_EN_PIN, 1);
	}
}

static inline void haptic_off(void)
{
	if (haptic_ready) {
		gpio_pin_set(gpio0_dev, HAPTIC_EN_PIN, 0);
	}
}

/* ── Public API ──────────────────────────────────────────── */

int haptic_click(uint32_t duration_ms)
{
	if (!haptic_ready) {
		return -ENODEV;
	}

	k_mutex_lock(&haptic_mutex, K_FOREVER);
	haptic_on();
	k_sleep(K_MSEC(duration_ms));
	haptic_off();
	k_mutex_unlock(&haptic_mutex);

	return 0;
}

int haptic_buzz(uint32_t duration_ms, uint32_t frequency_hz)
{
	if (!haptic_ready || frequency_hz == 0) {
		return -EINVAL;
	}

	uint32_t half_period_us = 500000U / frequency_hz;
	uint32_t cycles = (duration_ms * frequency_hz) / 1000U;

	k_mutex_lock(&haptic_mutex, K_FOREVER);

	for (uint32_t i = 0; i < cycles; i++) {
		haptic_on();
		k_busy_wait(half_period_us);
		haptic_off();
		k_busy_wait(half_period_us);
	}

	k_mutex_unlock(&haptic_mutex);

	return 0;
}

int haptic_pattern(const uint32_t *on_off_ms, size_t count)
{
	if (!haptic_ready || !on_off_ms || count == 0) {
		return -EINVAL;
	}

	k_mutex_lock(&haptic_mutex, K_FOREVER);

	for (size_t i = 0; i < count; i++) {
		if (i % 2 == 0) {
			haptic_on();
		} else {
			haptic_off();
		}
		k_sleep(K_MSEC(on_off_ms[i]));
	}
	haptic_off();

	k_mutex_unlock(&haptic_mutex);

	return 0;
}

/* ── Initialisation ──────────────────────────────────────── */
int haptic_init(void)
{
	gpio0_dev = DEVICE_DT_GET_OR_NULL(DT_NODELABEL(gpio0));
	if (!gpio0_dev || !device_is_ready(gpio0_dev)) {
		LOG_WRN("GPIO0 not ready — haptic disabled");
		return -ENODEV;
	}

	int err = gpio_pin_configure(gpio0_dev, HAPTIC_EN_PIN,
				     GPIO_OUTPUT_INACTIVE);
	if (err) {
		LOG_ERR("Haptic pin config failed (err %d)", err);
		return err;
	}

	haptic_ready = true;
	LOG_INF("Haptic driver ready (P0.%02d)", HAPTIC_EN_PIN);
	return 0;
}
