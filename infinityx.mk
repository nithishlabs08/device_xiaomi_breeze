#
# Copyright (C) 2023-2026 The Android Open Source Project
#
# SPDX-License-Identifier: Apache-2.0
#

# Builder / Maintainer
INFINITY_MAINTAINER := Wanderer
BUILD_USERNAME := Wanderer

# Build type: RELEASE (no official or unofficial)
INFINITY_BUILD_TYPE := RELEASE
LINEAGE_BUILDTYPE := RELEASE

# Screen resolution & fingerprint type
TARGET_SCREEN_WIDTH := 1080
TARGET_SCREEN_HEIGHT := 2460
TARGET_BOOT_ANIMATION_RES := 1080
TARGET_HAS_UDFPS := false

# GApps variant flags:
#   1. Full GApps (default):  WITH_GAPPS=true
#   2. Vanilla (no GApps):    WITH_GAPPS=false
WITH_GAPPS ?= true

# Include AOSP/Lineage replacements on Vanilla builds
ifneq ($(WITH_GAPPS),true)
PRODUCT_PACKAGES += \
    DeskClock \
    ExactCalculator \
    LatinIME \
    libjni_latinimegoogle \
    Canvas \
    ThemePicker \
    WallpaperPicker2 \
    Jelly \
    Gallery2
endif

PRODUCT_PACKAGES += \
    AppLocker

# Inherit common Infinity-X configurations
$(call inherit-product, vendor/infinity/config/common_full_phone.mk)
$(call inherit-product, vendor/infinity/config/BoardConfigReservedSize.mk)

# Inherit device configurations
$(call inherit-product, device/xiaomi/breeze/device.mk)

# Inherit from the proprietary version
$(call inherit-product, vendor/xiaomi/breeze/breeze-vendor.mk)

## Device identifier (fallback defaults; overridden dynamically by libinit_breeze)
PRODUCT_DEVICE := breeze
PRODUCT_BRAND := Redmi
PRODUCT_MODEL := 2406ERN9CI
PRODUCT_MANUFACTURER := Xiaomi

PRODUCT_BUILD_PROP_OVERRIDES += \
    BuildDesc="breeze_in-user 16 BP2A.250605.031.A3 OS3.0.303.0.WNUINXM release-keys" \
    BuildFingerprint=Redmi/breeze_in/breeze:16/BP2A.250605.031.A3/OS3.0.303.0.WNUINXM:user/release-keys \
    DeviceName=breeze \
    DeviceProduct=breeze_in

# GMS
PRODUCT_GMS_CLIENTID_BASE := android-xiaomi

# Quick Settings (LineageOS QS Defaults; ro.infinity.* set by vendor/infinity/config/version.mk)
PRODUCT_PRODUCT_PROPERTIES += \
    persist.sys.infinity_revamped_qs=0 \
    persist.sys.qs_bt_show_dialog=0 \
    persist.sys.qs_data_show_dialog=0
