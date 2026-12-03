/*
 * Copyright (C) 2026 The LineageOS Project
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <cstring>
#include <string>

#include <android-base/properties.h>

#define _REALLY_INCLUDE_SYS__SYSTEM_PROPERTIES_H_
#include <sys/_system_properties.h>

using android::base::GetProperty;

namespace {

struct BreezeVariant {
    const char* brand;
    const char* device;
    const char* manufacturer;
    const char* model;
    const char* name;
    const char* marketname;
    const char* cert;
    const char* build_desc;
    const char* build_fingerprint;
};

constexpr BreezeVariant kRedmi13Variant = {
    .brand = "Redmi",
    .device = "breeze",
    .manufacturer = "Xiaomi",
    .model = "2406ERN9CI",
    .name = "breeze_in",
    .marketname = "Redmi 13 5G",
    .cert = "2406ERN9CI",
    .build_desc = "breeze_in-user 16 BP2A.250605.031.A3 OS3.0.303.0.WNUINXM release-keys",
    .build_fingerprint =
        "Redmi/breeze_in/breeze:16/BP2A.250605.031.A3/OS3.0.303.0.WNUINXM:user/release-keys",
};

constexpr BreezeVariant kPocoM6PlusVariant = {
    .brand = "POCO",
    .device = "breeze",
    .manufacturer = "Xiaomi",
    .model = "24066PC95I",
    .name = "breeze_p_in",
    .marketname = "POCO M6 Plus 5G",
    .cert = "24066PC95I",
    .build_desc = "breeze_p_in-user 16 BP2A.250605.031.A3 OS3.0.303.0.WNUINXM release-keys",
    .build_fingerprint =
        "POCO/breeze_p_in/breeze:16/BP2A.250605.031.A3/OS3.0.303.0.WNUINXM:user/release-keys",
};

constexpr const char* kPropSources[] = {
    "",
    "bootimage.",
    "odm.",
    "product.",
    "system.",
    "system_ext.",
    "vendor.",
    "vendor_dlkm.",
};

void property_override(const char* prop, const char* value, bool add = true) {
    auto* pi = const_cast<prop_info*>(__system_property_find(prop));
    if (pi != nullptr) {
        __system_property_update(pi, value, std::strlen(value));
    } else if (add) {
        __system_property_add(prop, std::strlen(prop), value, std::strlen(value));
    }
}

void set_ro_build_prop(const char* prop, const char* value, bool product_prop = false) {
    const std::string key = product_prop
                                ? (std::string("ro.product.") + "%s" + prop)
                                : (std::string("ro.") + "%s" + "build." + prop);
    for (const char* source : kPropSources) {
        std::string resolved = key;
        const size_t pos = resolved.find("%s");
        resolved.replace(pos, 2, source);
        property_override(resolved.c_str(), value);
    }
}

const BreezeVariant& detect_variant() {
    std::string sku = GetProperty("ro.boot.product.hardware.sku", "");
    if (sku.empty()) {
        sku = GetProperty("ro.boot.product.vendor.sku", "");
    }
    if (sku == "breeze_p_in_pa" || sku == "breeze_p_in" || sku.rfind("breeze_p_", 0) == 0) {
        return kPocoM6PlusVariant;
    }
    return kRedmi13Variant;
}

}  // namespace

void vendor_load_properties() {
    const BreezeVariant& variant = detect_variant();

    set_ro_build_prop("brand", variant.brand, /*product_prop=*/true);
    set_ro_build_prop("device", variant.device, /*product_prop=*/true);
    set_ro_build_prop("manufacturer", variant.manufacturer, /*product_prop=*/true);
    set_ro_build_prop("model", variant.model, /*product_prop=*/true);
    set_ro_build_prop("name", variant.name, /*product_prop=*/true);

    property_override("ro.product.marketname", variant.marketname);
    property_override("ro.product.odm.marketname", variant.marketname);
    property_override("ro.product.cert", variant.cert);
    property_override("ro.product.odm.cert", variant.cert);

    property_override("ro.build.product", variant.name);
    property_override("ro.build.description", variant.build_desc);
    set_ro_build_prop("fingerprint", variant.build_fingerprint, /*product_prop=*/false);

    property_override("bluetooth.device.default_name", variant.marketname);
    property_override("vendor.usb.product_string", variant.marketname);
}
