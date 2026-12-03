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

# Screen resolution
TARGET_SCREEN_WIDTH := 1080
TARGET_SCREEN_HEIGHT := 2460
TARGET_BOOT_ANIMATION_RES := 1080

# GApps build flag (can be overridden by environment)
WITH_GAPPS ?= true
INFINITY_MINIMAL ?= false

ifeq ($(INFINITY_MINIMAL),true)
# Minimal / Core-GApps profile: bundle lightweight AOSP replacements
PRODUCT_PACKAGES += \
    Aperture \
    DeskClock \
    ExactCalculator \
    LatinIME \
    libjni_latinimegoogle \
    Canvas \
    ThemePicker \
    WallpaperPicker2 \
    Jelly \
    Gallery2 \
    UpdaterOverlayBreeze \
    AppLocker

$(call inherit-product, vendor/infinity/config/common_mini_phone.mk)
else
PRODUCT_PACKAGES += \
    UpdaterOverlayBreeze \
    AppLocker

$(call inherit-product, vendor/infinity/config/common_full_phone.mk)
endif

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

# Device Specs & Quick Settings (LineageOS QS Defaults)
PRODUCT_PRODUCT_PROPERTIES += \
    ro.infinity.maintainer=Wanderer \
    ro.infinity.device=breeze \
    persist.sys.infinity_revamped_qs=0 \
    persist.sys.qs_bt_show_dialog=0 \
    persist.sys.qs_data_show_dialog=0

ifeq ($(INFINITY_MINIMAL),true)
# Strip heavy GMS, accessibility, enterprise, auto, sounds, and duplicate apps
PRODUCT_PACKAGES := $(filter-out \
    Dialer \
    messaging \
    AndroidAutoStubPrebuilt \
    talkback \
    SwitchAccessPrebuilt_1.17.0.877181440 \
    DevicePolicyPrebuilt-v10572820 \
    GooglePrintRecommendationService \
    TagGoogle \
    SoundPickerPrebuilt_33000242 \
    FrameworkPixelSounds \
    SettingsPixelSounds \
    Chrome \
    Chrome-Stub \
    GoogleTTS \
    Photos \
    Velvet \
    WellbeingPrebuilt \
    DevicePersonalizationAiAiPrebuiltPixel2025 \
    DeviceIntelligenceNetworkPrebuiltAstrea \
    GoogleSettingsOverlay,$(PRODUCT_PACKAGES))

PRODUCT_COPY_FILES := $(filter-out \
    vendor/pixel/gms/common/proprietary/product/app/Chrome/Chrome.apk.gz:$(TARGET_COPY_OUT_PRODUCT)/app/Chrome/Chrome.apk.gz,$(PRODUCT_COPY_FILES))
endif
