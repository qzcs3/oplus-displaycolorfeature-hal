#include "DisplayColorCore.h"
#include "SysfsIo.h"

#include <algorithm>
#include <cstdio>

namespace oplus_displaycolor {

namespace {

std::string joinPath(const std::string& dir, const char* leaf) {
    if (dir.empty()) {
        return leaf;
    }
    if (dir.back() == '/') {
        return dir + leaf;
    }
    return dir + "/" + leaf;
}

int32_t milliToMdnieOffset(int32_t milli) {
    // Donor LocalEyecare & PCC pass 1000 = 1.0 (neutral), < 1000 = attenuated channel.
    // Samsung /sys/class/mdnie/mdnie/whiteRGB accepts integer offsets in [-250..0].
    int32_t clamped = std::clamp(milli, 200, 1000);
    int32_t offset = ((clamped - 1000) * 200) / 800;  // 1000 -> 0, 200 -> -200
    return std::clamp(offset, -250, 0);
}

}  // namespace

DisplayColorCore::DisplayColorCore(ColorSysfsPaths paths)
    : paths_(std::move(paths)) {}

bool DisplayColorCore::isKnownType(int32_t type) {
    switch (type) {
        case ColorType::DEFAULT:
        case ColorType::POST_BLEND_PCC:
        case ColorType::POST_BLEND_PA:
        case ColorType::POST_BLEND_DITHER:
        case ColorType::POST_BLEND_PA_DITHER:
        case ColorType::POST_BLEND_DE:
        case ColorType::POST_BLEND_GC:
        case ColorType::POST_BLEND_GAMUT:
        case ColorType::POST_BLEND_IGC:
        case ColorType::STC_DEBUG_ENABLE:
        case ColorType::CLSTC_DETAIL_ENHANCER:
        case ColorType::CLSTC_IGC_FEATURE:
        case ColorType::CLSTC_CSC_FEATURE:
        case ColorType::CLSTC_GC_FEATURE:
        case ColorType::CLSTC_DLUT_FEATURE:
        case ColorType::CLSTC_DEBUG_ENABLE:
        case ColorType::SF_SHARPNESS:
            return true;
        default:
            return false;
    }
}

std::string DisplayColorCore::mapRgbMilliToWhiteRgb(int32_t rMilli,
                                                    int32_t gMilli,
                                                    int32_t bMilli) {
    int32_t ro = milliToMdnieOffset(rMilli);
    int32_t go = milliToMdnieOffset(gMilli);
    int32_t bo = milliToMdnieOffset(bMilli);
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%d %d %d", ro, go, bo);
    return std::string(buf);
}

int32_t DisplayColorCore::mapGamutToMdnieMode(int32_t gamutMode) {
    // Samsung A52s mDNIe modes: 0=Dynamic, 1=Standard/Cinema, 2=Natural, 3=Movie, 4=Auto/Vivid
    switch (gamutMode) {
        case 0: return 4;  // Default/Native -> Auto/Vivid
        case 1: return 2;  // sRGB -> Natural
        case 2: return 1;  // DCI-P3 -> Standard/Cinema
        case 3: return 0;  // Wide/Vivid -> Dynamic
        default: return 4;
    }
}

void DisplayColorCore::writeWhiteRgbLocked(const std::string& rgb) {
    (void)writeSysfsString(joinPath(paths_.mdnieDir, "whiteRGB"), rgb);
}

void DisplayColorCore::applyPccLocked(const std::vector<int32_t>& inValues) {
    if (inValues.empty() || inValues[0] == 0) {
        writeWhiteRgbLocked("0 0 0");
        return;
    }
    if (inValues.size() >= 4) {
        writeWhiteRgbLocked(mapRgbMilliToWhiteRgb(inValues[1], inValues[2], inValues[3]));
    }
}

void DisplayColorCore::applyPaLocked(const std::vector<int32_t>& inValues) {
    // Game Color Space layout from OplusFeatureGameColorSpace.java:
    //   [1, status, hue(-100..100), sat(-50..50), contrast(-12..12), bright(-100..100), sharp(-100..100)]
    if (inValues.empty()) {
        (void)writeSysfsString(joinPath(paths_.mdnieDir, "scenario"), "0");
        writeWhiteRgbLocked("0 0 0");
        return;
    }
    if (inValues.size() >= 7 && inValues[0] == 1) {
        const int32_t status = inValues[1];
        if (status == 0) {
            (void)writeSysfsString(joinPath(paths_.mdnieDir, "scenario"), "0");
            writeWhiteRgbLocked("0 0 0");
            return;
        }
        // Samsung mDNIe content mode 11 = GAME_MODE (verified in SemMdnieManagerService.java).
        (void)writeSysfsString(joinPath(paths_.mdnieDir, "scenario"), "11");
        // Apply subtle monotonic warm/cool whiteRGB shift from tone(hue=inValues[2]) & bright(inValues[5]).
        const int32_t hue = std::clamp(inValues[2], -100, 100);
        const int32_t bright = std::clamp(inValues[5], -100, 100);
        int32_t rOff = 0, gOff = 0, bOff = 0;
        if (hue > 0) {
            bOff -= (hue * 60) / 100;
            gOff -= (hue * 20) / 100;
        } else if (hue < 0) {
            rOff -= ((-hue) * 60) / 100;
            gOff -= ((-hue) * 20) / 100;
        }
        if (bright < 0) {
            const int32_t dim = ((-bright) * 80) / 100;
            rOff -= dim;
            gOff -= dim;
            bOff -= dim;
        }
        rOff = std::clamp(rOff, -250, 0);
        gOff = std::clamp(gOff, -250, 0);
        bOff = std::clamp(bOff, -250, 0);
        char buf[48];
        std::snprintf(buf, sizeof(buf), "%d %d %d", rOff, gOff, bOff);
        writeWhiteRgbLocked(buf);
        return;
    }
    // Generic PA toggle ([0] disable / [1] enable).
    (void)writeSysfsString(joinPath(paths_.mdnieDir, "scenario"),
                           inValues[0] != 0 ? "1" : "0");
}

void DisplayColorCore::applyGamutLocked(const std::vector<int32_t>& inValues) {
    if (inValues.empty()) {
        writeWhiteRgbLocked("0 0 0");
        return;
    }
    // Donor LocalEyecare::setStcFeatureValue layout: [enable, r*1000, g*1000, b*1000] (4 ints).
    if (inValues.size() == 4) {
        if (inValues[0] == 0) {
            writeWhiteRgbLocked("0 0 0");
        } else {
            writeWhiteRgbLocked(mapRgbMilliToWhiteRgb(inValues[1], inValues[2], inValues[3]));
        }
        return;
    }
    // Single-int gamut mode selection.
    const int32_t mdnieMode = mapGamutToMdnieMode(inValues[0]);
    (void)writeSysfsString(joinPath(paths_.mdnieDir, "mode"), std::to_string(mdnieMode));
}

int32_t DisplayColorCore::getFeatureValue(int32_t type, std::vector<int32_t>* outValues) {
    if (!outValues) {
        return -1;
    }
    const size_t reqLen = outValues->size();
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<int32_t> vals;
    auto it = state_.find(type);
    if (it != state_.end()) {
        vals = it->second;
    } else if (isKnownType(type)) {
        vals.push_back(0);
    } else {
        if (reqLen > 0) {
            outValues->assign(reqLen, 0);
        } else {
            outValues->clear();
        }
        return -1;
    }

    if (reqLen == 0) {
        *outValues = std::move(vals);
    } else {
        outValues->assign(reqLen, 0);
        const size_t n = std::min(reqLen, vals.size());
        for (size_t i = 0; i < n; ++i) {
            (*outValues)[i] = vals[i];
        }
    }
    return 0;
}

int32_t DisplayColorCore::setFeatureValue(int32_t type, const std::vector<int32_t>& inValues) {
    if (!isKnownType(type)) {
        return -1;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    state_[type] = inValues;

    switch (type) {
        case ColorType::POST_BLEND_PCC:
            applyPccLocked(inValues);
            break;
        case ColorType::POST_BLEND_PA:
            applyPaLocked(inValues);
            break;
        case ColorType::POST_BLEND_GAMUT:
            applyGamutLocked(inValues);
            break;
        case ColorType::POST_BLEND_GC:
            if (!inValues.empty() && inValues[0] == 0) {
                (void)writeSysfsString(joinPath(paths_.mdnieDir, "bypass"), "0");
            }
            break;
        case ColorType::POST_BLEND_DE:
        case ColorType::CLSTC_DETAIL_ENHANCER:
        case ColorType::SF_SHARPNESS:
        case ColorType::POST_BLEND_DITHER:
        case ColorType::POST_BLEND_PA_DITHER:
        case ColorType::POST_BLEND_IGC:
        case ColorType::CLSTC_IGC_FEATURE:
        case ColorType::CLSTC_CSC_FEATURE:
        case ColorType::CLSTC_GC_FEATURE:
        case ColorType::CLSTC_DLUT_FEATURE:
        case ColorType::STC_DEBUG_ENABLE:
        case ColorType::CLSTC_DEBUG_ENABLE:
        case ColorType::DEFAULT:
        default:
            // State tracked in-memory; no MTK PQ props or illegal SurfaceFlinger execs.
            break;
    }
    return 0;
}

}  // namespace oplus_displaycolor
