# Changelog

All notable changes to V2 Bionic Palate firmware.

Format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).
Versioning follows [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

---

## [2.0.0] — Unreleased

### Added

- Dual-core firmware for nRF5340 (app core + network core)
- BLE HID mouse service with 3-button + scroll wheel report map
- 4-channel capacitive touch sensing via SAADC at 100 Hz
- BMI323 IMU integration for jaw-tap gesture detection (single + double tap)
- TinyML saliva rejection classifier (Edge Impulse, threshold fallback)
- Centroid-based tongue position → cursor delta mapping
- NFC field detection for wireless charging state management
- Power state machine: ACTIVE → IDLE → DEEP_SLEEP → CHARGING
- BOS1901 haptic feedback driver (click, buzz, custom patterns)
- OpenAMP/RPMsg IPC between application and network cores
- MCUboot dual-bank OTA update support with Ed25519 signing
- Build scripts: `build_all.sh`, `flash_both.sh`, `ota_sign_image.py`
- ML training data collection tool (`prepare_training_data.py`)
- Training data preprocessing pipeline (`preprocessing.py`)
- EVT and DVT bills of materials
- Assembly guide, troubleshooting guide, and API reference

### Hardware Targets

- **EVT:** nRF5340 DK (PCA10095) breadboard build
- **DVT:** 4-layer polyimide flex PCB + Insight SiP ISP2053
