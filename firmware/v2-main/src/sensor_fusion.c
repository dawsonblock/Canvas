/**
 * @file sensor_fusion.c
 * @brief V2 Bionic Palate — Sensor Fusion (IMU + Capacitive Touch)
 *
 * Manages two sensor subsystems:
 *   1. BMI323 6-axis IMU via I2C — jaw-tap gesture detection
 *   2. 4-channel capacitive touch via nRF5340 SAADC — tongue position
 *
 * Data flows into a shared ring buffer consumed by the TinyML thread.
 *
 * Copyright (c) 2026 V2 Bionic Palate Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/gpio.h>
#include "include/v2_bionic_palate.h"

LOG_MODULE_REGISTER(sensor_fusion, LOG_LEVEL_INF);

/* ── Devices ─────────────────────────────────────────────── */
static const struct device *imu_dev;
static const struct device *adc_dev;

/* ── ADC Channel Config ──────────────────────────────────── */
#define ADC_CHANNEL_IDS { 0, 1, 4, 5 }

static const uint8_t adc_channel_ids[TOUCH_NUM_CHANNELS] = ADC_CHANNEL_IDS;

static int16_t adc_raw_buf[TOUCH_NUM_CHANNELS];

static struct adc_sequence adc_seq = {
	.buffer = adc_raw_buf,
	.buffer_size = sizeof(adc_raw_buf),
	.resolution = 12,
};

/* ── Shared Ring Buffer ──────────────────────────────────── */
#define RING_BUF_SIZE 64

static touch_sample_t touch_ring[RING_BUF_SIZE];
static volatile uint32_t touch_ring_head;
static volatile uint32_t touch_ring_tail;

static imu_sample_t imu_ring[RING_BUF_SIZE];
static volatile uint32_t imu_ring_head;
static volatile uint32_t imu_ring_tail;

/* Synchronisation */
static K_SEM_DEFINE(touch_data_ready, 0, 1);
static K_SEM_DEFINE(imu_data_ready, 0, 1);

/* ── IMU Tap Detection State ─────────────────────────────── */
static volatile bool tap_detected;
static volatile bool double_tap_detected;
static uint32_t last_tap_time_ms;

/* ── IMU Interrupt Handler ───────────────────────────────── */
static void imu_int1_callback(const struct device *dev,
			      struct gpio_callback *cb, uint32_t pins)
{
	uint32_t now = k_uptime_get_32();

	if ((now - last_tap_time_ms) < IMU_DOUBLE_TAP_WINDOW_MS) {
		double_tap_detected = true;
		LOG_DBG("Double-tap detected (dt=%u ms)", now - last_tap_time_ms);
	} else {
		tap_detected = true;
		LOG_DBG("Single-tap detected");
	}
	last_tap_time_ms = now;
}

static struct gpio_callback imu_int1_cb_data;

/* ── ADC Helpers ─────────────────────────────────────────── */
static int setup_adc_channels(void)
{
	int err;

	for (int i = 0; i < TOUCH_NUM_CHANNELS; i++) {
		struct adc_channel_cfg ch_cfg = {
			.gain = ADC_GAIN_1_5,
			.reference = ADC_REF_INTERNAL,
			.acquisition_time =
				ADC_ACQ_TIME(ADC_ACQ_TIME_MICROSECONDS, 40),
			.channel_id = adc_channel_ids[i],
			.differential = 0,
		};
#if defined(CONFIG_ADC_NRFX_SAADC)
		ch_cfg.input_positive = SAADC_CH_PSELP_PSELP_AnalogInput0 +
					adc_channel_ids[i];
#endif
		err = adc_channel_setup(adc_dev, &ch_cfg);
		if (err) {
			LOG_ERR("ADC ch %d setup failed (err %d)",
				adc_channel_ids[i], err);
			return err;
		}
	}

	/* Build channel mask */
	uint32_t channels_mask = 0;
	for (int i = 0; i < TOUCH_NUM_CHANNELS; i++) {
		channels_mask |= BIT(adc_channel_ids[i]);
	}
	adc_seq.channels = channels_mask;

	return 0;
}

static int read_touch_channels(touch_sample_t *sample)
{
	int err = adc_read(adc_dev, &adc_seq);
	if (err) {
		return err;
	}

	for (int i = 0; i < TOUCH_NUM_CHANNELS; i++) {
		sample->channel[i] = (uint16_t)adc_raw_buf[i];
	}
	sample->timestamp_ms = k_uptime_get_32();
	return 0;
}

