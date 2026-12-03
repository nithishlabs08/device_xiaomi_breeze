#
# Copyright (C) 2023-2026 The Android Open Source Project
#
# SPDX-License-Identifier: Apache-2.0
#

# Configure core_64_bit.mk
$(call inherit-product, $(SRC_TARGET_DIR)/product/core_64_bit.mk)

# Configure full_base_telephony.mk
$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base_telephony.mk)

# Minimal Infinity-X Core-GApps profile
INFINITY_MINIMAL := true

# Inherit Infinity-X breeze configuration
$(call inherit-product, device/xiaomi/breeze/infinityx.mk)

PRODUCT_NAME := infinity_breeze_mini
