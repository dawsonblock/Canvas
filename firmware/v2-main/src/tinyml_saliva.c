/**
 * @file tinyml_saliva.c
 * @brief V2 Bionic Palate — TinyML Saliva Rejection + Cursor Mapping
 *
 * Core AI loop that:
 *   1. Reads 10-sample sliding window from capacitive touch ring buffer
 *   2. Normalises features to 0.0–1.0 range
 *   3. Runs Edge Impulse neural network classifier
 *   4. Rejects saliva-only events, accepts valid tongue touches
 *   5. Converts accepted touches to HID mouse cursor deltas
 *   6. Detects jaw-tap gestures from IMU for click events
 *   7. Sends HID reports to BLE stack
 *
 * When EI_MODEL_AVAILABLE == 0 the module falls back to a simple
 * threshold-based classifier so the device is still usable during EVT
 * before the trained model is available.
 *
 * Copyright (c) 2026 V2 Bionic Palate Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <string.h>
#include <math.h>
#include "include/v2_bionic_palate.h"

#if EI_MODEL_AVAILABLE
#include "edge-impulse-sdk/classifier/ei_run_classifier.h"
#endif

LOG_MODULE_REGISTER(tinyml, LOG_LEVEL_INF);

/* ── Feature Buffer ──────────────────────────────────────── */
static float feature_buffer[TOUCH_FEATURE_SIZE]; /* 4 ch × 10 samples = 40 */
static touch_sample_t window[TOUCH_BUFFER_DEPTH];
static int window_count;

/* ── External sensor API (sensor_fusion.c) ───────────────── */
extern int  sensor_touch_get(touch_sample_t *out);
extern bool sensor_tap_consume(void);
extern bool sensor_double_tap_consume(void);

/* ── External BLE API (ble_hid.c) ────────────────────────── */
extern int ble_hid_send(const hid_report_t *report);

/* ── Calibration state ───────────────────────────────────── */
static float baseline[TOUCH_NUM_CHANNELS];
static bool  calibrated;

/* ── Centroid tracking for cursor position ───────────────── */
static float last_cx, last_cy;

#if EI_MODEL_AVAILABLE
/* ── Edge Impulse data provider callback ─────────────────── */
static int ei_get_data(size_t offset, size_t length, float *out_ptr)
{
	memcpy(out_ptr, feature_buffer + offset, length * sizeof(float));
	return 0;
}
#endif

/* ── Threshold-based fallback classifier (no ML) ─────────── */
static ml_result_t classify_threshold(const float *features, size_t len)
{
	ml_result_t r = {0};
	float mean_val = 0.0f;
	float variance = 0.0f;

	/* Compute mean across all features */
	for (size_t i = 0; i < len; i++) {
		mean_val += features[i];
	}
	mean_val /= (float)len;

	/* Compute variance (saliva creates more uniform signal) */
	for (size_t i = 0; i < len; i++) {
		float diff = features[i] - mean_val;
		variance += diff * diff;
	}
	variance /= (float)len;

	/*
	 * Heuristic:
	 *   High mean + high variance  → tongue touch (localised pressure)
	 *   Low mean  + low variance   → saliva flood (uniform conductivity)
	 *   Mid mean  + mid variance   → combined or background
	 */
	if (mean_val > 0.45f && variance > 0.01f) {
		r.tongue_confidence = 0.85f;
		r.saliva_only_confidence = 0.05f;
	} else if (mean_val < 0.25f && variance < 0.005f) {
		r.tongue_confidence = 0.05f;
		r.saliva_only_confidence = 0.90f;
	} else {
		r.tongue_confidence = 0.40f;
		r.saliva_only_confidence = 0.30f;
		r.combined_confidence = 0.30f;
	}

	r.valid = true;
	return r;
}

