# V2 Bionic Palate — Complete Material List

Consolidated procurement list for all development phases.
Prices in **CAD**. Last updated: February 2026.

---

## Phase 1: EVT (Breadboard Prototype)

### ICs & Dev Boards

| Qty | Part | Manufacturer | Part # | Price | Supplier | Notes |
|-----|------|--------------|--------|------:|----------|-------|
| 1 | nRF5340 Development Kit | Nordic Semiconductor | NRF5340-DK | $580.00 | Mouser Canada | Dual Cortex-M33, BLE 5.2, onboard J-Link |
| 1 | MEMS Expansion Shield | STMicroelectronics | X-NUCLEO-IKS02A1 | $95.00 | Mouser Canada | LSM6DSM IMU + LPS22HH baro, Arduino headers |
| 9 | 6-Axis IMU (raw chips) | Bosch Sensortec | BMI323 | $5.00 ea | Mouser Canada | LGA 2.5×3.0×0.9 mm, I2C 0x69 |
| 2 | NFC Energy Harvesting Eval Board | STMicroelectronics | ST25DV-DISCOVERY | $60.00 ea | Mouser Canada | I2C 0x57, energy harvesting + NFC tag |

### Power & Batteries

| Qty | Part | Manufacturer | Part # | Price | Supplier | Notes |
|-----|------|--------------|--------|------:|----------|-------|
| 3 | Solid-State Microbattery (samples) | Ensurge Micropower | SLB-series | Free | Ensurge | Apply at ensurge.com, 1–5 mAh SSB |
| 3 | LTO Battery (fallback) | Nichicon | SLB03070LR35 | $60.00 ea | DigiKey Canada | Lithium titanate, use if Ensurge unavailable |

### Cables & Connectors

| Qty | Part | Price | Supplier | Notes |
|-----|------|------:|----------|-------|
| 1 lot | Breadboard jumpers + SMA connectors | $100.00 | Amazon.ca | Assorted M/F jumpers, SMA for RF test |
| 2 | USB-C cables with UART adapters | $20.00 ea | Amazon.ca | CP2102 or FTDI USB-UART |

### Test Equipment

| Qty | Part | Price | Supplier | Notes |
|-----|------|------:|----------|-------|
| 1 | Multimeter (DMM) | $100.00 | Office supply | Basic voltage/current measurement |
| 1 | Bench power supply | $100.00 | Office supply | 0–30 V adjustable, current-limited |
| 1 | Oscilloscope | Free | USask lab | Borrowed from university |
| 1 | Logic analyser | Free | Sask Polytechnic lab | Borrowed from polytechnic |

### Wet Rig (Capacitive Touch Test Fixture)

| Qty | Part | Est. Price | Source | Notes |
|-----|------|------:|--------|-------|
| 1 sheet | Aluminium foil | $5.00 | Grocery store | Cut into 64× ~5 mm² sense pads |
| 1 | FR4 protoboard (100×100 mm) | $10.00 | Amazon.ca | Mount foil pads in 8×8 grid |
| 4 | 10 kΩ resistors (0805) | $1.00 | LCSC | RC filter series element |
| 4 | 100 pF capacitors (0805) | $1.00 | LCSC | RC filter shunt element |
| 1 | Peristaltic pump (12 V) | $30.00 | Amazon.ca | Saliva drip simulator |
| 1 | Silicone tubing (3 mm ID) | $8.00 | Amazon.ca | Pump to sense grid delivery |
| 500 mL | Isotonic saline (0.9% NaCl) | $5.00 | Pharmacy | ~1.4 S/m, mimics saliva conductivity |
| 5 | Cotton swabs + silicone tips | $5.00 | Amazon.ca | Tongue-mimic stylus |

**EVT Subtotal: ~CAD $1,425**

---

## Phase 2: DVT (Flex PCB + Mechanical)

### Active Components

| Qty | Part | Manufacturer | Part # | Package | Price | Supplier |
|-----|------|--------------|--------|---------|------:|----------|
| 1 | BLE SiP Module | Insight SiP | ISP2053 | LGA 8×8×1 mm | $18.00 | Insight SiP Direct |
| 1 | 6-Axis IMU | Bosch Sensortec | BMI323 | LGA 2.5×3×0.9 mm | $5.00 | Mouser Canada |
| 1 | NFC Energy Harvesting IC | STMicroelectronics | ST25DV64KC | BGA 3.6×3.6×0.8 mm | $4.50 | Mouser Canada |
| 1 | Piezoelectric Driver | Boreas Technologies | BOS1901 | LFCSP 5×5 mm | $8.00 | Boreas Direct |
| 1 | Buck-Boost DC-DC Converter | Texas Instruments | TPS63010 | DSBGA 2.0×1.5 mm | $3.50 | DigiKey Canada |
| 1 | Lithium Charger IC | Various | TP4056 | SOP-8 | $0.30 | LCSC |
| 1 | Solid-State Microbattery | Ensurge Micropower | SLB-series | 1.0×3.5×5 mm | $15.00 | Ensurge |

