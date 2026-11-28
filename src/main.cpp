#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <android/binder_stability.h>
#include <android/log.h>
#include "DisplayColorFeatureService.h"
#include "debug_log.h"

#define LOG_TAG "DisplayColorFeatureHal"
#define ALOGI(...) \
    do { if (rianixia_debug::debug_enabled()) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__); } while (0)
#define ALOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

using aidl::vendor::oplus::hardware::displaycolorfeature::DisplayColorFeatureService;
using aidl::vendor::oplus::hardware::displaycolorfeature::IDisplayColorFeature;

int main(int /* argc */, char** /* argv */) {
    ALOGI("vendor.oplus.hardware.displaycolorfeature-service starting up...");

    ABinderProcess_setThreadPoolMaxThreadCount(4);
    ABinderProcess_startThreadPool();

    auto service = ndk::SharedRefBase::make<DisplayColorFeatureService>();
    auto binder = service->asBinder();
    if (binder.get() != nullptr) {
        AIBinder_forceDowngradeToSystemStability(binder.get());
    }

    const std::string instance = std::string(IDisplayColorFeature::descriptor) + "/default";
    ALOGI("Registering instance: '%s'", instance.c_str());

    binder_status_t status = AServiceManager_addService(binder.get(), instance.c_str());
    if (status != STATUS_OK) {
        ALOGE("Failed to register %s with ServiceManager, status=%d", instance.c_str(), status);
        return 1;
    }

    ALOGI("Successfully registered %s with ServiceManager", instance.c_str());
    ABinderProcess_joinThreadPool();

    return 0;
}
