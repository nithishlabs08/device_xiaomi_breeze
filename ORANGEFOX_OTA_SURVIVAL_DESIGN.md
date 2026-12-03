# OrangeFox A/B OTA Survival — Design & Implementation Specification (`xiaomi/breeze`)

> **Status:** Design specification only (not implemented in tree yet).  
> **Goal:** Keep **AOSP recovery** inside `AB_OTA_PARTITIONS` and OTA `payload.bin` for standard users, while automatically preserving **OrangeFox** across in-OS (`Updater` / `update_engine`) A/B OTAs for users who flashed OrangeFox — **without root**.

---

## 1. Background & Constraints

### Why standard `/system/addon.d` cannot work
* In `device/xiaomi/breeze/device.mk`, `AB_OTA_POSTINSTALL_CONFIG` runs `system/bin/backuptool_postinstall.sh` → `vendor/lineage/prebuilt/common/bin/backuptool_ab.sh`.
* `update_engine` runs `postinstall` scripts inside the `u:r:postinstall:s0` (`coredomain`) SELinux domain (`system/sepolicy/private/postinstall.te`).
* AOSP policy enforces `neverallow { domain -kernel -init -recovery } block_device:blk_file { open read write };` (`system/sepolicy/private/domain.te`), and `postinstall` has no `recovery_block_device` permissions. Any `/system/addon.d/*.sh` script attempting `dd` to `recovery_a`/`recovery_b` fails with SELinux denial.

### Why a boot-time `vendor_install_recovery` service *does* work
* `breeze` is Virtual A/B with dedicated `recovery_a` and `recovery_b` partitions (`device/xiaomi/breeze/BoardConfig.mk`).
* During an A/B OTA (e.g. Slot `_a` → Slot `_b`), `update_engine` only flashes AOSP `recovery.img` to `recovery_b`. **`recovery_a` remains untouched** until the next OTA.
* AOSP vendor SELinux policy already defines the **`vendor_install_recovery`** domain in `system/sepolicy/vendor/vendor_install_recovery.te` with:
  * `init_daemon_domain(vendor_install_recovery)`
  * `allow vendor_install_recovery vendor_shell_exec:file rx_file_perms;`
  * `allow vendor_install_recovery vendor_toolbox_exec:file rx_file_perms;` (`toybox_vendor` provides `dd`, `grep`, `sync`)
  * `allow vendor_install_recovery block_device:dir search;`
  * `allow vendor_install_recovery recovery_block_device:blk_file rw_file_perms;`
* On `breeze` (`TARGET_BOARD_PLATFORM := parrot`), Qualcomm's SELinux `file_contexts` (`device/qcom/sepolicy_vndr/*/generic/vendor/parrot/file_contexts`) already labels both `/dev/block/platform/soc/1d84000.ufshc/by-name/recovery_[ab]` nodes as `u:object_r:recovery_block_device:s0`.

---

## 2. Recovery Identification

Measured on `breeze` recovery images:

| Image | Header & Ramdisk Format | Uncompressed `"OrangeFox"` Matches |
| :--- | :--- | :--- |
| `OrangeFox-breeze-fox16.img` (`fox_16.0` R12.0) | `ANDROID!` (`hv: 0`, `rsize: 81312754`), LZ4 frame (`\x02!L\x18`) at byte `4096` | Multiple matches (first at byte `4352`) |
| AOSP / Lineage `recovery.img` | `ANDROID!` AOSP/Lineage recovery | `0` matches |

### Detection Rule
* Check raw partition bytes with `toybox` `grep -qa "OrangeFox" <block_dev>`:
  * Exit `0` → OrangeFox installed on that slot.
  * Non-zero → Stock / AOSP recovery (not OrangeFox).
* **Note:** Works directly for LZ4-ramdisk OrangeFox builds (`fox_16.0` on `breeze`). If a gzip-compressed custom recovery were ever flashed instead, `grep -qa` on raw compressed bytes would not see inside gzip unless explicitly decompressed (`bootimg` parsing / `gzip -dc`).

