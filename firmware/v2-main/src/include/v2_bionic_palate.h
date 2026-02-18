/**
 * @file v2_bionic_palate.h
 * @brief V2 Bionic Palate — Master header with shared types and configuration
 *
 * Copyright (c) 2026 V2 Bionic Palate Project
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef V2_BIONIC_PALATE_H
#define V2_BIONIC_PALATE_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* ── Version ─────────────────────────────────────────────── */
#define V2_FW_VERSION_MAJOR   2
#define V2_FW_VERSION_MINOR   0
#define V2_FW_VERSION_PATCH   0
#define V2_FW_VERSION_STRING  "2.0.0"

/* ── Capacitive Touch Configuration ──────────────────────── */
#define TOUCH_NUM_CHANNELS       4
#define TOUCH_SAMPLE_RATE_HZ     100
#define TOUCH_SAMPLE_PERIOD_MS   (1000 / TOUCH_SAMPLE_RATE_HZ)
#define TOUCH_BUFFER_DEPTH       10     /* 100ms sliding window */
#define TOUCH_FEATURE_SIZE       (TOUCH_NUM_CHANNELS * TOUCH_BUFFER_DEPTH)

/* ADC resolution (12-bit SAADC) */
#define TOUCH_ADC_RESOLUTION     4096
#define TOUCH_ADC_BASELINE_DRY   2500   /* ~2.5V baseline (dry) */
#define TOUCH_ADC_THRESHOLD_WET  1800   /* ~1.8V (wet touch) */
#define TOUCH_ADC_THRESHOLD_FLOOD 500   /* ~0.5V (saliva flood) */

/* ── IMU Configuration ───────────────────────────────────── */
#define IMU_SAMPLE_RATE_HZ       100
#define IMU_TAP_THRESHOLD_MG     2000   /* 2g Z-axis peak for jaw tap */
#define IMU_DOUBLE_TAP_WINDOW_MS 300    /* Window for double-tap detection */

/* ── BLE HID Configuration ───────────────────────────────── */
#define HID_REPORT_SIZE          8
#define HID_CURSOR_SCALE         50     /* Raw touch → pixel delta scaling */
#define HID_LATENCY_TARGET_MS    50     /* End-to-end latency budget */

/* ── TinyML Inference ────────────────────────────────────── */
#define ML_TONGUE_CONFIDENCE_MIN  0.70f  /* Minimum to accept as tongue */
#define ML_SALIVA_CONFIDENCE_MAX  0.20f  /* Maximum saliva score to accept */
#define ML_INFERENCE_PERIOD_MS    10     /* Run classifier every 10ms */

/* ── Power Management ────────────────────────────────────── */
#define POWER_BATTERY_CAPACITY_MAH  5    /* Ensurge SSB nominal capacity */
#define POWER_IDLE_TIMEOUT_SEC      30   /* Enter deep sleep after idle */
#define POWER_NFC_CHARGE_DETECT_MS  500  /* Poll NFC field every 500ms */

/* ── Haptic Feedback ─────────────────────────────────────── */
#define HAPTIC_CLICK_DURATION_MS    50
#define HAPTIC_CONNECT_DURATION_MS  200
#define HAPTIC_ERROR_DURATION_MS    500

/* ── Thread Stack Sizes ──────────────────────────────────── */
#define TINYML_STACK_SIZE        4096
#define SENSOR_STACK_SIZE        2048
#define POWER_STACK_SIZE         1024

/* ── Thread Priorities (lower = higher priority) ─────────── */
#define TINYML_THREAD_PRIORITY   7
#define SENSOR_THREAD_PRIORITY   5
#define POWER_THREAD_PRIORITY    12

/* ── Shared Data Types ───────────────────────────────────── */

/** HID mouse report structure (sent to host via BLE) */
typedef struct {
	uint8_t  buttons;   /* Bit 0: left, Bit 1: right, Bit 2: middle */
	int8_t   x;         /* X-axis delta (signed, relative) */
	int8_t   y;         /* Y-axis delta (signed, relative) */
	int8_t   wheel;     /* Scroll wheel delta (signed) */
} hid_report_t;

/** Button bitmask definitions */
#define HID_BUTTON_LEFT    BIT(0)
#define HID_BUTTON_RIGHT   BIT(1)
#define HID_BUTTON_MIDDLE  BIT(2)

/** Capacitive touch sample (one reading across all channels) */
typedef struct {
	uint16_t channel[TOUCH_NUM_CHANNELS];
	uint32_t timestamp_ms;
} touch_sample_t;

/** IMU 6-axis sample */
typedef struct {
	int16_t accel_x;
	int16_t accel_y;
	int16_t accel_z;
	int16_t gyro_x;
	int16_t gyro_y;
	int16_t gyro_z;
	uint32_t timestamp_ms;
} imu_sample_t;

/** TinyML classification result */
typedef struct {
	float tongue_confidence;
	float saliva_only_confidence;
	float combined_confidence;
	float dry_confidence;
	bool  valid;
} ml_result_t;

/** Power state enumeration */
typedef enum {
	POWER_STATE_ACTIVE,        /* Normal operation */
	POWER_STATE_IDLE,          /* Low-power, sensors polling slowly */
	POWER_STATE_DEEP_SLEEP,    /* Minimal draw, wake on NFC or IMU */
	POWER_STATE_CHARGING,      /* NFC field detected, charging */
} power_state_t;

/* ── Module Init Prototypes ──────────────────────────────── */
int  ble_hid_init(void);
int  sensor_fusion_init(void);
int  tinyml_init(void);
int  power_mgmt_init(void);
int  haptic_init(void);
int  ipc_comm_init(void);

/* ── Cross-module API ────────────────────────────────────── */
void send_hid_report_to_network_core(const hid_report_t *report);
int  ble_hid_send(const hid_report_t *report);
int  sensor_touch_get(touch_sample_t *out);
int  sensor_imu_get(imu_sample_t *out);
bool sensor_tap_consume(void);
bool sensor_double_tap_consume(void);
ml_result_t tinyml_classify(const float *features, size_t feature_len);
power_state_t power_get_state(void);
uint8_t power_get_battery_pct(void);
void power_report_activity(void);
int  haptic_click(uint32_t duration_ms);
int  haptic_buzz(uint32_t duration_ms, uint32_t frequency_hz);
int  haptic_pattern(const uint32_t *on_off_ms, size_t count);

#endif /* V2_BIONIC_PALATE_H */
