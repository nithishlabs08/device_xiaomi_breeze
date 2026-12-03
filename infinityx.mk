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
#   1. Full GApps (default):  WITH_GAPPS=true,  INFINITY_MINIMAL_GAPPS=false
#   2. Core/Minimal GApps:    WITH_GAPPS=true,  INFINITY_MINIMAL_GAPPS=true
#   3. Vanilla (no GApps):    WITH_GAPPS=false
WITH_GAPPS ?= true
INFINITY_MINIMAL_GAPPS ?= false

# Include AOSP/Lineage replacements on Vanilla and Minimal-GApps builds
ifneq ($(filter false,$(WITH_GAPPS))$(filter true,$(INFINITY_MINIMAL_GAPPS)),)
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
    UpdaterOverlayBreeze \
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

# Device Specs & Quick Settings (LineageOS QS Defaults)
PRODUCT_PRODUCT_PROPERTIES += \
    ro.infinity.maintainer=Wanderer \
    ro.infinity.device=breeze \
    persist.sys.infinity_revamped_qs=0 \
    persist.sys.qs_bt_show_dialog=0 \
    persist.sys.qs_data_show_dialog=0

ifeq ($(WITH_GAPPS)-$(INFINITY_MINIMAL_GAPPS),true-true)
# Keep Core GMS + Communication (Phone/Messages/Contacts) + Google Photos + Velvet + AOSP fallbacks
PRODUCT_PACKAGES += \
    GoogleDialer \
    com.google.android.dialer.support \
    PrebuiltBugle \
    Photos \
    webview

# Strip Gboard, Chrome/Trichrome/Google WebView, Google Calc/Clock/Calendar, Wellbeing, TTS, TalkBack, Switch Access, ASI, PCS, Android Auto & Pixel extras
PRODUCT_PACKAGES := $(filter-out \
    LatinIMEGooglePrebuilt \
    CalculatorGooglePrebuilt_85006267 \
    CalendarGooglePrebuilt \
    PrebuiltDeskClockGoogle_76042511 \
    Chrome \
    Chrome-Stub \
    TrichromeLibrary-Stub \
    WebViewGoogle-Stub \
    GoogleWebViewOverlay_GMS \
    WellbeingPrebuilt \
    GoogleTTS \
    talkback \
    SwitchAccessPrebuilt_1.17.0.877181440 \
    DeviceIntelligenceNetworkPrebuiltAstrea \
    DevicePersonalizationAiAiPrebuiltPixel2025 \
    AndroidAutoStubPrebuilt \
    DevicePolicyPrebuilt-v10572820 \
    GooglePrintRecommendationService \
    TagGoogle \
    MarkupGoogle_v2 \
    SoundPickerPrebuilt_33000242 \
    FrameworkPixelSounds \
    SettingsPixelSounds \
    WallpaperPickerGoogleRelease \
    PixelThemesStub2025 \
    WallpaperAIPrebuilt_10000372 \
    WallpaperEmojiPrebuilt-foldable-wallpaper \
    WallpaperEffect \
    MagicPortraitWallpapers \
    PixelWallpapers2025 \
    PixelLiveWallpaperPrebuilt-26000013 \
    FrameworkOverlayThemePicker \
    SettingsOverlayThemePicker \
    SystemUIOverlayThemePicker \
    PixelWallpaperOverlay \
    MagicPortraitSymLink \
    GoogleSettingsOverlay,$(PRODUCT_PACKAGES))

PRODUCT_COPY_FILES := $(filter-out \
    vendor/pixel/gms/common/proprietary/product/app/Chrome/Chrome.apk.gz:$(TARGET_COPY_OUT_PRODUCT)/app/Chrome/Chrome.apk.gz \
    vendor/pixel/gms/common/proprietary/product/app/TrichromeLibrary/TrichromeLibrary.apk.gz:$(TARGET_COPY_OUT_PRODUCT)/app/TrichromeLibrary/TrichromeLibrary.apk.gz \
    vendor/pixel/gms/common/proprietary/product/app/WebViewGoogle/WebViewGoogle.apk.gz:$(TARGET_COPY_OUT_PRODUCT)/app/WebViewGoogle/WebViewGoogle.apk.gz,$(PRODUCT_COPY_FILES))
endif
