# Breeze (`lineage-24.0-6.6`) Fixes & References

This document records the fixes applied across `device_xiaomi_breeze`, `android_kernel_xiaomi_sm4450-devicetrees`, and `android_kernel_xiaomi_sm4450-modules`, along with external references where code or configs were ported.

---

## 1. `nithishlabs08/device_xiaomi_breeze` (`lineage-24.0-6.6`)

### Kernel Modules Load Lists (`configs/modules/`, `BoardConfig.mk`)
- Imported `modules.load`, `modules.load.vendorboot`, `modules.load.recovery`, and `modules.load.system_dlkm` into `configs/modules/` and updated `BoardConfig.mk` to read from `$(DEVICE_PATH)/configs/modules/`.
- Removed `ptp_kvm.ko` from `modules.load.system_dlkm` (blocklisted by `modules.systemdlkm_blocklist.msm.parrot`).
- **Reference**: [`nithishlabs08/android_device_xiaomi_sm4450-common`](https://github.com/nithishlabs08/android_device_xiaomi_sm4450-common) (`lineage-24.0`, `configs/modules/`).

### Dynamic Fingerprint & Device Detection (`init/libinit_breeze.cpp`, `init/Android.bp`, `BoardConfig.mk`)
- Added `libinit_breeze` (`vendor_init`) wired via `$(call soong_config_set,libinit,vendor_init_lib,//device/xiaomi/breeze:libinit_breeze)`.
- Detects `ro.boot.product.hardware.sku` at boot to set `ro.product.*`, `ro.build.fingerprint`, `ro.build.description`, `bluetooth.device.default_name`, and `vendor.usb.product_string` for:
  - `breeze_in_pa`: Redmi 13 5G (`2406ERN9CI`, `breeze_in`)
  - `breeze_p_in_pa`: POCO M6 Plus 5G (`24066PC95I`, `breeze_p_in`)

### Virtual Proximity Sensor (`init/etc/init.target.rc`, `sepolicy/vendor/genfs_contexts`, `sepolicy/vendor/hal_sensors.te`)
- Added post-module-load `chown system system` and `chmod 0664` on `/sys/class/touch/touch_dev/palm_sensor`, `/proc/touchscreen/proximity_switch`, and `/proc/touchscreen/store_data_proximity` under `on property:vendor.all.modules.ready=1` and `on property:sys.boot_completed=1` (prevents race with async `vendor.modprobe` loading `fts_8725.ko` / `nvt_36672c_n19.ko`).
- Labeled `/proc/touchscreen` as `proc_proximity_ts` in `genfs_contexts` and granted `hal_sensors_default` `r_dir_perms` on `proc_proximity_ts` and `vendor_sysfs_palm`.

### IR Blaster Permissions (`init/etc/ueventd.qcom.rc`, `init/etc/init.target.rc`)
- Added `/dev/lirc* 0660 system system` in `ueventd.qcom.rc` and `chown`/`chmod 0660 /dev/lirc0` in `init.target.rc` for the 6.6 OSS `drivers/media/rc/ir-spi.c` driver (`CONFIG_IR_SPI=m`).

### Brightness & Lux Curve (`overlay/FrameworkResOverlayBreeze/res/values/config.xml`)
- Ported `config_screenBrightnessSettingMinimumFloat` (`0.001709819` = `2.0 nits`), `config_screenBrightnessSettingMaximumFloat` (`1.0`), `config_screenBrightnessSettingDefaultFloat` (`0.074743524`), `config_screenBrightnessDimFloat` (`0.001709819`), and `config_brightness_ramp_rate_{fast,slow}` (`2466`, `1973`).
- Added a `breeze`-calibrated `config_autoBrightnessLevels` / `config_autoBrightnessLcdBacklightValues` curve (`0..4000+` lux, tuned for `~75 lux` bright indoor readings on `breeze`).
- **Reference**: [`flame4blame/android_device_xiaomi_breeze`](https://github.com/flame4blame/android_device_xiaomi_breeze) (`lineage-24.0`, `overlay/FrameworkResBreeze/res/values/config.xml`).

---

## 2. `nithishlabs08/android_kernel_xiaomi_sm4450-devicetrees` (`lineage-24.0`)

### `n19` Panel Backlight DTSI (`qcom/display/display/dsi_panel_n19_*.dtsi`)
- Removed `qcom,mdss-dsi-bl-inverted-dbv;` and set `qcom,mdss-dsi-bl-min-level = <0x04>;` and `qcom,mdss-dsi-bl-max-level = <2047>;` across all five `n19` panel DTSI files (fixes `256`/`512`/`1024` DBV wrap-to-zero drops).
- **Reference**: [`Niyush-04/device_xiaomi_breeze-kernel`](https://github.com/Niyush-04/device_xiaomi_breeze-kernel) (`lineage-23.2`, `dtbs/dtbo.img`) and `flame4blame` 12-bit DBV mode.

### Continuous Splash (`qcom/display/display/ravelin-sde-display-breeze-common.dtsi`)
- Removed `/delete-node/ &splash_memory;` and duplicate `breeze_splash_memory` so `splash_memory` (`cont_splash_region`) from `ravelin-sde-display.dtsi` is active.

---

## 3. `nithishlabs08/android_kernel_xiaomi_sm4450-modules` (`lineage-24.0`)

### 12-bit DBV Backlight Packing (`qcom/opensource/display-drivers/msm/dsi/dsi_panel.c`)
- Added 12-bit DBV packing in `dsi_panel_update_backlight()` when `bl_inverted_dbv` is false:
  `param1 = DBV[11:4]`, `param2 = DBV[3:0]`.
- **Reference**: [`flame4blame/android_kernel_xiaomi_sm4450-modules`](https://github.com/flame4blame/android_kernel_xiaomi_sm4450-modules) (`lineage-23.2-6.6`, `dsi_panel.c`).
