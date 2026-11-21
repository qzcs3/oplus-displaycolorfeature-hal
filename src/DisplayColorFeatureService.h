#pragma once

#include <aidl/vendor/oplus/hardware/displaycolorfeature/BnDisplayColorFeature.h>
#include <vector>
#include <string>
#include <thread>
#include <mutex>

namespace aidl {
namespace vendor {
namespace oplus {
namespace hardware {
namespace displaycolorfeature {

class DisplayColorFeatureService : public BnDisplayColorFeature {
public:
    DisplayColorFeatureService();
    virtual ~DisplayColorFeatureService();

    ::ndk::ScopedAStatus getDisplayColorFeatureValue(
        DisplayColorFeatureType in_type,
        std::vector<int32_t>* out_values,
        int32_t* _aidl_return) override;

    ::ndk::ScopedAStatus setDisplayColorFeatureValue(
        DisplayColorFeatureType in_type,
        const std::vector<int32_t>& in_values,
        int32_t* _aidl_return) override;

private:
    static void applyColorTuneAsync(DisplayColorFeatureType type, const std::vector<int32_t>& values, uint64_t seq);
    static void executeSurfaceFlingerTransform(bool enable, const float matrix[16]);
    static void calculateMatrixFromParams(const std::vector<int32_t>& values, float matrix[16]);
    static void applySharpness(int p4_sharpness);
    static bool loadMatrixFromXml(const std::string& path, float matrix[16]);
};

}  // namespace displaycolorfeature
}  // namespace hardware
}  // namespace oplus
}  // namespace vendor
}  // namespace aidl
