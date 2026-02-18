#!/usr/bin/env python3
"""
V2 Bionic Palate — Training Data Preprocessing

Loads raw CSV data from the wet rig, normalises it, extracts sliding-window
features, and exports in the format expected by Edge Impulse Studio.

Pipeline:
  1. Load CSV (timestamp, 4 ADC channels, label)
  2. Remove corrupt / out-of-range readings
  3. Normalise ADC values to 0.0–1.0 (12-bit → float)
  4. Segment into 100ms sliding windows (10 samples × 4 channels = 40 features)
  5. Balance classes via undersampling
  6. Export as Edge Impulse compatible CSV / CBOR

Copyright (c) 2026 V2 Bionic Palate Project
SPDX-License-Identifier: Apache-2.0
"""

import argparse
import json
from pathlib import Path

import numpy as np
import pandas as pd

# ── Constants ───────────────────────────────────────────────
ADC_RESOLUTION = 4096
WINDOW_SIZE = 10          # samples per window
NUM_CHANNELS = 4
FEATURE_SIZE = WINDOW_SIZE * NUM_CHANNELS  # 40
SAMPLE_RATE_HZ = 100
WINDOW_STRIDE = 5         # 50% overlap


def load_and_clean(csv_path: Path) -> pd.DataFrame:
    """Load CSV and remove invalid readings."""
    df = pd.read_csv(csv_path)

    required_cols = ["channel_0", "channel_1", "channel_2", "channel_3", "label"]
    for col in required_cols:
        if col not in df.columns:
            raise ValueError(f"Missing column: {col}")

    initial = len(df)

    # Remove out-of-range ADC values (0–4095 for 12-bit)
    for ch in range(NUM_CHANNELS):
        col = f"channel_{ch}"
        df = df[(df[col] >= 0) & (df[col] < ADC_RESOLUTION)]

    # Remove rows with missing labels
    df = df.dropna(subset=["label"])

    removed = initial - len(df)
    if removed > 0:
        print(f"  Removed {removed} invalid rows ({removed/initial*100:.1f}%)")

    return df.reset_index(drop=True)


def normalise(df: pd.DataFrame) -> pd.DataFrame:
    """Normalise ADC values to 0.0–1.0."""
    for ch in range(NUM_CHANNELS):
        col = f"channel_{ch}"
        df[col] = df[col].astype(float) / ADC_RESOLUTION
    return df


def extract_windows(df: pd.DataFrame) -> tuple:
    """
    Segment into sliding windows.
    Returns (features: np.ndarray [N, 40], labels: np.ndarray [N])
    """
    channels = np.column_stack([
        df[f"channel_{ch}"].values for ch in range(NUM_CHANNELS)
    ])
    labels_raw = df["label"].values

    features_list = []
    labels_list = []

    for start in range(0, len(channels) - WINDOW_SIZE + 1, WINDOW_STRIDE):
        window = channels[start:start + WINDOW_SIZE]
        feature_vec = window.flatten()  # 10 × 4 = 40

        # Label = majority vote in window
        window_labels = labels_raw[start:start + WINDOW_SIZE]
        unique, counts = np.unique(window_labels, return_counts=True)
        majority_label = unique[np.argmax(counts)]

        features_list.append(feature_vec)
        labels_list.append(majority_label)

    features = np.array(features_list, dtype=np.float32)
    labels = np.array(labels_list)
    return features, labels


def balance_classes(features: np.ndarray, labels: np.ndarray) -> tuple:
    """Undersample majority classes to match the smallest class."""
    classes, counts = np.unique(labels, return_counts=True)
    min_count = counts.min()

    balanced_f = []
    balanced_l = []

    rng = np.random.default_rng(seed=42)
    for cls in classes:
        mask = labels == cls
        indices = np.where(mask)[0]
        chosen = rng.choice(indices, size=min_count, replace=False)
        balanced_f.append(features[chosen])
        balanced_l.append(labels[chosen])

    return np.concatenate(balanced_f), np.concatenate(balanced_l)


def export_edge_impulse_csv(features: np.ndarray, labels: np.ndarray,
                            output_dir: Path):
    """Export per-class CSV files for Edge Impulse Data Forwarder."""
    output_dir.mkdir(parents=True, exist_ok=True)

    classes = np.unique(labels)
    for cls in classes:
        mask = labels == cls
        cls_features = features[mask]

        out_path = output_dir / f"{cls}.csv"
        header = [f"f{i}" for i in range(FEATURE_SIZE)]

        df = pd.DataFrame(cls_features, columns=header)
        df.to_csv(out_path, index=False)
        print(f"  {cls}: {len(df)} windows → {out_path.name}")


def export_summary(features: np.ndarray, labels: np.ndarray,
                   output_path: Path):
    """Write a JSON summary of the processed dataset."""
    classes, counts = np.unique(labels, return_counts=True)
    summary = {
        "total_windows": int(len(labels)),
        "feature_size": FEATURE_SIZE,
        "window_size_samples": WINDOW_SIZE,
        "window_stride_samples": WINDOW_STRIDE,
        "sample_rate_hz": SAMPLE_RATE_HZ,
        "num_channels": NUM_CHANNELS,
        "classes": {str(c): int(n) for c, n in zip(classes, counts)},
        "feature_stats": {
            "mean": float(features.mean()),
            "std": float(features.std()),
            "min": float(features.min()),
            "max": float(features.max()),
        },
    }
    with open(output_path, "w") as f:
        json.dump(summary, f, indent=2)
    print(f"\n  Summary → {output_path.name}")


def main():
    parser = argparse.ArgumentParser(description="Preprocess wet rig training data")
    parser.add_argument("--input", type=Path,
                        default=Path("training_data/saliva_signatures.csv"),
                        help="Input CSV from data collection")
    parser.add_argument("--output", type=Path,
                        default=Path("training_data/processed"),
                        help="Output directory for processed data")
    parser.add_argument("--no-balance", action="store_true",
                        help="Skip class balancing")
    args = parser.parse_args()

    print(f"Loading: {args.input}")
    df = load_and_clean(args.input)
    print(f"  {len(df)} clean samples")

    df = normalise(df)
    print("  Normalised to [0, 1]")

    features, labels = extract_windows(df)
    print(f"  {len(features)} windows (size={FEATURE_SIZE}, stride={WINDOW_STRIDE})")

    classes, counts = np.unique(labels, return_counts=True)
    for cls, cnt in zip(classes, counts):
        print(f"    {cls}: {cnt}")

    if not args.no_balance:
        features, labels = balance_classes(features, labels)
        print(f"  Balanced to {len(features)} windows")

    print(f"\nExporting to: {args.output}/")
    export_edge_impulse_csv(features, labels, args.output)
    export_summary(features, labels, args.output / "dataset_summary.json")

    print("\nDone. Upload the CSV files to Edge Impulse Studio → Data Acquisition.")


if __name__ == "__main__":
    main()
