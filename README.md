# oplus-displaycolorfeature-hal

Native C++20 LL-NDK implementation of ColorOS 17 `vendor.oplus.hardware.displaycolorfeature.IDisplayColorFeature/default` (V1, hash `d6787dd098a56609b744bb3fa3a0fdc00f9f2513`) adapted for **Samsung Galaxy A52s 5G (`a52sxq`, `SM7325`, Samsung mDNIe)**.

## Changes vs Upstream OOS15 Transsion/MTK Repo
- **Full ColorOS 17 `DisplayColorFeatureType` Enum:** Covers all donor Ace 6 `libclstc_color_feature.so` & `displaycolorfeature_test` types (`0..8`, `19..24`, `30`) plus SurfaceFlinger `0x1000` (`SF_SHARPNESS`).
- **Treble & SELinux Hardening:** Removed illegal `system("/system/bin/service call SurfaceFlinger 1015 ...")`, removed MediaTek `persist.vendor.sys.pq.*` writes, removed illegal vendor `persist.sys.rianixia.debug` reads, replaced `AIBinder_forceDowngradeToSystemStability` with `@VintfStability` (`AIBinder_markVintfStability`), and removed detached fire-and-forget threads.
- **A52s Samsung mDNIe Backend:** Maps `POST_BLEND_PCC (1)`, `POST_BLEND_PA (2)` (including 7-int Game Color Space payloads → mDNIe `scenario=11` + `whiteRGB`), `POST_BLEND_GC (6)`, and `POST_BLEND_GAMUT (7)` (including 4-int `LocalEyecare` `[enable, r*1000, g*1000, b*1000]` → mDNIe `whiteRGB` / `mode`) strictly to verified `/sys/class/mdnie/mdnie/*` nodes (`sysfs_app_writable`).
- **Strict LL-NDK Linking:** Links only against `libbinder_ndk.so`, `liblog.so`, `libdl.so`, `libc.so` + static `libc++_static.a`.

## Build & Verify
```bash
chmod +x standalone/build.sh standalone/verify.sh
./standalone/build.sh
```
