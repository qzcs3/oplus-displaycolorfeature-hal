#include "DisplayColorFeatureService.h"

namespace aidl::vendor::oplus::hardware::displaycolorfeature {

DisplayColorFeatureService::DisplayColorFeatureService(oplus_displaycolor::ColorSysfsPaths paths)
    : core_(std::move(paths)) {}

::ndk::ScopedAStatus DisplayColorFeatureService::getDisplayColorFeatureValue(
    DisplayColorFeatureType in_type,
    std::vector<int32_t>* out_values,
    int32_t* _aidl_return) {
    int32_t rc = core_.getFeatureValue(static_cast<int32_t>(in_type), out_values);
    if (_aidl_return) {
        *_aidl_return = rc;
    }
    return ::ndk::ScopedAStatus::ok();
}

::ndk::ScopedAStatus DisplayColorFeatureService::setDisplayColorFeatureValue(
    DisplayColorFeatureType in_type,
    const std::vector<int32_t>& in_values,
    int32_t* _aidl_return) {
    int32_t rc = core_.setFeatureValue(static_cast<int32_t>(in_type), in_values);
    if (_aidl_return) {
        *_aidl_return = rc;
    }
    return ::ndk::ScopedAStatus::ok();
}

}  // namespace aidl::vendor::oplus::hardware::displaycolorfeature