---

## 3. Slot-Switch State Machine

The service tracks the last booted slot in a persistent vendor property: **`persist.vendor.recovery.last_slot`**.

### Why `persist.vendor.recovery.last_slot` is required
Without slot-change tracking, if an OrangeFox user intentionally switches *back* to AOSP recovery via `fastboot flash recovery aosp_recovery.img` (which only overwrites the active slot, leaving OrangeFox on the inactive slot), a naive script would overwrite their new AOSP recovery on the next normal reboot.

Gating recovery cloning on `CUR != LAST` guarantees the script **only acts once immediately after an A/B slot switch (OTA)**.

### Execution Flow (`on property:sys.boot_completed=1`)

```text
Start on booted slot CUR=$(getprop ro.boot.slot_suffix)   # "_a" or "_b"
LAST=$(getprop persist.vendor.recovery.last_slot)

1. Validate CUR is "_a" or "_b" and both recovery_{a,b} block nodes exist.
   └─ Otherwise exit 0.

2. If LAST is empty (clean flash / wiped /data / first boot with feature):
   ├─ Set persist.vendor.recovery.last_slot = CUR
   └─ Exit 0  (do NOT touch either recovery slot)

3. If CUR == LAST (normal reboot, no OTA slot change):
   └─ Exit 0  (do NOT touch either recovery slot)

4. CUR != LAST (boot slot just switched -> A/B OTA completed):
   ├─ Determine OTHER: if CUR == "_a" then "_b" else "_a"
   ├─ If recovery$CUR already contains "OrangeFox":
   │     ├─ Set persist.vendor.recovery.last_slot = CUR
   │     └─ Exit 0
   └─ Else (OTA wrote AOSP recovery to recovery$CUR):
         ├─ If recovery$OTHER contains "OrangeFox":
         │     ├─ Copy: dd if=recovery$OTHER of=recovery$CUR bs=1048576 && sync
         │     └─ Only if dd + sync succeeded:
         │           setprop persist.vendor.recovery.last_slot CUR
         └─ Else (previous slot was AOSP recovery):
               └─ Set persist.vendor.recovery.last_slot = CUR  (keep updated AOSP recovery)
```

> **Power-loss / failure safety:** `persist.vendor.recovery.last_slot` is only updated **after** `dd` and `sync` exit `0`. If cloning fails or power is interrupted mid-copy, the next boot sees `CUR != LAST` again and retries.

---

## 4. Scenario Matrix

| Scenario | Slot Before OTA | Slot After OTA | Script Action on Boot | Outcome |
| :--- | :--- | :--- | :--- | :--- |
| **Standard AOSP user** | `_a`: AOSP, `LAST=_a` | OTA flashes AOSP to `_b`, boots `_b` | `CUR=_b != _a`, `recovery_a` has no `OrangeFox` | Keeps updated **AOSP recovery** (`LAST=_b`) |
| **OFox user (flashed zip → both slots)** | `_a`: OFox, `_b`: OFox, `LAST=_a` | OTA flashes AOSP to `_b`, `_a` stays OFox | `CUR=_b != _a`, `recovery_a` has `OrangeFox` → `dd _a → _b` | **OrangeFox** restored on `_b` (`LAST=_b`) |
| **OFox user (single-slot fastboot flash `_a` only)** | `_a`: OFox, `_b`: old AOSP, `LAST=_a` | OTA flashes AOSP to `_b`, `_a` stays OFox | `CUR=_b != _a`, `recovery_a` has `OrangeFox` → `dd _a → _b` | **OrangeFox** cloned to `_b` (`LAST=_b`) |
| **Next OTA (`_b → _a`)** | `_b`: OFox, `_a`: OFox, `LAST=_b` | OTA flashes AOSP to `_a`, `_b` stays OFox | `CUR=_a != _b`, `recovery_b` has `OrangeFox` → `dd _b → _a` | **OrangeFox** persists across unlimited OTAs |
| **OFox user switching back to AOSP** | Flashes AOSP to active slot `_b` (`LAST=_b`) | Normal reboots: `CUR == LAST` (ignored). Next OTA `_b → _a`: `_b` is AOSP | `CUR=_a != _b`, `recovery_b` has no `OrangeFox` | Cleanly stays on **AOSP recovery** |

