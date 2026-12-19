/*
 * Copyright (C) 2026 The LineageOS Project
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <android-base/properties.h>
#define _REALLY_INCLUDE_SYS__SYSTEM_PROPERTIES_H_
#include <sys/_system_properties.h>

#include <string>
#include <vector>

#include "vendor_init.h"

using android::base::GetProperty;

namespace {

struct VariantInfo {
    std::string sku;
    std::string brand;
    std::string device;
    std::string marketname;
    std::string model;
    std::string name;
    std::string build_fingerprint;
    std::string build_description;
};

const VariantInfo kRedmiBreeze = {
    .sku = "breeze_in_pa",
    .brand = "Redmi",
    .device = "breeze",
    .marketname = "Redmi 13 5G",
    .model = "2406ERN9CI",
    .name = "breeze_in",
    .build_fingerprint =
        "Redmi/breeze_in/breeze:16/BP2A.250605.031.A3/OS3.0.304.0.WNUINXM:user/release-keys",
    .build_description =
        "breeze_in-user 16 BP2A.250605.031.A3 OS3.0.304.0.WNUINXM release-keys",
};

const VariantInfo kPocoBreeze = {
    .sku = "breeze_p_in_pa",
    .brand = "POCO",
    .device = "breeze",
    .marketname = "POCO M6 Plus 5G",
    .model = "24066PC95I",
    .name = "breeze_p_in",
    .build_fingerprint =
        "POCO/breeze_p_in/breeze:16/BP2A.250605.031.A3/OS3.0.304.0.WNUINXM:user/release-keys",
    .build_description =
        "breeze_p_in-user 16 BP2A.250605.031.A3 OS3.0.304.0.WNUINXM release-keys",
};

void property_override(const std::string& prop, const std::string& value, bool add = true) {
    auto pi = const_cast<prop_info*>(__system_property_find(prop.c_str()));
    if (pi != nullptr) {
        __system_property_update(pi, value.c_str(), value.length());
    } else if (add) {
        __system_property_add(prop.c_str(), prop.length(), value.c_str(), value.length());
    }
}

void set_ro_build_prop(const std::string& prop, const std::string& value, bool product = false) {
    static const std::vector<std::string> kPropSources = {
        "",
        "bootimage.",
        "odm.",
        "odm_dlkm.",
        "product.",
        "system.",
        "system_dlkm.",
        "system_ext.",
        "vendor.",
        "vendor_dlkm.",
    };

    for (const auto& source : kPropSources) {
        const std::string full_prop =
            product ? ("ro.product." + source + prop) : ("ro." + source + "build." + prop);
        property_override(full_prop, value);
    }
}

void apply_variant(const VariantInfo& info) {
    set_ro_build_prop("brand", info.brand, true);
    set_ro_build_prop("device", info.device, true);
    set_ro_build_prop("manufacturer", "Xiaomi", true);
    set_ro_build_prop("marketname", info.marketname, true);
    set_ro_build_prop("model", info.model, true);
    set_ro_build_prop("name", info.name, true);

    set_ro_build_prop("fingerprint", info.build_fingerprint, false);
    property_override("ro.build.description", info.build_description);

    property_override("bluetooth.device.default_name", info.marketname);
    property_override("vendor.usb.product_string", info.marketname);
}

}  // namespace

void vendor_load_properties() {
    const std::string sku = GetProperty("ro.boot.product.hardware.sku", "");

    if (sku == kRedmiBreeze.sku) {
        apply_variant(kRedmiBreeze);
    } else {
        apply_variant(kPocoBreeze);
    }
}
