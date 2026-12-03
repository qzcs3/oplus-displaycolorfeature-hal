#pragma once

#include <aidl/vendor/oplus/hardware/displaycolorfeature/BnDisplayColorFeature.h>

#include "DisplayColorCore.h"

namespace aidl::vendor::oplus::hardware::displaycolorfeature {

class DisplayColorFeatureService final : public BnDisplayColorFeature {
public:
    explicit DisplayColorFeatureService(oplus_displaycolor::ColorSysfsPaths paths = {});
    ~DisplayColorFeatureService() override = default;

    ::ndk::ScopedAStatus getDisplayColorFeatureValue(
        DisplayColorFeatureType in_type,
        std::vector<int32_t>* out_values,
        int32_t* _aidl_return) override;

    ::ndk::ScopedAStatus setDisplayColorFeatureValue(
        DisplayColorFeatureType in_type,
        const std::vector<int32_t>& in_values,
        int32_t* _aidl_return) override;

private:
    oplus_displaycolor::DisplayColorCore core_;
};

}  // namespace aidl::vendor::oplus::hardware::displaycolorfeature
