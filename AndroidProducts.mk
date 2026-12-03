#
# Copyright (C) 2023 The Android Open Source Project
#
# SPDX-License-Identifier: Apache-2.0
#

PRODUCT_MAKEFILES := \
    $(LOCAL_DIR)/infinity_breeze.mk \
    $(LOCAL_DIR)/infinity_breeze_mini.mk \
    $(LOCAL_DIR)/infinity_breeze_vanilla.mk \
    $(LOCAL_DIR)/lineage_breeze.mk

COMMON_LUNCH_CHOICES := \
    infinity_breeze-user \
    infinity_breeze-userdebug \
    infinity_breeze_mini-user \
    infinity_breeze_mini-userdebug \
    infinity_breeze_vanilla-user \
    infinity_breeze_vanilla-userdebug \
    lineage_breeze-user \
    lineage_breeze-userdebug
