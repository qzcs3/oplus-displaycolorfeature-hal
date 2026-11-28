# OplusDisplayColorFeature

A C++ implementation of the OPlus `vendor.oplus.hardware.displaycolorfeature` AIDL HAL (V1, `IDisplayColorFeature/default`).

## What it does

`OplusDisplayColorFeature` implements `vendor.oplus.hardware.displaycolorfeature.IDisplayColorFeature` to handle display color tuning, night/eye-comfort color temperature transforms via SurfaceFlinger color matrix transactions, and display sharpness controls.

## Layout

```
aidl/vendor/oplus/hardware/displaycolorfeature/   AIDL interface and enum definitions
src/                                              service implementation and entry point
etc/init/                                         init rc file
etc/vintf/manifest/                               VINTF HAL manifest fragment
platform_abi/                                     platform libc++ ABI override header
scripts_include/                                  platform binder/log helper headers
build.sh                                          AIDL codegen, cross-compile, and link script
```

## Requirements

- Android NDK (r27c or compatible) with `aarch64-linux-android34-clang++`
- AOSP `aidl` compiler
- Platform binder NDK headers (`PLATFORM_INC`)
- Platform libraries (`libbinder_ndk.so`, `libc++.so`, `vendor.oplus.hardware.displaycolorfeature-V1-ndk.so`) via `ROM_TREE` / `V64`

## Prebuilt

[Get Prebuilt](https://github.com/Xia-s-Projekt/oplus-displaycolorfeature-hal/releases/latest) — AArch64 ODM archive containing the service under `odm/bin/hw/`, its init rc under `odm/etc/init/`, and the VINTF manifest under `odm/etc/vintf/manifest/`.

## Build

```sh
NDK=/path/to/android-ndk ROM_TREE=/path/to/rom PLATFORM_INC=/path/to/include_platform bash build.sh
```

Output is written to `build/vendor.oplus.hardware.displaycolorfeature-service`.

## Debug logging

Verbose logging is off by default. All DEBUG/INFO/VERBOSE log output is gated
by `persist.sys.rianixia.debug`; the vendor alias
`persist.vendor.rianixia.debug` takes precedence when set. `1` or `true`
enables it, unset/`0`/`false` keeps logcat quiet:

    adb shell setprop persist.sys.rianixia.debug 1

Restart the service after changing the property. ERROR/WARN logs for genuine
failures remain unconditional.