---

## 5. Exact Files to Add / Modify (Specification)

> **Naming note:** Do **not** name the script `/vendor/bin/install-recovery.sh` unless you intentionally want Lineage/DerpFest `Updater` (`PreferencesScreen.kt`) to expose the `"Update recovery"` toggle (`installRecoveryScriptExists()` checks `File("/vendor/bin/install-recovery.sh").exists()`). Using a dedicated name such as `/vendor/bin/init.breeze.recovery.sh` avoids side-effects on `Updater` UI across ROMs.

### 5.1 Script — `device/xiaomi/breeze/init/bin/init.breeze.recovery.sh`
* Runs under `#!/vendor/bin/sh` with `toybox_vendor` applets only (`getprop`, `setprop`, `grep`, `dd`, `sync`).
* Uses direct UFS path `/dev/block/platform/soc/1d84000.ufshc/by-name/recovery${SLOT}` (avoiding unnecessary traversal of `/dev/block/by-name`).
* Proposed implementation:
  ```sh
  #!/vendor/bin/sh
  #
  # Preserve OrangeFox across A/B OTAs without dropping AOSP recovery for non-OFox users.
  #

  REC_DIR="/dev/block/platform/soc/1d84000.ufshc/by-name"
  PROP_LAST="persist.vendor.recovery.last_slot"

  CUR="$(getprop ro.boot.slot_suffix)"
  case "$CUR" in
      _a) OTHER="_b" ;;
      _b) OTHER="_a" ;;
      *) exit 0 ;;
  esac

  CUR_DEV="${REC_DIR}/recovery${CUR}"
  OTHER_DEV="${REC_DIR}/recovery${OTHER}"
  [ -e "$CUR_DEV" ] && [ -e "$OTHER_DEV" ] || exit 0

  LAST="$(getprop "$PROP_LAST")"
  if [ -z "$LAST" ] || [ "$CUR" = "$LAST" ]; then
      [ -z "$LAST" ] && setprop "$PROP_LAST" "$CUR"
      exit 0
  fi

  # Slot switched since last boot (A/B OTA): restore OrangeFox only if previous slot had it.
  if ! grep -qa "OrangeFox" "$CUR_DEV"; then
      if grep -qa "OrangeFox" "$OTHER_DEV"; then
          dd if="$OTHER_DEV" of="$CUR_DEV" bs=1048576 || exit 1
          sync
      fi
  fi

  setprop "$PROP_LAST" "$CUR"
  exit 0
  ```

### 5.2 Build Registration — `device/xiaomi/breeze/init/Android.bp` & `device.mk`
* In `init/Android.bp`, add:
  ```bp
  sh_binary {
      name: "init.breeze.recovery.sh",
      src: "bin/init.breeze.recovery.sh",
      vendor: true,
  }
  ```
* In `device.mk`, add `init.breeze.recovery.sh` to `PRODUCT_PACKAGES`.

### 5.3 Init Service — `device/xiaomi/breeze/init/etc/init.breeze.rc`
* Append to `init/etc/init.breeze.rc`:
  ```rc
  service vendor.breeze_recovery_survival /vendor/bin/init.breeze.recovery.sh
      class main
      user root
      group root
      oneshot
      disabled

  on property:sys.boot_completed=1
      start vendor.breeze_recovery_survival
  ```
