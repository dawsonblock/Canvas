# V2 Bionic Palate — API Reference

Internal firmware API for developers extending or modifying the device.

---

## Module: `ble_hid.c`

### `int ble_hid_init(void)`

Initialises the BLE stack, registers the HID GATT service, loads bonding
data from NVS, and starts advertising as `"Bionic_Palate_V2"`.

- **Returns:** 0 on success, negative errno on failure.

### `int ble_hid_send(const hid_report_t *report)`

Sends a mouse HID input report to the connected host via BLE notification.

- **Parameters:**
  - `report` — Pointer to `hid_report_t` struct with buttons, x, y, wheel.
- **Returns:** 0 on success, `-ENOTCONN` if no host is connected or notifications
  are not enabled.

---

## Module: `sensor_fusion.c`

### `int sensor_fusion_init(void)`

Binds the BMI323 IMU (I2C) and SAADC ADC devices. Configures 4 capacitive
touch channels and the IMU INT1 interrupt for tap detection.

- **Returns:** 0 on success, `-ENODEV` if ADC not ready.

### `int sensor_touch_get(touch_sample_t *out)`

Dequeues one capacitive touch sample from the ring buffer.

- **Parameters:**
  - `out` — Pointer to `touch_sample_t` to populate.
- **Returns:** 0 on success, `-ENODATA` if buffer is empty.

### `int sensor_imu_get(imu_sample_t *out)`

Dequeues one 6-axis IMU sample from the ring buffer.

- **Parameters:**
  - `out` — Pointer to `imu_sample_t` to populate.
- **Returns:** 0 on success, `-ENODATA` if buffer is empty.

### `bool sensor_tap_consume(void)`

Returns `true` if a single jaw-tap has been detected since last call.
Resets the internal flag after reading.

### `bool sensor_double_tap_consume(void)`

Returns `true` if a double jaw-tap has been detected since last call.
Double-tap window is defined by `IMU_DOUBLE_TAP_WINDOW_MS` (default: 300ms).

### `void sensor_polling_thread(void *p1, void *p2, void *p3)`

Zephyr thread entry point. Polls touch ADC and IMU at `TOUCH_SAMPLE_RATE_HZ`
(default: 100 Hz) and pushes samples into ring buffers.

---

## Module: `tinyml_saliva.c`

### `int tinyml_init(void)`

Initialises the TinyML inference engine. If `EI_MODEL_AVAILABLE` is 0,
logs a warning and falls back to the threshold-based classifier.

- **Returns:** 0 always.

### `ml_result_t tinyml_classify(const float *features, size_t feature_len)`

Runs the saliva rejection classifier on a feature vector.

- **Parameters:**
  - `features` — Pointer to normalised float array (0.0–1.0).
  - `feature_len` — Number of elements (expected: 40 = 4 channels × 10 samples).
- **Returns:** `ml_result_t` with confidence scores per class and a `valid` flag.

### `void tinyml_inference_thread(void *p1, void *p2, void *p3)`

Zephyr thread entry point. Runs the core AI loop:
1. Reads sliding window from sensor ring buffer
2. Normalises features
3. Classifies (ML or threshold fallback)
4. Maps touch centroid to cursor delta
5. Detects jaw taps for button clicks
6. Sends HID reports to BLE stack

---

## Module: `power_mgmt.c`

### `int power_mgmt_init(void)`

Configures the NFC field detection GPIO pin and initialises the power
state machine in `POWER_STATE_ACTIVE`.

- **Returns:** 0 on success.

### `power_state_t power_get_state(void)`

Returns the current power state: `ACTIVE`, `IDLE`, `DEEP_SLEEP`, or `CHARGING`.

### `uint8_t power_get_battery_pct(void)`

Returns estimated battery percentage (0–100). During EVT this returns a
placeholder value (80% when USB-powered, 99% when NFC charging detected).

### `void power_report_activity(void)`

Call this from any module when user activity is detected (touch, tap, BLE
traffic). Resets the idle timer and wakes the device if sleeping.

### `void power_monitor_thread(void *p1, void *p2, void *p3)`

Zephyr thread entry point. Polls NFC field presence and manages state
transitions based on idle timeout (`POWER_IDLE_TIMEOUT_SEC`, default: 30s).

---

## Module: `haptic.c`

### `int haptic_init(void)`

Configures the BOS1901 enable pin (P0.30) as GPIO output.

- **Returns:** 0 on success, `-ENODEV` if GPIO not ready.

### `int haptic_click(uint32_t duration_ms)`

Produces a single haptic pulse of the specified duration.

- **Parameters:**
  - `duration_ms` — Pulse length in milliseconds (typical: 50ms).
- **Returns:** 0 on success.

### `int haptic_buzz(uint32_t duration_ms, uint32_t frequency_hz)`

Produces a frequency-modulated haptic buzz (square wave toggling the enable pin).

- **Parameters:**
  - `duration_ms` — Total buzz duration.
  - `frequency_hz` — Toggle frequency (typical: 150–300 Hz for bone conduction).
- **Returns:** 0 on success, `-EINVAL` if frequency is 0.

### `int haptic_pattern(const uint32_t *on_off_ms, size_t count)`

Plays a custom haptic pattern defined as alternating on/off durations.

- **Parameters:**
  - `on_off_ms` — Array of durations in ms (even indices = on, odd = off).
  - `count` — Number of elements in the array.
- **Returns:** 0 on success.

---

## Module: `ipc_comm.c`

### `int ipc_comm_init(void)`

Opens the OpenAMP/RPMsg IPC channel to the network core and waits up to
1 second for the endpoint to bind.

- **Returns:** 0 on success, `-ETIMEDOUT` if network core doesn't respond.

### `void send_hid_report_to_network_core(const hid_report_t *report)`

Packs a `hid_report_t` into 4 bytes and sends it to the network core via IPC.
Silently drops reports if IPC is not bound.

---

## Shared Types (`v2_bionic_palate.h`)

### `hid_report_t`

```c
typedef struct {
    uint8_t buttons;  /* Bit 0: left, Bit 1: right, Bit 2: middle */
    int8_t  x;        /* X-axis delta (signed, relative) */
    int8_t  y;        /* Y-axis delta (signed, relative) */
    int8_t  wheel;    /* Scroll wheel delta (signed) */
} hid_report_t;
```

### `touch_sample_t`

```c
typedef struct {
    uint16_t channel[4];    /* Raw ADC values per channel */
    uint32_t timestamp_ms;  /* Kernel uptime when sampled */
} touch_sample_t;
```

### `imu_sample_t`

```c
typedef struct {
    int16_t accel_x, accel_y, accel_z;
    int16_t gyro_x, gyro_y, gyro_z;
    uint32_t timestamp_ms;
} imu_sample_t;
```

### `ml_result_t`

```c
typedef struct {
    float tongue_confidence;
    float saliva_only_confidence;
    float combined_confidence;
    float dry_confidence;
    bool  valid;
} ml_result_t;
```

### `power_state_t`

```c
typedef enum {
    POWER_STATE_ACTIVE,
    POWER_STATE_IDLE,
    POWER_STATE_DEEP_SLEEP,
    POWER_STATE_CHARGING,
} power_state_t;
```
