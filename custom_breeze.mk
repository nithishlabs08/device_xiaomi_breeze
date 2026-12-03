#
# Copyright (C) 2023-2026 The Android Open Source Project
#
# SPDX-License-Identifier: Apache-2.0
#

# Configure core_64_bit.mk
$(call inherit-product, $(SRC_TARGET_DIR)/product/core_64_bit.mk)

# Configure full_base_telephony.mk
$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base_telephony.mk)

# Inherit Shinkai when Shinkai sources are present, otherwise PixelOS
ifneq ($(wildcard packages/apps/ShinkaiWalls)$(wildcard vendor/lineage/config/common.mk),)
$(call inherit-product, device/xiaomi/breeze/shinkai.mk)
else
$(call inherit-product, device/xiaomi/breeze/pixelos.mk)
endif

PRODUCT_NAME := custom_breeze
PRODUCT_DEVICE := breeze
PRODUCT_BRAND := Redmi
PRODUCT_MODEL := 2406ERN9CI
PRODUCT_MANUFACTURER := Xiaomi