* Because `file_contexts` labels `/vendor/bin/init.breeze.recovery.sh` as `vendor_install_recovery_exec` and `vendor_install_recovery.te` invokes `init_daemon_domain(vendor_install_recovery)`, `init` automatically transitions the service into `u:r:vendor_install_recovery:s0`.

### 5.4 SELinux Policy — `device/xiaomi/breeze/sepolicy/vendor/`
1. **`sepolicy/vendor/file_contexts`** — label the script executable:
   ```text
   /(vendor|system/vendor)/bin/init\.breeze\.recovery\.sh    u:object_r:vendor_install_recovery_exec:s0
   ```
2. **`sepolicy/vendor/property.te`** — define internal vendor property type:
   ```te
   vendor_internal_prop(vendor_recovery_survival_prop)
   ```
3. **`sepolicy/vendor/property_contexts`** — bind `persist.vendor.recovery.last_slot`:
   ```text
   persist.vendor.recovery.last_slot    u:object_r:vendor_recovery_survival_prop:s0 exact string
   ```
4. **`sepolicy/vendor/vendor_install_recovery.te`** — allow reading `ro.boot.slot_suffix` and writing `persist.vendor.recovery.last_slot`:
   ```te
   get_prop(vendor_install_recovery, exported_default_prop)
   set_prop(vendor_install_recovery, vendor_recovery_survival_prop)
   ```
   *(Verify at build time with `m selinux_policy` whether any additional directory search rule on `sysfs`/`block_device` or `init` rule is required on the target Android 16/17 tree.)*

---

## 6. Known Limitations & Edge Cases

1. **First-reboot timing gap:** Restoration runs on `sys.boot_completed=1` inside Android, **not** during `update_engine` `postinstall`.
   * Normal OTA flow (`Updater` → Reboot → Android boots once) restores OrangeFox automatically ~1s after boot completion.
   * Holding **Volume Up** during that single OTA reboot before Android finishes booting once will enter AOSP recovery once; booting Android once afterward restores OrangeFox.
2. **Pre-existing dirty `/data` switch-back edge case:** If a user previously had OrangeFox on *both* `_a` and `_b`, then flashed AOSP recovery *only* to `_a` while booted on `_a`, then took an OTA only after manually switching slots via `fastboot set_active b`, `_b` would still have OrangeFox and clone back. Standard fastboot/recovery switching (flashing AOSP onto the active slot before a normal OTA, or flashing both slots) is unaffected.
3. **Optional opt-out property:** Pairing with `persist.vendor.recovery.preserve_ofox=false` in the future allows runtime opt-out if desired.

---

## 7. Verification Plan (When Implemented)

1. **Build-time SELinux check (`neverallow` & `file_contexts`):**
   ```bash
   source build/envsetup.sh
   lunch <target>-userdebug   # or user
   m selinux_policy init.breeze.recovery.sh init.breeze.rc
   ```
2. **Runtime AVC & property check on device:**
   * `adb shell ls -Z /vendor/bin/init.breeze.recovery.sh` → `u:object_r:vendor_install_recovery_exec:s0`
   * `adb shell getprop persist.vendor.recovery.last_slot` → matches `getprop ro.boot.slot_suffix`
   * `adb logcat -b all | grep -E 'avc:.*vendor_install_recovery|init\.breeze\.recovery'` → zero denials.
3. **End-to-end OTA test cases:**
   * Clean flash AOSP recovery → OTA (`_a` → `_b`) → reboot to recovery → confirm AOSP recovery remains.
   * Flash OrangeFox to `_a` only → OTA (`_a` → `_b`) → boot Android → reboot to recovery → confirm OrangeFox boots from `_b`.
   * Second OTA (`_b` → `_a`) → boot Android → reboot to recovery → confirm OrangeFox boots from `_a`.
   * Reflash AOSP recovery onto active slot → reboot Android twice → confirm AOSP recovery is **not** overwritten; take OTA → confirm AOSP recovery persists.
