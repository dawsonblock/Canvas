# V2 Bionic Palate

**Tongue-controlled BLE HID mouse with TinyML saliva rejection**

An intraoral assistive device that translates tongue movements into wireless mouse cursor control via Bluetooth Low Energy. Designed for individuals with upper-limb motor impairments.

## Key Features

- **Capacitive touch sensing** — 4-channel ADC grid detects tongue position on the palate
- **TinyML saliva rejection** — Edge Impulse neural network distinguishes tongue contact from saliva interference
- **BLE HID mouse** — Appears as a standard wireless mouse on Windows, macOS, Linux, Android, iOS
- **IMU gesture detection** — BMI323 accelerometer detects jaw taps for left/right click
- **Haptic feedback** — BOS1901 piezo actuator provides bone-conduction vibrotactile confirmation
- **NFC wireless charging** — ST25DV energy harvesting charges an Ensurge solid-state microbattery
- **OTA firmware updates** — MCUboot dual-bank secure updates via BLE

## Hardware

| Component | Part | Role |
|-----------|------|------|
| SoC | Nordic nRF5340 (dual Cortex-M33) | BLE radio + sensor processing |
| IMU | Bosch BMI323 | Jaw-tap gesture detection |
| NFC | ST25DV64KC | Wireless charging + NFC tag |
| Haptic | BOS1901 | Piezoelectric feedback driver |
| Battery | Ensurge SSB (1–5 mAh) | Solid-state microbattery |
| DC-DC | TPS63010 | Buck-boost to 3.3V rail |

See [`hardware/bom_evt.csv`](hardware/bom_evt.csv) for the full EVT bill of materials and [`hardware/bom_dvt.csv`](hardware/bom_dvt.csv) for the DVT flex PCB BOM.

## Project Structure

```
v2-bionic-palate/
├── firmware/
│   ├── v2-main/
│   │   ├── src/                    # Application core C sources
│   │   │   ├── main.c              # Entry point + init
│   │   │   ├── ble_hid.c           # BLE HID mouse service
│   │   │   ├── sensor_fusion.c     # IMU + capacitive touch
│   │   │   ├── tinyml_saliva.c     # Edge Impulse inference
│   │   │   ├── power_mgmt.c        # NFC charging + sleep states
│   │   │   ├── haptic.c            # Piezo haptic driver
│   │   │   └── ipc_comm.c          # App ↔ Net core IPC
│   │   ├── app_core/prj.conf       # App core Kconfig
│   │   ├── net_core/               # Network core (BLE controller)
│   │   ├── CMakeLists.txt          # Build system
│   │   └── *.overlay               # Devicetree overlay
│   ├── ml_models/                  # Edge Impulse model binaries
│   ├── bootloader/                 # MCUboot config + signing key
│   └── build_scripts/              # Build, flash, OTA signing
├── hardware/                       # BOMs, schematics
├── ai_training/                    # ML data collection + preprocessing
└── deployment/                     # Signed releases + docs
```

## Quick Start (EVT)

### Prerequisites

- nRF5340 DK (PCA10095)
- nRF Connect SDK v2.4.0+ installed (`west` meta-tool)
- ARM GCC cross-compiler (`arm-none-eabi-gcc` v11.3+)
- J-Link software

### Build & Flash

```bash
# Build both cores
./firmware/build_scripts/build_all.sh

# Flash to DK (J-Link connected)
./firmware/build_scripts/flash_both.sh

# Open serial monitor
screen /dev/tty.usbmodem* 115200
# Expected: "V2 Bionic Palate — Application Core"
#           "BLE HID advertising started"
```

### Train Saliva Rejection Model

```bash
# Collect data from wet rig
cd ai_training
pip install -r ../requirements.txt
python prepare_training_data.py --port /dev/ttyACM0 --duration 3600

# Preprocess for Edge Impulse
python preprocessing.py --input training_data/saliva_signatures.csv

# Upload processed CSVs to Edge Impulse Studio, train, export as Zephyr C++ lib
# Extract to firmware/v2-main/src/ei_model/ and rebuild
```

### Sign OTA Update

```bash
python firmware/build_scripts/ota_sign_image.py --version 2.0.1
```

## Development Timeline

| Phase | Months | Milestone |
|-------|--------|-----------|
| **EVT** | 1–6 | Breadboard proof-of-concept on nRF5340 DK |
| **DVT** | 7–10 | Flex PCB + titanium frame + injection mold |
| **PVT** | 11–14 | Human trials + biocompatibility + regulatory |
| **Launch** | 15–18 | Beta program + FDA/Health Canada submission |

## Documentation

- [Assembly Guide](deployment/documentation/ASSEMBLY_GUIDE.md)
- [Troubleshooting](deployment/documentation/TROUBLESHOOTING.md)
- [API Reference](deployment/documentation/API_REFERENCE.md)
- [Changelog](deployment/firmware_releases/CHANGELOG.md)

## License

Apache-2.0 — See [LICENSE](LICENSE) for details.

## Location

Designed and manufactured in **Saskatoon, Saskatchewan, Canada**.
