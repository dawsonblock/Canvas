#!/usr/bin/env python3
"""
V2 Bionic Palate — OTA Firmware Signing Tool

Signs compiled firmware binaries for secure Over-The-Air (OTA) delivery
via MCUboot's dual-bank update mechanism.

Usage:
    python3 ota_sign_image.py [--version X.Y.Z] [--key path/to/key.pem]

Prerequisites:
    pip install imgtool cryptography

Copyright (c) 2026 V2 Bionic Palate Project
SPDX-License-Identifier: Apache-2.0
"""

import argparse
import hashlib
import os
import subprocess
import sys
from pathlib import Path

# ── Defaults ─────────────────────────────────────────────────
PROJECT_ROOT = Path(__file__).resolve().parent.parent
DEFAULT_KEY = PROJECT_ROOT / "bootloader" / "imgtool_key.pem"
BUILD_DIR = PROJECT_ROOT / "build"
BUILD_NET_DIR = PROJECT_ROOT / "build_net"
RELEASE_DIR = PROJECT_ROOT.parent / "deployment" / "firmware_releases"

SLOT_SIZE = 464 * 1024  # 464 KB (must match bootloader_config.h)
ALIGN = 8


def generate_key_if_missing(key_path: Path) -> None:
    """Generate an Ed25519 signing key if one doesn't exist."""
    if key_path.exists():
        return

    print(f"[!] No signing key found. Generating Ed25519 key: {key_path}")
    key_path.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(
        ["imgtool", "keygen", "-k", str(key_path), "-t", "ed25519"],
        check=True,
    )
    print(f"[✓] Key generated. BACK THIS UP and do NOT commit to git.")


def sign_image(binary: Path, key: Path, output: Path, version: str) -> str:
    """Sign a firmware binary and return its SHA-256 checksum."""
    print(f"[>] Signing: {binary.name} → {output.name}")
    subprocess.run(
        [
            "imgtool", "sign",
            "--key", str(key),
            "--align", str(ALIGN),
            "--version", version,
            "--header-size", "0x200",
            "--slot-size", str(SLOT_SIZE),
            "--pad",
            str(binary),
            str(output),
        ],
        check=True,
    )

    sha256 = hashlib.sha256(output.read_bytes()).hexdigest()
    size_kb = output.stat().st_size / 1024
    print(f"    SHA-256: {sha256}")
    print(f"    Size:    {size_kb:.1f} KB")
    return sha256


def combine_images(app_bin: Path, net_bin: Path, out: Path) -> None:
    """Concatenate app + net core binaries into a single update file."""
    with open(out, "wb") as f:
        f.write(app_bin.read_bytes())
        f.write(net_bin.read_bytes())
    print(f"[>] Combined image: {out.name} ({out.stat().st_size / 1024:.1f} KB)")


def main():
    parser = argparse.ArgumentParser(description="Sign V2 Bionic Palate firmware")
    parser.add_argument("--version", default="2.0.0", help="Firmware version (X.Y.Z)")
    parser.add_argument("--key", type=Path, default=DEFAULT_KEY, help="Signing key path")
    parser.add_argument("--app-only", action="store_true", help="Sign app core only")
    args = parser.parse_args()

    RELEASE_DIR.mkdir(parents=True, exist_ok=True)

    # Ensure we have a signing key
    generate_key_if_missing(args.key)

    # Locate build artifacts
    app_bin = BUILD_DIR / "zephyr" / "app_update.bin"
    net_bin = BUILD_NET_DIR / "zephyr" / "app_update.bin"

    # Fallback to zephyr.bin if app_update.bin doesn't exist
    if not app_bin.exists():
        app_bin = BUILD_DIR / "zephyr" / "zephyr.bin"
    if not net_bin.exists():
        net_bin = BUILD_NET_DIR / "zephyr" / "zephyr.bin"

    if not app_bin.exists():
        print(f"[✗] App binary not found: {app_bin}")
        print("    Run build_all.sh first.")
        sys.exit(1)

    # Sign application core
    app_signed = RELEASE_DIR / f"v{args.version}-app-signed.bin"
    app_sha = sign_image(app_bin, args.key, app_signed, args.version)

    if not args.app_only and net_bin.exists():
        # Sign network core
        net_signed = RELEASE_DIR / f"v{args.version}-net-signed.bin"
        net_sha = sign_image(net_bin, args.key, net_signed, args.version)

        # Combined OTA package
        combined = RELEASE_DIR / f"v{args.version}-signed.ota"
        combine_images(app_signed, net_signed, combined)

    # Write checksum file
    checksum_file = RELEASE_DIR / f"v{args.version}-checksums.sha256"
    with open(checksum_file, "w") as f:
        f.write(f"{app_sha}  v{args.version}-app-signed.bin\n")
        if not args.app_only and net_bin.exists():
            f.write(f"{net_sha}  v{args.version}-net-signed.bin\n")

    print()
    print("=" * 50)
    print(f" Release v{args.version} signed successfully!")
    print(f" Output: {RELEASE_DIR}")
    print("=" * 50)


if __name__ == "__main__":
    main()
