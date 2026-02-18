# V2 Bionic Palate — Troubleshooting

Common issues and solutions during development and testing.

---

## Build Issues

### `west build` fails with "Zephyr base not found"

**Cause:** `ZEPHYR_BASE` environment variable not set.

```bash
# Set Zephyr base (adjust path to your nRF Connect SDK install)
export ZEPHYR_BASE=~/repos/ncs/zephyr
source ~/repos/ncs/zephyr/zephyr-env.sh
```

### CMake error: "Could not find toolchain"

**Cause:** ARM GCC cross-compiler not in `PATH`.

```bash
# Install on macOS
brew install --cask gcc-arm-embedded

# Install on Ubuntu
sudo apt install gcc-arm-none-eabi

# Verify
arm-none-eabi-gcc --version
```

### "Edge Impulse model not found" warning

**Cause:** The `ei_model/` directory hasn't been populated yet.

This is expected during early EVT. The firmware falls back to a threshold-based
classifier. To enable the ML model:

1. Train your model in Edge Impulse Studio
2. Export as "C++ Library" targeting Zephyr
3. Extract to `firmware/v2-main/src/ei_model/`
4. Rebuild with `./firmware/build_scripts/build_all.sh --pristine`

---

## Flash Issues

### "ERROR: Could not connect to J-Link"

1. Verify USB cable is connected to the **J-Link USB** port (not the nRF USB port)
2. Check J-Link software is installed: `JLinkExe --version`
3. Try `nrfjprog --recover` to factory-reset the chip's access port protection
4. On macOS, grant Terminal access in System Preferences → Privacy & Security

### Flash succeeds but no serial output

1. Verify you're connected to the correct serial port:
   - macOS: `ls /dev/tty.usbmodem*`
   - Linux: `ls /dev/ttyACM*`
2. Check baud rate is **115200**
3. Press the **RESET** button on the DK
4. Try a different USB cable (some cables are charge-only)

### "Bootloader validation failed"

**Cause:** Image was not signed, or signed with the wrong key.

```bash
# Re-sign with correct key
python firmware/build_scripts/ota_sign_image.py --key firmware/bootloader/imgtool_key.pem
```

---

## BLE Issues

### Device not discoverable

1. Confirm firmware is running (check serial output for "BLE HID advertising started")
2. On the host device, ensure Bluetooth is enabled and scanning
3. Try `nrfjprog --reset` to restart advertising
4. Check that no other device is already connected (max 1 connection)

### Pairing fails

1. Delete existing pairing on the host: remove "Bionic_Palate_V2" from Bluetooth settings
2. Reset device bonding info: erase NVS partition with `nrfjprog --erasepage 0xF4000-0xFE000`
3. Re-flash and re-pair

### Cursor not moving after pairing

1. Verify HID notifications are enabled (serial log: "HID notifications enabled")
2. Check that the host OS recognises the device as a mouse (not a generic BLE device)
3. On macOS: System Preferences → Bluetooth → verify "Connected" status
4. Try touching the capacitive sense pads — look for ADC value changes in serial output

### High latency (cursor lag >100ms)

1. Check connection interval: should be 7.5ms (see `prj.conf` BLE settings)
2. Reduce TinyML inference period if needed (currently 10ms)
3. Ensure no other BLE devices are interfering (2.4 GHz congestion)
4. Test with a BLE sniffer (nRF Sniffer for Wireshark)

---

## Sensor Issues

### BMI323 IMU not detected ("BMI323 not found" warning)

1. Verify I2C wiring: SDA → P0.26, SCL → P0.27
2. Check pull-up resistors on SDA/SCL (4.7kΩ to 3.3V)
3. Confirm I2C address: default is **0x69** (SDO pin high) or 0x68 (SDO pin low)
4. Use `i2cdetect` or a logic analyser to verify bus activity

### ADC readings stuck at 0 or 4095

1. Check that ADC input pins (P0.02, P0.03, P0.28, P0.29) are wired to sense pads
2. Verify RC filter components: 10kΩ series resistor + 100pF cap to GND
3. Confirm 3.3V rail is stable (measure with multimeter)
4. Test with a known voltage source to rule out ADC hardware issues

### Capacitive touch baseline unstable

1. Allow 5+ seconds of settling time after power-on before calibration
2. Keep hands away from the breadboard during calibration
3. Reduce environmental noise: move away from motors, fluorescent lights
4. Increase calibration sample count (default: 50 samples)

### Jaw tap not detected

1. Verify IMU INT1 pin is wired to P0.04
2. Check interrupt polarity: active-LOW with internal pull-up
3. Lower the tap threshold in `v2_bionic_palate.h` (default: 2000 mg)
4. Test with `sensor_sample_fetch()` in a polling loop to verify raw accel data

---

## TinyML Issues

### Model accuracy <90% on device

1. Collect more training data (target: 3+ hours per class)
2. Ensure wet rig saline conductivity matches real saliva (~1.4 S/m)
3. Re-balance classes in preprocessing (use `--no-balance` flag to check raw distribution)
4. Try increasing NN complexity in Edge Impulse (add a hidden layer)

### Inference takes >10ms

1. Check model size — should be <100 KB compiled
2. Ensure FPU is enabled (`CONFIG_FPU=y` in prj.conf)
3. Reduce feature vector size (try 5-sample window instead of 10)
4. Use Edge Impulse's EON Tuner for latency optimisation

### False positives (saliva misidentified as touch)

1. This is the primary challenge — see `ai_training/preprocessing.py`
2. Add more "saliva_only" training samples with varying drip rates
3. Increase `ML_TONGUE_CONFIDENCE_MIN` threshold (default: 0.70)
4. Decrease `ML_SALIVA_CONFIDENCE_MAX` threshold (default: 0.20)

---

## Power Issues

### Device drains battery in <1 hour

1. Normal for EVT on DK (DK has high quiescent draw from debugger)
2. Check that IDLE and DEEP_SLEEP states are triggering (see serial log)
3. For DVT: verify TPS63010 efficiency at low-current loads
4. Target: <5 mW average in active mode, <50 µW in deep sleep

### NFC charging not working

1. Verify 13.56 MHz RF field is present (use NFC-capable phone as test source)
2. Check ST25DV EH output pin with oscilloscope
3. Verify TP4056 charge indicator LED
4. Measure voltage at battery terminals during charging
