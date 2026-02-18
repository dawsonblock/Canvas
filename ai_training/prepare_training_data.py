#!/usr/bin/env python3
"""
V2 Bionic Palate — Capacitive Touch Training Data Collection

Collects raw ADC data from the breadboard wet rig via UART serial
and generates labeled CSV files for Edge Impulse model training.

Four recording sessions:
  1. Dry baseline      — no touch, no moisture
  2. Tongue touch      — silicone-tip stylus across 8×8 grid
  3. Saliva only       — saline drip (1.4 S/m) with no touch
  4. Combined          — tongue touch during saline drip

Hardware setup:
  - nRF5340 DK with 4-channel capacitive touch ADC
  - Peristaltic pump for saline drip @ 0.5 mL/min
  - Stylus with silicone tip (tongue mimic)

Usage:
    python3 prepare_training_data.py --port /dev/ttyACM0 --duration 3600

Copyright (c) 2026 V2 Bionic Palate Project
SPDX-License-Identifier: Apache-2.0
"""

import argparse
import csv
import time
from datetime import datetime
from pathlib import Path

try:
    import serial
except ImportError:
    raise SystemExit(
        "ERROR: pyserial not installed. Run: pip install pyserial"
    )

# ── Defaults ────────────────────────────────────────────────
BAUD_RATE = 115200
NUM_CHANNELS = 4
SAMPLE_RATE_HZ = 100
OUTPUT_DIR = Path(__file__).parent / "training_data"


def open_serial(port: str) -> serial.Serial:
    """Open UART connection to nRF5340 DK."""
    ser = serial.Serial(port, BAUD_RATE, timeout=1.0)
    time.sleep(0.5)  # Wait for device reset
    ser.reset_input_buffer()
    return ser


def parse_adc_line(line: str):
    """
    Parse a line of ADC data from the firmware debug output.
    Expected format: 'ADC:<ch0>,<ch1>,<ch2>,<ch3>'
    Returns list of 4 integer values, or None if parse fails.
    """
    line = line.strip()
    if not line.startswith("ADC:"):
        return None
    try:
        values = [int(v) for v in line[4:].split(",")]
        if len(values) == NUM_CHANNELS:
            return values
    except ValueError:
        pass
    return None


def record_session(ser: serial.Serial, label: str, duration_sec: int,
                   output_path: Path, grid_mode: bool = False):
    """
    Record one session of ADC data to CSV.

    Args:
        ser: Open serial connection
        label: Classification label for this session
        duration_sec: Recording duration in seconds
        output_path: CSV file path
        grid_mode: If True, compute grid position from elapsed time
    """
    samples = []
    start_time = time.monotonic()
    sample_count = 0

    print(f"\n[REC] Session: '{label}' for {duration_sec}s → {output_path.name}")
    print(f"      Start at: {datetime.now().isoformat()}")

    while (time.monotonic() - start_time) < duration_sec:
        try:
            raw_line = ser.readline().decode("utf-8", errors="replace")
        except serial.SerialException:
            print("[!] Serial read error — retrying")
            time.sleep(0.01)
            continue

        values = parse_adc_line(raw_line)
        if values is None:
            continue

        elapsed_ms = int((time.monotonic() - start_time) * 1000)
        row = {
            "timestamp_ms": elapsed_ms,
            "channel_0": values[0],
            "channel_1": values[1],
            "channel_2": values[2],
            "channel_3": values[3],
            "label": label,
        }

        if grid_mode:
            # Cycle through 8×8 grid, ~45 seconds per cell
            grid_position = (elapsed_ms // 45000) % 64
            row["grid_x"] = grid_position % 8
            row["grid_y"] = grid_position // 8

        samples.append(row)
        sample_count += 1

        if sample_count % (SAMPLE_RATE_HZ * 30) == 0:
            elapsed = time.monotonic() - start_time
            print(f"      {elapsed:.0f}s — {sample_count} samples collected")

    # Write CSV
    output_path.parent.mkdir(parents=True, exist_ok=True)
    fieldnames = list(samples[0].keys()) if samples else []
    with open(output_path, "w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(samples)

    rate = sample_count / duration_sec if duration_sec > 0 else 0
    print(f"      Done: {sample_count} samples ({rate:.1f} Hz avg)")
    return samples


def main():
    parser = argparse.ArgumentParser(
        description="Collect capacitive touch training data from wet rig")
    parser.add_argument("--port", required=True, help="Serial port (e.g. /dev/ttyACM0)")
    parser.add_argument("--duration", type=int, default=3600,
                        help="Duration per session in seconds (default: 3600)")
    parser.add_argument("--session", choices=["all", "dry", "touch", "saliva", "combined"],
                        default="all", help="Which session(s) to record")
    args = parser.parse_args()

    ser = open_serial(args.port)
    print(f"Connected to {args.port} @ {BAUD_RATE} baud")

    sessions = {
        "dry":      ("dry_air",                 False),
        "touch":    ("tongue_touch",             True),
        "saliva":   ("saliva_only",              False),
        "combined": ("tongue_saliva_combined",   True),
    }

    to_run = sessions.keys() if args.session == "all" else [args.session]

    all_samples = []
    for name in to_run:
        label, grid = sessions[name]
        out_file = OUTPUT_DIR / f"{name}_session.csv"

        input(f"\n>>> Press ENTER to start '{name}' session "
              f"({args.duration}s). Prepare rig accordingly.")

        samples = record_session(ser, label, args.duration, out_file, grid)
        all_samples.extend(samples)

    # Write combined dataset
    if len(all_samples) > 0:
        combined_path = OUTPUT_DIR / "saliva_signatures.csv"
        fieldnames = list(all_samples[0].keys())
        with open(combined_path, "w", newline="") as f:
            writer = csv.DictWriter(f, fieldnames=fieldnames)
            writer.writeheader()
            writer.writerows(all_samples)
        hours = len(all_samples) / SAMPLE_RATE_HZ / 3600
        print(f"\n[✓] Combined dataset: {len(all_samples)} samples ({hours:.1f} hours)")
        print(f"    Saved to: {combined_path}")

    ser.close()
    print("\nData collection complete. Upload to Edge Impulse Studio for training.")


if __name__ == "__main__":
    main()
