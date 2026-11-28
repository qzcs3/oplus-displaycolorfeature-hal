#include "DisplayColorFeatureService.h"
#include <android/log.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <fstream>
#include <cmath>
#include <unistd.h>
#include <atomic>
#include <mutex>
#include <cinttypes>
#include <sys/system_properties.h>

#include "debug_log.h"

#define LOG_TAG "DisplayColorFeatureHal"
#define ALOGI(...) \
    do { if (rianixia_debug::debug_enabled()) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__); } while (0)
#define ALOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)
#define ALOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace aidl {
namespace vendor {
namespace oplus {
namespace hardware {
namespace displaycolorfeature {

static std::atomic<uint64_t> sSequence{0};
static std::mutex sTransformMutex;

DisplayColorFeatureService::DisplayColorFeatureService() {
    ALOGI("DisplayColorFeatureService initialized");
}

DisplayColorFeatureService::~DisplayColorFeatureService() {
    ALOGI("DisplayColorFeatureService destroyed");
}

::ndk::ScopedAStatus DisplayColorFeatureService::getDisplayColorFeatureValue(
    DisplayColorFeatureType in_type,
    std::vector<int32_t>* out_values,
    int32_t* _aidl_return)
{
    ALOGI("getDisplayColorFeatureValue: type=%d", static_cast<int>(in_type));
    if (out_values) {
        out_values->clear();
    }
    if (_aidl_return) {
        *_aidl_return = 0;
    }
    return ::ndk::ScopedAStatus::ok();
}

::ndk::ScopedAStatus DisplayColorFeatureService::setDisplayColorFeatureValue(
    DisplayColorFeatureType in_type,
    const std::vector<int32_t>& in_values,
    int32_t* _aidl_return)
{
    std::stringstream ss;
    ss << "type=" << static_cast<int>(in_type) << " count=" << in_values.size() << " [";
    for (size_t i = 0; i < in_values.size(); ++i) {
        if (i > 0) ss << ", ";
        ss << in_values[i];
    }
    ss << "]";
    ALOGI("setDisplayColorFeatureValue: %s", ss.str().c_str());

    if (_aidl_return) {
        *_aidl_return = 0;
    }

    uint64_t seq = ++sSequence;
    std::vector<int32_t> valuesCopy = in_values;
    DisplayColorFeatureType typeCopy = in_type;
    std::thread([typeCopy, valuesCopy, seq]() {
        applyColorTuneAsync(typeCopy, valuesCopy, seq);
    }).detach();

    return ::ndk::ScopedAStatus::ok();
}

void DisplayColorFeatureService::executeSurfaceFlingerTransform(bool enable, const float matrix[16]) {
    std::lock_guard<std::mutex> lock(sTransformMutex);

    if (!enable || matrix == nullptr) {
        ALOGI("Clearing SurfaceFlinger color transform via service call 1015 i32 0");
        system("/system/bin/service call SurfaceFlinger 1015 i32 0 >/dev/null 2>&1");
        return;
    }

    char cmd[512];
    int len = snprintf(cmd, sizeof(cmd), "/system/bin/service call SurfaceFlinger 1015 i32 1");
    for (int i = 0; i < 16; ++i) {
        len += snprintf(cmd + len, sizeof(cmd) - len, " f %.4f", matrix[i]);
    }
    snprintf(cmd + len, sizeof(cmd) - len, " >/dev/null 2>&1");

    ALOGI("Applying SurfaceFlinger color transform: %s", cmd);
    int ret = system(cmd);
    ALOGI("SurfaceFlinger transaction 1015 completed with ret=%d", ret);
}

void DisplayColorFeatureService::applySharpness(int p4_sharpness) {
    int idx = 2;
    int ultrares = 0;
    if (p4_sharpness > 50) {
        idx = 4;
        ultrares = p4_sharpness;
    } else if (p4_sharpness > 0) {
        idx = 3;
        ultrares = p4_sharpness;
    } else if (p4_sharpness == 0) {
        idx = 2;
        ultrares = 0;
    } else if (p4_sharpness < -50) {
        idx = 0;
        ultrares = 0;
    } else {
        idx = 1;
        ultrares = 0;
    }

    char idxStr[16];
    snprintf(idxStr, sizeof(idxStr), "%d", idx);
    __system_property_set("persist.vendor.sys.pq.shp.idx", idxStr);

    char ultraStr[16];
    snprintf(ultraStr, sizeof(ultraStr), "%d", ultrares);
    __system_property_set("persist.vendor.sys.pq.ultrares.strength", ultraStr);

    char strengthStr[16];
    snprintf(strengthStr, sizeof(strengthStr), "%d", p4_sharpness);
    __system_property_set("persist.vendor.sys.pq.shp.strength", strengthStr);

    ALOGI("Applied MTK PQ Sharpness: p4=%d -> shp.idx=%s, ultrares=%s, strength=%s",
          p4_sharpness, idxStr, ultraStr, strengthStr);
}

void DisplayColorFeatureService::calculateMatrixFromParams(const std::vector<int32_t>& values, float matrix[16]) {
    // Parameter definitions from GameSpace UI (GameGlobalFilterHelper.l() & GameGlobalFilterEditAdapter.kt):
    // values[0]: mode/marker = 1
    // values[1]: status (1 = enabled, 0 = disabled)
    // values[2]: p0 = Tone / Hue: range [-100 .. +100], 0 = neutral
    // values[3]: p1 = Saturation: range [-50 .. +50], 0 = neutral
    // values[4]: p2 = Contrast ratio: range [-12 .. +12], 0 = neutral
    // values[5]: p3 = Brightness: range [-100 .. +100], 0 = neutral
    // values[6]: p4 = Sharpness: range [-100 .. +100], 0 = neutral
    int p0 = 0;
    int p1 = 0;
    int p2 = 0;
    int p3 = 0;
    int p4 = 0;

    if (values.size() >= 7) {
        p0 = values[2];
        p1 = values[3];
        p2 = values[4];
        p3 = values[5];
        p4 = values[6];
    }

    ALOGI("Computing color matrix: tone(p0)=%d, sat(p1)=%d, contrast(p2)=%d, bright(p3)=%d, sharp(p4)=%d",
          p0, p1, p2, p3, p4);

    // Apply hardware sharpness to MediaTek PQ
    applySharpness(p4);

    // 1. Saturation factor S: 0 is 1.0 (neutral), range [0.3 .. 1.7]
    float S = 1.0f + (static_cast<float>(p1) / 50.0f) * 0.7f;
    if (S < 0.0f) S = 0.0f;
    if (S > 3.0f) S = 3.0f;

    // Rec.709 luminance weights
    const float rw = 0.2126f;
    const float gw = 0.7152f;
    const float bw = 0.0722f;

    // Saturation 3x3 matrix
    float s00 = (1.0f - S) * rw + S;
    float s01 = (1.0f - S) * gw;
    float s02 = (1.0f - S) * bw;

    float s10 = (1.0f - S) * rw;
    float s11 = (1.0f - S) * gw + S;
    float s12 = (1.0f - S) * bw;

    float s20 = (1.0f - S) * rw;
    float s21 = (1.0f - S) * gw;
    float s22 = (1.0f - S) * bw + S;

    // 2. Tone (Hue rotation): angle theta in radians
    // p0 in [-100 .. +100] maps to +/- 45 degrees (+/- pi/4)
    float theta = (static_cast<float>(p0) / 100.0f) * (3.14159265f / 4.0f);
    float cos_t = cosf(theta);
    float sin_t = sinf(theta);

    // Luminance-preserving hue rotation matrix
    float h00 = rw + cos_t * (1.0f - rw) - sin_t * rw;
    float h01 = gw - cos_t * gw - sin_t * gw;
    float h02 = bw - cos_t * bw + sin_t * (1.0f - bw);

    float h10 = rw - cos_t * rw + sin_t * 0.143f;
    float h11 = gw + cos_t * (1.0f - gw) + sin_t * 0.140f;
    float h12 = bw - cos_t * bw - sin_t * 0.283f;

    float h20 = rw - cos_t * rw - sin_t * (1.0f - rw);
    float h21 = gw - cos_t * gw + sin_t * gw;
    float h22 = bw + cos_t * (1.0f - bw) + sin_t * bw;

    // Multiply: M_color = M_sat * M_hue
    float c00 = s00 * h00 + s01 * h10 + s02 * h20;
    float c01 = s00 * h01 + s01 * h11 + s02 * h21;
    float c02 = s00 * h02 + s01 * h12 + s02 * h22;

    float c10 = s10 * h00 + s11 * h10 + s12 * h20;
    float c11 = s10 * h01 + s11 * h11 + s12 * h21;
    float c12 = s10 * h02 + s11 * h12 + s12 * h22;

    float c20 = s20 * h00 + s21 * h10 + s22 * h20;
    float c21 = s20 * h01 + s21 * h11 + s22 * h21;
    float c22 = s20 * h02 + s21 * h12 + s22 * h22;

    // 3. Contrast factor C: range [0.65 .. 1.35]
    float C = 1.0f + (static_cast<float>(p2) / 12.0f) * 0.35f;
    if (C < 0.1f) C = 0.1f;
    if (C > 2.5f) C = 2.5f;

    // 4. Brightness factor B_scale: range [0.6 .. 1.4]
    float B_scale = 1.0f + (static_cast<float>(p3) / 100.0f) * 0.4f;
    if (B_scale < 0.2f) B_scale = 0.2f;
    if (B_scale > 2.5f) B_scale = 2.5f;

    float scale = C * B_scale;
    float offset = 0.5f * (1.0f - C) * B_scale;

    // SurfaceFlinger column-major mat4:
    // Col 0:
    matrix[0]  = c00 * scale;
    matrix[1]  = c10 * scale;
    matrix[2]  = c20 * scale;
    matrix[3]  = 0.0f; // Row 3 must be 0

    // Col 1:
    matrix[4]  = c01 * scale;
    matrix[5]  = c11 * scale;
    matrix[6]  = c21 * scale;
    matrix[7]  = 0.0f; // Row 3 must be 0

    // Col 2:
    matrix[8]  = c02 * scale;
    matrix[9]  = c12 * scale;
    matrix[10] = c22 * scale;
    matrix[11] = 0.0f; // Row 3 must be 0

    // Col 3 (Translation offsets and projective W):
    matrix[12] = offset;
    matrix[13] = offset;
    matrix[14] = offset;
    matrix[15] = 1.0f; // Row 3 must be 1
}

bool DisplayColorFeatureService::loadMatrixFromXml(const std::string& path, float matrix[16]) {
    std::ifstream file(path);
    if (!file.is_open()) {
        return false;
    }
    std::string line;
    while (std::getline(file, line)) {
        if (line.find("matrix") != std::string::npos || line.find("color_matrix") != std::string::npos) {
            float vals[16];
            int count = sscanf(line.c_str(), "%*[^0-9-]%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f",
                               &vals[0], &vals[1], &vals[2], &vals[3],
                               &vals[4], &vals[5], &vals[6], &vals[7],
                               &vals[8], &vals[9], &vals[10], &vals[11],
                               &vals[12], &vals[13], &vals[14], &vals[15]);
            if (count == 16) {
                memcpy(matrix, vals, 16 * sizeof(float));
                matrix[3] = 0.0f; matrix[7] = 0.0f; matrix[11] = 0.0f;
                matrix[15] = 1.0f;
                return true;
            }
        }
    }
    return false;
}

void DisplayColorFeatureService::applyColorTuneAsync(DisplayColorFeatureType type, const std::vector<int32_t>& values, uint64_t seq) {
    int typeInt = static_cast<int>(type);
    ALOGI("applyColorTuneAsync: seq=%" PRIu64 ", type=%d, values_count=%zu", seq, typeInt, values.size());

    // Check if this task was superseded by a newer call
    if (seq < sSequence.load()) {
        ALOGI("applyColorTuneAsync: skipping superseded seq=%" PRIu64 " (current=%" PRIu64 ")",
              seq, sSequence.load());
        return;
    }

    // Handle sharpness call from SurfaceFlinger handleSharpness (0x1000 / 4096)
    if (typeInt == 0x1000 /* 4096 */) {
        if (!values.empty()) {
            applySharpness(values[0]);
        }
        return;
    }

    if (values.empty()) {
        executeSurfaceFlingerTransform(false, nullptr);
        applySharpness(0);
        return;
    }

    int status = 1;
    if (values.size() >= 2) {
        status = values[1];
    }

    if (status == 0) {
        ALOGI("Game color filter status=0 (disabled) -> clearing transform");
        executeSurfaceFlingerTransform(false, nullptr);
        applySharpness(0);
        return;
    }

    ALOGI("Game color filter status=1 (enabled) -> applying tuning");

    float matrix[16];
    bool loadedFromXml = false;

    const char* xmlPaths[] = {
        "/data/system/game_color_space.xml",
        "/vendor/etc/game_color_space.xml",
        "/my_product/etc/game_color_space.xml"
    };
    for (const char* p : xmlPaths) {
        if (access(p, R_OK) == 0) {
            if (loadMatrixFromXml(p, matrix)) {
                ALOGI("Loaded custom matrix from %s", p);
                loadedFromXml = true;
                break;
            }
        }
    }

    if (!loadedFromXml) {
        calculateMatrixFromParams(values, matrix);
    }

    if (seq < sSequence.load()) {
        ALOGI("applyColorTuneAsync: discarding stale matrix seq=%" PRIu64, seq);
        return;
    }

    executeSurfaceFlingerTransform(true, matrix);
}

}  // namespace displaycolorfeature
}  // namespace hardware
}  // namespace oplus
}  // namespace vendor
}  // namespace aidl
