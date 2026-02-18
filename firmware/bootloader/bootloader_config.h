/**
 * @file bootloader_config.h
 * @brief V2 Bionic Palate — MCUboot Bootloader Configuration
 *
 * Configures secure dual-bank firmware updates for the nRF5340.
 * Used by MCUboot to validate, swap, and boot application images.
 *
 * Flash Partition Layout (nRF5340 — 1 MB total):
 *
 *   0x00000000 - 0x0000BFFF  Bootloader (MCUboot)         48 KB
 *   0x0000C000 - 0x0007FFFF  Primary app slot             464 KB
 *   0x00080000 - 0x000F3FFF  Secondary app slot (OTA)     464 KB
 *   0x000F4000 - 0x000FDFFF  NVS (settings, bonding)       40 KB
 *   0x000FE000 - 0x000FFFFF  Scratch partition               8 KB
 *
 * Copyright (c) 2026 V2 Bionic Palate Project
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BOOTLOADER_CONFIG_H
#define BOOTLOADER_CONFIG_H

/* ── MCUboot Feature Flags ───────────────────────────────── */
#define MCUBOOT_USE_FLASH_AREA_ID       1
#define MCUBOOT_VALIDATE_PRIMARY_SLOT   1       /* Always validate app */
#define MCUBOOT_SWAP_USING_MOVE         1       /* Move-based swap (faster) */
#define MCUBOOT_BOOTSTRAP               1       /* Allow fallback to primary */
#define MCUBOOT_BOOT_MAX_ALIGN          8       /* 8-byte alignment */

/* ── Image Signing ───────────────────────────────────────── */
/*
 * Signing algorithm: Ed25519 (256-bit, faster than RSA-2048)
 * Key file: bootloader/imgtool_key.pem
 *
 * IMPORTANT: Generate a production key and NEVER commit it to git.
 *   $ imgtool keygen -k imgtool_key.pem -t ed25519
 */
#define MCUBOOT_SIGN_ED25519            1
#define MCUBOOT_KEY_FILE                "bootloader/imgtool_key.pem"

/* ── Image Slot Sizes ────────────────────────────────────── */
#define MCUBOOT_PRIMARY_SLOT_SIZE       (464 * 1024)    /* 464 KB */
#define MCUBOOT_SECONDARY_SLOT_SIZE     (464 * 1024)    /* 464 KB */
#define MCUBOOT_SCRATCH_SIZE            (8 * 1024)      /* 8 KB */

/* ── Downgrade Prevention ────────────────────────────────── */
#define MCUBOOT_DOWNGRADE_PREVENTION    1
#define MCUBOOT_HW_ROLLBACK_PROT       0       /* No hardware counter yet */

/* ── Logging ─────────────────────────────────────────────── */
#define MCUBOOT_LOG_LEVEL               MCUBOOT_LOG_LEVEL_INFO

#endif /* BOOTLOADER_CONFIG_H */
