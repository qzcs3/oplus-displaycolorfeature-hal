#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace oplus_displaycolor {

// ColorOS 17 DisplayColorFeatureType constants (verified from Ace 6 libclstc_color_feature.so
// & displaycolorfeature_test).
namespace ColorType {
constexpr int32_t DEFAULT               = 0;
constexpr int32_t POST_BLEND_PCC        = 1;
constexpr int32_t POST_BLEND_PA         = 2;
constexpr int32_t POST_BLEND_DITHER     = 3;
constexpr int32_t POST_BLEND_PA_DITHER  = 4;
constexpr int32_t POST_BLEND_DE         = 5;
constexpr int32_t POST_BLEND_GC         = 6;
constexpr int32_t POST_BLEND_GAMUT      = 7;
constexpr int32_t POST_BLEND_IGC        = 8;
constexpr int32_t STC_DEBUG_ENABLE      = 19;
constexpr int32_t CLSTC_DETAIL_ENHANCER = 20;
constexpr int32_t CLSTC_IGC_FEATURE     = 21;
constexpr int32_t CLSTC_CSC_FEATURE     = 22;
constexpr int32_t CLSTC_GC_FEATURE      = 23;
constexpr int32_t CLSTC_DLUT_FEATURE    = 24;
constexpr int32_t CLSTC_DEBUG_ENABLE    = 30;
constexpr int32_t SF_SHARPNESS          = 4096;  // 0x1000 SurfaceFlinger handleSharpness
}  // namespace ColorType

struct ColorSysfsPaths {
    std::string mdnieDir     = "/sys/class/mdnie/mdnie";
    std::string drmDir       = "/sys/class/drm/card0-DSI-1";
    std::string backlightDir = "/sys/class/backlight/panel0-backlight";
};

struct RgbOffset {
    int32_t r = 0;
    int32_t g = 0;
    int32_t b = 0;
};

class DisplayColorCore {
public:
    explicit DisplayColorCore(ColorSysfsPaths paths = {});

    int32_t getFeatureValue(int32_t type, std::vector<int32_t>* outValues);
    int32_t setFeatureValue(int32_t type, const std::vector<int32_t>& inValues);

    static bool isKnownType(int32_t type);

    // Pure conversion helpers (exposed for unit tests).
    static std::string mapRgbMilliToWhiteRgb(int32_t rMilli, int32_t gMilli, int32_t bMilli);
    static int32_t mapGamutToMdnieMode(int32_t gamutMode);

private:
    bool isPanelOnLocked() const;
    void applyPccLocked(const std::vector<int32_t>& inValues);
    void applyPaLocked(const std::vector<int32_t>& inValues);
    void applyGcLocked(const std::vector<int32_t>& inValues);
    void applyGamutLocked(const std::vector<int32_t>& inValues);
    void flushWhiteRgbLocked();
    void writeMdnieLocked(const char* leaf, const std::string& val);

    ColorSysfsPaths paths_;
    mutable std::mutex mutex_;
    std::unordered_map<int32_t, std::vector<int32_t>> state_;
    RgbOffset pccOffset_;
    RgbOffset paOffset_;
    RgbOffset gcOffset_;
    RgbOffset gamutOffset_;
};

}  // namespace oplus_displaycolor