/* ── Edge Impulse classifier wrapper ─────────────────────── */
ml_result_t tinyml_classify(const float *features, size_t feature_len)
{
	ml_result_t result = {0};

#if EI_MODEL_AVAILABLE
	signal_t signal;
	ei_impulse_result_t ei_result = {0};

	memcpy(feature_buffer, features,
	       MIN(feature_len, TOUCH_FEATURE_SIZE) * sizeof(float));

	signal.total_length = TOUCH_FEATURE_SIZE;
	signal.get_data = &ei_get_data;

	EI_IMPULSE_ERROR err = run_classifier(&signal, &ei_result, false);
	if (err != EI_IMPULSE_OK) {
		LOG_ERR("Inference failed (err %d)", err);
		result.valid = false;
		return result;
	}

	/* Map label names → result struct fields */
	for (uint16_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
		const char *label = ei_result.classification[i].label;
		float       value = ei_result.classification[i].value;

		if (strcmp(label, "tongue") == 0 ||
		    strcmp(label, "tongue_touch") == 0) {
			result.tongue_confidence = value;
		} else if (strcmp(label, "saliva_only") == 0 ||
			   strcmp(label, "saliva") == 0) {
			result.saliva_only_confidence = value;
		} else if (strcmp(label, "combined") == 0 ||
			   strcmp(label, "tongue_saliva_combined") == 0) {
			result.combined_confidence = value;
		} else if (strcmp(label, "dry") == 0 ||
			   strcmp(label, "dry_air") == 0) {
			result.dry_confidence = value;
		}
	}
	result.valid = true;

	LOG_DBG("ML: tongue=%.2f saliva=%.2f combined=%.2f (%.1f ms)",
		result.tongue_confidence,
		result.saliva_only_confidence,
		result.combined_confidence,
		ei_result.timing.classification);
#else
	result = classify_threshold(features, feature_len);
#endif

	return result;
}

/* ── Calibration: capture baseline (dry) ─────────────────── */
static void calibrate_baseline(void)
{
	/* Average first 50 samples as baseline */
	float accum[TOUCH_NUM_CHANNELS] = {0};
	int   n = 0;

	LOG_INF("Calibrating touch baseline (hold still, keep dry)...");

	while (n < 50) {
		touch_sample_t s;
		if (sensor_touch_get(&s) == 0) {
			for (int ch = 0; ch < TOUCH_NUM_CHANNELS; ch++) {
				accum[ch] += (float)s.channel[ch];
			}
			n++;
		}
		k_sleep(K_MSEC(TOUCH_SAMPLE_PERIOD_MS));
	}

	for (int ch = 0; ch < TOUCH_NUM_CHANNELS; ch++) {
		baseline[ch] = accum[ch] / 50.0f;
		LOG_INF("  ch%d baseline: %.1f", ch, (double)baseline[ch]);
	}
	calibrated = true;
	LOG_INF("Calibration complete");
}

/* ── Compute centroid from 4-channel touch ───────────────── */
static void compute_centroid(const touch_sample_t *s, float *cx, float *cy)
{
	/*
	 * Map 4 channels to a 2D plane:
	 *   ch0 = top-left,  ch1 = top-right
	 *   ch2 = bot-left,  ch3 = bot-right
	 *
	 * Weighted centroid gives approximate tongue position.
	 */
	float w[4];
	float total = 0.0f;

	for (int i = 0; i < 4; i++) {
		w[i] = baseline[i] - (float)s->channel[i];
		if (w[i] < 0.0f) w[i] = 0.0f;
		total += w[i];
	}

	if (total < 1.0f) {
		/* No significant touch detected */
		*cx = 0.0f;
		*cy = 0.0f;
		return;
	}

	/* Normalise weights */
	for (int i = 0; i < 4; i++) {
		w[i] /= total;
	}

	/* X: left (ch0+ch2) vs right (ch1+ch3) */
	*cx = (w[1] + w[3]) - (w[0] + w[2]); /* range: -1.0 to +1.0 */

	/* Y: top (ch0+ch1) vs bottom (ch2+ch3) */
	*cy = (w[2] + w[3]) - (w[0] + w[1]); /* range: -1.0 to +1.0 */
}

