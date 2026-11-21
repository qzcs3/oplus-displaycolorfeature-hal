// Forwarding header.
//
// The AIDL NDK backend in this tree emits its headers under
//   work/aidlgen/hdr/aidl/vendor/oplus/hardware/ormsHalService/
// but src/orms/OrmsHalService.cpp includes them the way AOSP's build does,
// as <binder/ndk/...>. These forwarders make both spellings resolve to the
// same generated header.
#pragma once
#include <aidl/vendor/oplus/hardware/ormsHalService/IOrmsAidlHalService.h>