### Passive Components

| Qty | Part | Part # | Package | Price | Supplier |
|-----|------|--------|---------|------:|----------|
| 8 | 100 nF decoupling caps | GRM155R71C104K | 0402 | $0.02 ea | LCSC |
| 2 | 10 µF bulk caps | GRM188R61A106K | 0603 | $0.10 ea | LCSC |
| 2 | 47 nH NFC inductors | LQW15AN47NJ00 | 0402 | $0.15 ea | LCSC |
| 4 | 4.7 kΩ pull-up resistors | RC0402FR-074K7L | 0402 | $0.01 ea | LCSC |
| 4 | 10 kΩ RC filter resistors | RC0402FR-0710KL | 0402 | $0.01 ea | LCSC |

### Mechanical & Fabrication

| Qty | Part | Material | Price | Supplier | Notes |
|-----|------|----------|------:|----------|-------|
| 5 | 4-Layer Flex PCB (polyimide) | Kapton + LPI coverlay | $160.00 ea | PCBWay | 0.15 mm total thickness, 5-panel MOQ |
| 3 | Titanium Retention Frame | Ti-6Al-4V | $200.00 ea | Sask Polytechnic CNC | 5-axis CNC, includes setup |
| 1 | LSR Injection Mold (aluminium) | 6061-Al | $5,000.00 | Canadian mold shop | Core/cavity + runner + venting |
| 1 | Medical-Grade Liquid Silicone | NuSil MED-4940 | $250.00 | NuSil Direct | ISO 10993, Shore A 40 |

**DVT Subtotal: ~CAD $6,705**

---

## Software & Toolchain (Free)

| Tool | Version | Source |
|------|---------|--------|
| nRF Connect SDK | v2.4.0+ | developer.nordicsemi.com |
| Zephyr RTOS | (bundled with NCS) | zephyrproject.org |
| ARM GCC | v11.3+ | developer.arm.com |
| J-Link Software | Latest | segger.com |
| Edge Impulse Studio | Free tier | edgeimpulse.com |
| KiCad | v7+ | kicad.org |
| Python 3.10+ | Latest | python.org |
| west meta-tool | ≥1.0 | pip install west |
| imgtool (MCUboot) | ≥2.0 | pip install imgtool |

---

## Budget Summary

| Phase | Cost (CAD) | Timeline |
|-------|------:|----------|
| **EVT** — Breadboard prototype | $1,425 | Months 1–6 |
| **DVT** — Flex PCB + frame + mold | $6,705 | Months 7–10 |
| **Total** | **$8,130** | |

### Borrowed / Free Resources

- Oscilloscope — USask engineering lab
- Logic analyser — Sask Polytechnic electronics lab
- Ensurge SSB samples — free upon application
- All software toolchain — open-source or free tier

---

## Ordering Checklist

- [ ] **Mouser Canada** — nRF5340-DK, X-NUCLEO-IKS02A1, BMI323 ×9, ST25DV-DISCOVERY ×2, ST25DV64KC, BMI323 (DVT)
- [ ] **DigiKey Canada** — Nichicon LTO ×3, TPS63010
- [ ] **Insight SiP** — ISP2053 SiP module (request quote)
- [ ] **Boreas Technologies** — BOS1901 eval kit / samples (request quote)
- [ ] **Ensurge Micropower** — SLB-series SSB samples (apply online)
- [ ] **NuSil Technology** — MED-4940 LSR cartridge (request quote)
- [ ] **LCSC** — All 0402/0603 passives, TP4056
- [ ] **PCBWay** — 4-layer flex PCB (upload Gerbers when ready)
- [ ] **Sask Polytechnic** — Ti-6Al-4V CNC machining (schedule shop time)
- [ ] **Canadian mold shop** — Aluminium LSR mold (RFQ with 3D model)
- [ ] **Amazon.ca** — Jumpers, USB cables, pump, tubing, silicone tips
- [ ] **Local** — Multimeter, bench PSU, aluminium foil, saline