/* ── IMU Helpers ─────────────────────────────────────────── */
static int read_imu(imu_sample_t *sample)
{
	struct sensor_value val[3];
	int err;

	err = sensor_sample_fetch(imu_dev);
	if (err) {
		return err;
	}

	err = sensor_channel_get(imu_dev, SENSOR_CHAN_ACCEL_XYZ, val);
	if (err) {
		return err;
	}
	sample->accel_x = val[0].val1;
	sample->accel_y = val[1].val1;
	sample->accel_z = val[2].val1;

	err = sensor_channel_get(imu_dev, SENSOR_CHAN_GYRO_XYZ, val);
	if (err) {
		return err;
	}
	sample->gyro_x = val[0].val1;
	sample->gyro_y = val[1].val1;
	sample->gyro_z = val[2].val1;

	sample->timestamp_ms = k_uptime_get_32();
	return 0;
}

/* ── Public Ring Buffer Accessors ────────────────────────── */
int sensor_touch_get(touch_sample_t *out)
{
	if (touch_ring_tail == touch_ring_head) {
		return -ENODATA;
	}
	*out = touch_ring[touch_ring_tail % RING_BUF_SIZE];
	touch_ring_tail++;
	return 0;
}

int sensor_imu_get(imu_sample_t *out)
{
	if (imu_ring_tail == imu_ring_head) {
		return -ENODATA;
	}
	*out = imu_ring[imu_ring_tail % RING_BUF_SIZE];
	imu_ring_tail++;
	return 0;
}

bool sensor_tap_consume(void)
{
	bool t = tap_detected;
	tap_detected = false;
	return t;
}

bool sensor_double_tap_consume(void)
{
	bool t = double_tap_detected;
	double_tap_detected = false;
	return t;
}

/* ── Sensor Polling Thread ───────────────────────────────── */
void sensor_polling_thread(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	touch_sample_t ts;
	imu_sample_t is;

	LOG_INF("Sensor polling started @ %d Hz", TOUCH_SAMPLE_RATE_HZ);

	while (1) {
		/* Read capacitive touch (4 channels) */
		if (read_touch_channels(&ts) == 0) {
			touch_ring[touch_ring_head % RING_BUF_SIZE] = ts;
			touch_ring_head++;
			k_sem_give(&touch_data_ready);
		}

		/* Read IMU (6-axis) */
		if (read_imu(&is) == 0) {
			imu_ring[imu_ring_head % RING_BUF_SIZE] = is;
			imu_ring_head++;
		}

		k_sleep(K_MSEC(TOUCH_SAMPLE_PERIOD_MS));
	}
}

/* ── Initialisation ──────────────────────────────────────── */
int sensor_fusion_init(void)
{
	int err;

	/* Bind IMU device */
	imu_dev = DEVICE_DT_GET_OR_NULL(DT_ALIAS(bmi323));
	if (!imu_dev || !device_is_ready(imu_dev)) {
		LOG_WRN("BMI323 not found — IMU disabled");
		imu_dev = NULL;
	} else {
		LOG_INF("BMI323 IMU ready @ I2C 0x69");

		/* Configure INT1 pin for tap detection */
		const struct device *gpio0 = DEVICE_DT_GET(DT_NODELABEL(gpio0));
		if (device_is_ready(gpio0)) {
			gpio_pin_configure(gpio0, 4,
					   GPIO_INPUT | GPIO_PULL_UP);
			gpio_pin_interrupt_configure(gpio0, 4,
						     GPIO_INT_EDGE_TO_ACTIVE);
			gpio_init_callback(&imu_int1_cb_data,
					   imu_int1_callback, BIT(4));
			gpio_add_callback(gpio0, &imu_int1_cb_data);
		}
	}

	/* Bind ADC device */
	adc_dev = DEVICE_DT_GET(DT_NODELABEL(adc));
	if (!device_is_ready(adc_dev)) {
		LOG_ERR("ADC device not ready");
		return -ENODEV;
	}

	err = setup_adc_channels();
	if (err) {
		return err;
	}

	LOG_INF("Capacitive touch ADC: 4 channels configured (AIN0,1,4,5)");
	return 0;
}
