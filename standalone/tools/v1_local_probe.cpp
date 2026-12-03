// On-device ARM64 verification probe for IDisplayColorFeature V1.
#include <aidl/vendor/oplus/hardware/displaycolorfeature/IDisplayColorFeature.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "DisplayColorFeatureService.h"

using aidl::vendor::oplus::hardware::displaycolorfeature::DisplayColorFeatureService;
using aidl::vendor::oplus::hardware::displaycolorfeature::DisplayColorFeatureType;
using aidl::vendor::oplus::hardware::displaycolorfeature::IDisplayColorFeature;

static int gPass = 0;
static int gFail = 0;

static void check(bool ok, const char* name) {
    if (ok) {
        ++gPass;
        std::printf("PASS  %s\n", name);
    } else {
        ++gFail;
        std::printf("FAIL  %s\n", name);
    }
}

int main(int argc, char** argv) {
    bool live = (argc > 1 && std::strcmp(argv[1], "--live") == 0);

    std::shared_ptr<IDisplayColorFeature> svc;
    std::shared_ptr<DisplayColorFeatureService> localImpl;

    if (live) {
        static constexpr const char kInst[] =
            "vendor.oplus.hardware.displaycolorfeature.IDisplayColorFeature/default";
        ndk::SpAIBinder binder(AServiceManager_checkService(kInst));
        svc = IDisplayColorFeature::fromBinder(binder);
        check(svc != nullptr, "AServiceManager_checkService(IDisplayColorFeature/default)");
    } else {
        ABinderProcess_setThreadPoolMaxThreadCount(2);
        ABinderProcess_startThreadPool();
        // Use non-mutating scratch dir for local probe so live mDNIe is untouched.
        oplus_displaycolor::ColorSysfsPaths paths;
        paths.mdnieDir = "/nonexistent_dryrun";
        localImpl = ndk::SharedRefBase::make<DisplayColorFeatureService>(paths);
        ndk::SpAIBinder binder = localImpl->asBinder();
        svc = IDisplayColorFeature::fromBinder(binder);
        check(svc != nullptr, "local DisplayColorFeatureService binder creation");
    }

    if (!svc) {
        std::printf("SUMMARY: %d passed, %d failed\n", gPass, gFail);
        return 1;
    }

    int32_t ver = 0;
    auto st = svc->getInterfaceVersion(&ver);
    check(st.isOk() && ver == 1, "getInterfaceVersion == 1");

    std::string hash;
    st = svc->getInterfaceHash(&hash);
    check(st.isOk() && hash == "d6787dd098a56609b744bb3fa3a0fdc00f9f2513",
          "getInterfaceHash == d6787dd098a56609b744bb3fa3a0fdc00f9f2513");

    int32_t ret = -1;
    st = svc->setDisplayColorFeatureValue(DisplayColorFeatureType::CLSTC_DETAIL_ENHANCER, {1, 25}, &ret);
    check(st.isOk() && ret == 0, "setDisplayColorFeatureValue(CLSTC_DETAIL_ENHANCER) == 0");

    std::vector<int32_t> vals;
    st = svc->getDisplayColorFeatureValue(DisplayColorFeatureType::CLSTC_DETAIL_ENHANCER, &vals, &ret);
    check(st.isOk() && ret == 0 && vals.size() == 2 && vals[0] == 1 && vals[1] == 25,
          "getDisplayColorFeatureValue(CLSTC_DETAIL_ENHANCER) round-trip");

    st = svc->setDisplayColorFeatureValue(DisplayColorFeatureType::SF_SHARPNESS, {40}, &ret);
    check(st.isOk() && ret == 0, "setDisplayColorFeatureValue(SF_SHARPNESS=0x1000) == 0");

    vals.assign(1, 0);
    st = svc->getDisplayColorFeatureValue(DisplayColorFeatureType::SF_SHARPNESS, &vals, &ret);
    check(st.isOk() && ret == 0 && vals.size() == 1 && vals[0] == 40,
          "getDisplayColorFeatureValue(SF_SHARPNESS=0x1000) == 40");

    st = svc->setDisplayColorFeatureValue(static_cast<DisplayColorFeatureType>(999), {1}, &ret);
    check(st.isOk() && ret == -1, "unknown DisplayColorFeatureType(999) returns -1");

    std::printf("SUMMARY: %d passed, %d failed\n", gPass, gFail);
    return gFail == 0 ? 0 : 1;
}