/* ── TinyML Inference Thread (main AI loop) ──────────────── */
void tinyml_inference_thread(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	hid_report_t report = {0};

	/* Wait for sensor data to stabilise, then calibrate */
	k_sleep(K_MSEC(500));
	calibrate_baseline();

	LOG_INF("TinyML inference loop started (period=%d ms)", ML_INFERENCE_PERIOD_MS);

	while (1) {
		/* ── 1. Fill sliding window from ring buffer ──── */
		touch_sample_t sample;
		if (sensor_touch_get(&sample) == 0) {
			/* Shift window left, insert new sample at end */
			if (window_count < TOUCH_BUFFER_DEPTH) {
				window[window_count++] = sample;
			} else {
				memmove(&window[0], &window[1],
					(TOUCH_BUFFER_DEPTH - 1) *
					sizeof(touch_sample_t));
				window[TOUCH_BUFFER_DEPTH - 1] = sample;
			}
		}

		/* Need full window before classifying */
		if (window_count < TOUCH_BUFFER_DEPTH) {
			k_sleep(K_MSEC(ML_INFERENCE_PERIOD_MS));
			continue;
		}

		/* ── 2. Normalise features to 0.0–1.0 ────────── */
		for (int i = 0; i < TOUCH_BUFFER_DEPTH; i++) {
			for (int ch = 0; ch < TOUCH_NUM_CHANNELS; ch++) {
				feature_buffer[i * TOUCH_NUM_CHANNELS + ch] =
					(float)window[i].channel[ch] /
					(float)TOUCH_ADC_RESOLUTION;
			}
		}

		/* ── 3. Run classifier ────────────────────────── */
		ml_result_t ml = tinyml_classify(feature_buffer,
						 TOUCH_FEATURE_SIZE);
		if (!ml.valid) {
			k_sleep(K_MSEC(ML_INFERENCE_PERIOD_MS));
			continue;
		}

		/* ── 4. Build HID report ──────────────────────── */
		memset(&report, 0, sizeof(report));

		/* Buttons: single tap = left, double tap = right */
		if (sensor_double_tap_consume()) {
			report.buttons = HID_BUTTON_RIGHT;
			haptic_click(HAPTIC_CLICK_DURATION_MS);
		} else if (sensor_tap_consume()) {
			report.buttons = HID_BUTTON_LEFT;
			haptic_click(HAPTIC_CLICK_DURATION_MS);
		}

		/* Cursor: only move when tongue is confidently detected */
		if (ml.tongue_confidence >= ML_TONGUE_CONFIDENCE_MIN &&
		    ml.saliva_only_confidence <= ML_SALIVA_CONFIDENCE_MAX) {

			touch_sample_t *latest =
				&window[TOUCH_BUFFER_DEPTH - 1];
			float cx, cy;
			compute_centroid(latest, &cx, &cy);

			/* Delta = current position − previous position */
			float dx = cx - last_cx;
			float dy = cy - last_cy;
			last_cx = cx;
			last_cy = cy;

			report.x = (int8_t)(dx * HID_CURSOR_SCALE);
			report.y = (int8_t)(dy * HID_CURSOR_SCALE);
		} else {
			/* Reset tracking when tongue lifts */
			last_cx = 0.0f;
			last_cy = 0.0f;
		}

		/* ── 5. Send to BLE stack ─────────────────────── */
		if (report.buttons != 0 || report.x != 0 || report.y != 0) {
			ble_hid_send(&report);
		}

		k_sleep(K_MSEC(ML_INFERENCE_PERIOD_MS));
	}
}

/* ── Init ────────────────────────────────────────────────── */
int tinyml_init(void)
{
#if EI_MODEL_AVAILABLE
	LOG_INF("Edge Impulse model loaded (feature size = %d)",
		TOUCH_FEATURE_SIZE);
#else
	LOG_WRN("No ML model — using threshold-based fallback classifier");
#endif
	return 0;
}
