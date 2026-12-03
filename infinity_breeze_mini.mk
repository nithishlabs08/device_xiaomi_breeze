#
# Copyright (C) 2023-2026 The Android Open Source Project
#
# SPDX-License-Identifier: Apache-2.0
#

# Configure core_64_bit.mk
$(call inherit-product, $(SRC_TARGET_DIR)/product/core_64_bit.mk)

# Configure full_base_telephony.mk
$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base_telephony.mk)

# Minimal / Core GApps profile (keeps full Infinity-X ROM features, strips extra Pixel GApps)
INFINITY_MINIMAL_GAPPS := true

# Inherit Infinity-X breeze configuration
$(call inherit-product, device/xiaomi/breeze/infinityx.mk)

PRODUCT_NAME := infinity_breeze_mini
PRODUCT_DEVICE := breeze
PRODUCT_BRAND := Redmi
PRODUCT_MODEL := 2406ERN9CI
PRODUCT_MANUFACTURER := Xiaomi
