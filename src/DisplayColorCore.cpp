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

bool DisplayColorCore::isPanelOnLocked() const {
    std::string dpms;
    if (readSysfsString(joinPath(paths_.drmDir, "dpms"), &dpms) == 0) {
        if (dpms == "On") {
            return true;
        }
        if (dpms == "Off") {
            return false;
        }
    }
    std::string ab;
    int32_t val = 0;
    if (readSysfsString(joinPath(paths_.backlightDir, "actual_brightness"), &ab) == 0 &&
        parseStrictInt(ab, &val)) {
        return val > 0;
    }
    return false;
}

void DisplayColorCore::writeMdnieLocked(const char* leaf, const std::string& val) {
    if (!isPanelOnLocked()) {
        // Samsung A52s SDE mDNIe logs "Panel is not ready. Panel State(0)" when dpms == Off.
        return;
    }
    (void)writeSysfsString(joinPath(paths_.mdnieDir, leaf), val);
}

void DisplayColorCore::flushWhiteRgbLocked() {
    int32_t r = std::clamp(pccOffset_.r + paOffset_.r + gcOffset_.r + gamutOffset_.r, -250, 0);
    int32_t g = std::clamp(pccOffset_.g + paOffset_.g + gcOffset_.g + gamutOffset_.g, -250, 0);
    int32_t b = std::clamp(pccOffset_.b + paOffset_.b + gcOffset_.b + gamutOffset_.b, -250, 0);
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%d %d %d", r, g, b);
    writeMdnieLocked("whiteRGB", buf);
}

void DisplayColorCore::applyPccLocked(const std::vector<int32_t>& inValues) {
    if (inValues.empty() || inValues[0] == 0) {
        pccOffset_ = {};
        flushWhiteRgbLocked();
        return;
    }
    if (inValues.size() >= 4) {
        pccOffset_.r = milliToMdnieOffset(inValues[1]);
        pccOffset_.g = milliToMdnieOffset(inValues[2]);
        pccOffset_.b = milliToMdnieOffset(inValues[3]);
        flushWhiteRgbLocked();
    }
}

void DisplayColorCore::applyPaLocked(const std::vector<int32_t>& inValues) {
    // Game Color Space layout from OplusFeatureGameColorSpace.java & donor OplusStc::setStcFeatureValue:
    //   [flag/displayId, status, hue(-100..100), sat(-50..50), contrast(-12..12), bright(-100..100), sharp(-100..100)]
    if (inValues.empty()) {
        writeMdnieLocked("scenario", "0");
        paOffset_ = {};
        flushWhiteRgbLocked();
        return;
    }
    if (inValues.size() >= 7) {
        const int32_t status = inValues[1];
        if (status == 0) {
            writeMdnieLocked("scenario", "0");
            paOffset_ = {};
            flushWhiteRgbLocked();
            return;
        }
        // Samsung mDNIe content mode 11 = GAME_MODE (verified in SemMdnieManagerService.java).
        writeMdnieLocked("scenario", "11");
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
        paOffset_.r = std::clamp(rOff, -250, 0);
        paOffset_.g = std::clamp(gOff, -250, 0);
        paOffset_.b = std::clamp(bOff, -250, 0);
        flushWhiteRgbLocked();
        return;
    }
    // Generic PA toggle ([0] disable / [1] enable).
    writeMdnieLocked("scenario", inValues[0] != 0 ? "1" : "0");
}

void DisplayColorCore::applyGcLocked(const std::vector<int32_t>& inValues) {
    // Donor OplusStc::setStcFeatureValue (type == 6, size == 8):
    //   [mode, enable, rGain(100), gGain(100), bGain(100), rOff, gOff, bOff]
    if (inValues.size() == 8) {
        if (inValues[1] == 0) {
            gcOffset_ = {};
        } else {
            gcOffset_.r = milliToMdnieOffset(std::clamp(inValues[2], 0, 100) * 10);
            gcOffset_.g = milliToMdnieOffset(std::clamp(inValues[3], 0, 100) * 10);
            gcOffset_.b = milliToMdnieOffset(std::clamp(inValues[4], 0, 100) * 10);
        }
        flushWhiteRgbLocked();
        return;
    }
    if (inValues.empty() || inValues[0] == 0) {
        if (gcOffset_.r != 0 || gcOffset_.g != 0 || gcOffset_.b != 0) {
            gcOffset_ = {};
            flushWhiteRgbLocked();
        }
    }
}

void DisplayColorCore::applyGamutLocked(const std::vector<int32_t>& inValues) {
    if (inValues.empty()) {
        gamutOffset_ = {};
        flushWhiteRgbLocked();
        return;
    }
    // Donor LocalEyecare::setStcFeatureValue layout: [enable, r*1000, g*1000, b*1000] (4 ints).
    if (inValues.size() == 4) {
        if (inValues[0] == 0) {
            gamutOffset_ = {};
        } else {
            gamutOffset_.r = milliToMdnieOffset(inValues[1]);
            gamutOffset_.g = milliToMdnieOffset(inValues[2]);
            gamutOffset_.b = milliToMdnieOffset(inValues[3]);
        }
        flushWhiteRgbLocked();
        return;
    }
    // Single-int gamut mode selection.
    const int32_t mdnieMode = mapGamutToMdnieMode(inValues[0]);
    writeMdnieLocked("mode", std::to_string(mdnieMode));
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
            applyGcLocked(inValues);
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
