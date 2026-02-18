# V2 Bionic Palate — Assembly Guide

Step-by-step instructions for building the device at each development phase.

---

## Phase 1: EVT Breadboard Build

### 1.1 Power Distribution

1. Connect the nRF5340 DK via USB-C to your development host.
2. For battery-powered testing:
   - Wire **ST25DV EH output** → **TP4056 charge input** (5V peak, rectified)
   - Wire **TP4056 BATT+/BATT−** → **Ensurge SSB** (or Nichicon LTO fallback)
   - Wire **Battery output** → **TPS63010 VIN** (2.5–5V input)
   - Wire **TPS63010 VOUT** → **3.3V rail** on breadboard
   - Wire **3.3V rail** → **nRF5340 DK external VDD** pin

### 1.2 Sensor Wiring

**BMI323 IMU (I2C):**

| BMI323 Pin | nRF5340 DK Pin | Function |
|------------|----------------|----------|
| SDA        | P0.26          | I2C0 data |
| SCL        | P0.27          | I2C0 clock |
| INT1       | P0.04          | Gesture interrupt |
| INT2       | P0.05          | Free-fall interrupt |
| VDD        | 3.3V rail      | Power |
| GND        | GND rail       | Ground |

**ST25DV NFC (I2C):**

| ST25DV Pin | nRF5340 DK Pin | Function |
|------------|----------------|----------|
| SDA        | P0.26          | I2C0 data (shared bus) |
| SCL        | P0.27          | I2C0 clock (shared bus) |
| EH         | P0.06          | Energy harvest output |
| VDD        | 3.3V rail      | Power |
| GND        | GND rail       | Ground |

**Capacitive Touch ADC (4 channels):**

| Sense Line | nRF5340 DK Pin | SAADC Channel |
|------------|----------------|---------------|
| Touch 0    | P0.02          | AIN0 |
| Touch 1    | P0.03          | AIN1 |
| Touch 2    | P0.28          | AIN4 |
| Touch 3    | P0.29          | AIN5 |

Each sense line uses an RC filter on the breadboard:
- 10kΩ resistor in series
- 100pF capacitor to GND
- Aluminium foil pad (~5mm²) as the sense electrode

**BOS1901 Haptic Driver:**

| BOS1901 Pin | nRF5340 DK Pin | Function |
|-------------|----------------|----------|
| EN          | P0.30          | Enable (active high) |
| VDD         | 5V boost out   | Power (from TPS63010 boost mode) |
| GND         | GND rail       | Ground |

### 1.3 Capacitive Touch Wet Rig

1. Cut 64 squares of aluminium foil (~5mm each) in an 8×8 grid
2. Space 1mm apart on a breadboard or FR4 protoboard
3. Connect each column of 2 pads to one ADC channel (4 columns × 2 rows = 8×8 approximation via 4-channel readout)
4. Build the RC charge-readout circuit for each channel
5. Prepare the silicone-tip stylus (tongue mimic) from a cotton swab + silicone tubing
6. Set up peristaltic pump with isotonic saline (0.9% NaCl, ~1.4 S/m conductivity)

### 1.4 First Boot Verification

```bash
# Build and flash
./firmware/build_scripts/build_all.sh --pristine
./firmware/build_scripts/flash_both.sh

# Monitor serial output
screen /dev/tty.usbmodem* 115200
```

Expected output:
```
V2 Bionic Palate — Application Core
Firmware 2.0.0
IPC to network core: OK
BLE HID advertising started as "Bionic_Palate_V2"
BMI323 IMU ready @ I2C 0x69
Capacitive touch ADC: 4 channels configured (AIN0,1,4,5)
TinyML saliva rejection: OK
Power management: OK
Haptic driver ready (P0.30)
Calibrating touch baseline (hold still, keep dry)...
  ch0 baseline: 2510.0
  ch1 baseline: 2498.0
  ch2 baseline: 2523.0
  ch3 baseline: 2505.0
Calibration complete
All subsystems initialised — device is live
```

---

## Phase 2: DVT Flex PCB Assembly

### 2.1 Component Soldering Order

1. **Insight SiP ISP2053** — Reflow solder (centre of rear section)
2. **TPS63010 DC-DC** — Hot-air reflow (rear section, near battery pads)
3. **ST25DV NFC IC** — BGA reflow (middle section)
4. **BMI323 IMU** — LGA reflow (front section)
5. **BOS1901 Piezo Driver** — LFCSP reflow (front section)
6. **Passive components** — All 0402 caps/resistors/inductors (reflow)
7. **Ensurge SSB battery** — Conductive adhesive attach (rear section)
8. **NFC matching network** — Tune with VNA after assembly

### 2.2 Fold Procedure

1. Identify fold lines marked on the PCB silkscreen
2. Use a heated mandrel (80°C) to soften polyimide at fold regions
3. **Fold #1**: Rear → middle transition (~90° around palate curve)
4. **Fold #2**: Middle → front transition (8–12mm radius)
5. Inspect: No trace cracking, no delamination at folds
6. Electrical continuity check across each fold line

### 2.3 Titanium Frame Assembly

1. Receive CNC-machined Ti-6Al-4V frame from Sask Polytechnic
2. Verify dimensions with calipers (±0.05mm tolerance)
3. Test-fit frame on 3D-printed palate model
4. Slide folded flex PCB into frame keyways
5. Secure with medical-grade adhesive (Loctite M-31CL)
6. Cure adhesive at room temperature for 24 hours

### 2.4 Silicone Overmolding

1. Place titanium frame + flex PCB assembly into mold cavity
2. Close mold; inject NuSil MED-4940 LSR
3. Vacuum degas at 0.5 bar for 2 minutes
4. Cure at 160°C for 3 minutes
5. Demold carefully; trim injection gates
6. Inspect for air bubbles under 10× magnification
7. Sterilise batch (gamma irradiation 25 kGy)

---

## Phase 3: Final Device Testing

1. Flash firmware via J-Link (SWD pads on flex PCB edge)
2. Pair with test host via BLE
3. Validate touch tracking accuracy vs. EVT breadboard baseline
4. Measure power consumption with Nordic Power Profiler Kit
5. NFC charge test: place on charging dock, verify battery voltage rises
6. Wear test: 30 minutes in-vivo, check comfort and retention
