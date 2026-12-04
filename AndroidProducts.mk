#
# Copyright (C) 2023 The Android Open Source Project
#
# SPDX-License-Identifier: Apache-2.0
#

PRODUCT_MAKEFILES := \
    $(LOCAL_DIR)/custom_breeze.mk \
    $(LOCAL_DIR)/halcyon_breeze.mk \
    $(LOCAL_DIR)/infinity_breeze.mk \
    $(LOCAL_DIR)/lineage_breeze.mk

COMMON_LUNCH_CHOICES := \
    custom_breeze-user \
    custom_breeze-userdebug \
    halcyon_breeze-user \
    halcyon_breeze-userdebug \
    infinity_breeze-user \
    infinity_breeze-userdebug \
    lineage_breeze-user \
    lineage_breeze-userdebug
