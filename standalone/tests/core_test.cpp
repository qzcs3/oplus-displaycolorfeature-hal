#include "DisplayColorCore.h"
#include "SysfsIo.h"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <unistd.h>
#include <vector>

using namespace oplus_displaycolor;
namespace fs = std::filesystem;

static int gPassed = 0;
static int gFailed = 0;

#define CHECK(expr)                                                               \
    do {                                                                          \
        if (expr) {                                                               \
            ++gPassed;                                                            \
        } else {                                                                  \
            ++gFailed;                                                            \
            std::cerr << "FAIL [" << __FILE__ << ":" << __LINE__ << "]: " #expr   \
                      << "\n";                                                    \
        }                                                                         \
    } while (0)

static void writeFile(const fs::path& p, const std::string& content) {
    fs::create_directories(p.parent_path());
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    ofs << content;
}

static std::string readFile(const fs::path& p) {
    std::string out;
    int rc = readSysfsString(p.string(), &out);
    assert(rc == 0);
    return out;
}

int main() {
    fs::path tmp = fs::temp_directory_path() /
                   ("oplus_displaycolor_test_" + std::to_string(::getpid()));
    fs::remove_all(tmp);
    fs::create_directories(tmp / "mdnie");

    writeFile(tmp / "mdnie/mode", "4\n");
    writeFile(tmp / "mdnie/scenario", "0\n");
    writeFile(tmp / "mdnie/whiteRGB", "0 0 0\n");
    writeFile(tmp / "mdnie/bypass", "0\n");
    writeFile(tmp / "drm/dpms", "On\n");
    writeFile(tmp / "backlight/actual_brightness", "180\n");

    ColorSysfsPaths paths;
    paths.mdnieDir = (tmp / "mdnie").string();
    paths.drmDir = (tmp / "drm").string();
    paths.backlightDir = (tmp / "backlight").string();
    DisplayColorCore core(paths);

    // 1. Unknown feature type rejection + length preservation.
    {
        CHECK(!DisplayColorCore::isKnownType(-1));
        CHECK(!DisplayColorCore::isKnownType(999));
        CHECK(core.setFeatureValue(999, {1}) == -1);
        std::vector<int32_t> out(2, 55);
        CHECK(core.getFeatureValue(999, &out) == -1);
        CHECK(out.size() == 2 && out[0] == 0 && out[1] == 0);
    }

    // 2. LocalEyecare / POST_BLEND_GAMUT (7) 4-int [enable, r*1000, g*1000, b*1000].
    {
        CHECK(DisplayColorCore::mapRgbMilliToWhiteRgb(1000, 1000, 1000) == "0 0 0");
        CHECK(DisplayColorCore::mapRgbMilliToWhiteRgb(1000, 900, 600) == "0 -25 -100");
        CHECK(DisplayColorCore::mapRgbMilliToWhiteRgb(100, 100, 100) == "-200 -200 -200");

        CHECK(core.setFeatureValue(ColorType::POST_BLEND_GAMUT, {1, 1000, 900, 600}) == 0);
        CHECK(readFile(tmp / "mdnie/whiteRGB") == "0 -25 -100");

        std::vector<int32_t> readBack;
        CHECK(core.getFeatureValue(ColorType::POST_BLEND_GAMUT, &readBack) == 0);
        CHECK(readBack.size() == 4 && readBack[0] == 1 && readBack[3] == 600);

        // Disable resets whiteRGB to neutral.
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_GAMUT, {0, 1000, 1000, 1000}) == 0);
        CHECK(readFile(tmp / "mdnie/whiteRGB") == "0 0 0");

        // Single-int gamut mode updates mdnie/mode.
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_GAMUT, {1}) == 0);
        CHECK(readFile(tmp / "mdnie/mode") == "2");
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_GAMUT, {0}) == 0);
        CHECK(readFile(tmp / "mdnie/mode") == "4");
    }

    // 3. POST_BLEND_PA (2) Game Color Space 7-int payload + disable cleanup.
    {
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_PA, {1, 1, 50, 20, 4, -50, 30}) == 0);
        CHECK(readFile(tmp / "mdnie/scenario") == "11");
        CHECK(readFile(tmp / "mdnie/whiteRGB") == "-40 -50 -70");

        // Fixed-size Java readback preserves exact array length.
        std::vector<int32_t> fixed(3, -1);
        CHECK(core.getFeatureValue(ColorType::POST_BLEND_PA, &fixed) == 0);
        CHECK(fixed.size() == 3 && fixed[0] == 1 && fixed[1] == 1 && fixed[2] == 50);

        // Disable restores UI scenario and neutral whiteRGB.
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_PA, {1, 0, 0, 0, 0, 0, 0}) == 0);
        CHECK(readFile(tmp / "mdnie/scenario") == "0");
        CHECK(readFile(tmp / "mdnie/whiteRGB") == "0 0 0");
    }

    // 4. POST_BLEND_PCC (1) RGB gain & disable.
    {
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_PCC, {1, 1000, 800, 600}) == 0);
        CHECK(readFile(tmp / "mdnie/whiteRGB") == "0 -50 -100");
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_PCC, {0}) == 0);
        CHECK(readFile(tmp / "mdnie/whiteRGB") == "0 0 0");
    }

    // 5. POST_BLEND_GC (6) 8-int RGB gain payload (does NOT touch mdnie/bypass),
    //    CLSTC (20..24, 30), SF_SHARPNESS (0x1000) round-trip.
    {
        writeFile(tmp / "mdnie/bypass", "1\n");
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_GC, {0}) == 0);
        CHECK(readFile(tmp / "mdnie/bypass") == "1");  // GC disable must not clobber bypass

        CHECK(core.setFeatureValue(ColorType::POST_BLEND_GC, {1, 1, 100, 80, 60, 0, 0, 0}) == 0);
        CHECK(readFile(tmp / "mdnie/whiteRGB") == "0 -50 -100");
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_GC, {1, 0, 100, 100, 100, 0, 0, 0}) == 0);
        CHECK(readFile(tmp / "mdnie/whiteRGB") == "0 0 0");

        CHECK(core.setFeatureValue(ColorType::CLSTC_DETAIL_ENHANCER, {1, 50}) == 0);
        CHECK(core.setFeatureValue(ColorType::SF_SHARPNESS, {40}) == 0);
        CHECK(core.setFeatureValue(ColorType::CLSTC_DEBUG_ENABLE, {0}) == 0);
        std::vector<int32_t> out;
        CHECK(core.getFeatureValue(ColorType::SF_SHARPNESS, &out) == 0 &&
              out.size() == 1 && out[0] == 40);
        // Fixed-size reuse preserves size=1 (Java Parcel.readIntArray safety).
        CHECK(core.getFeatureValue(ColorType::CLSTC_DETAIL_ENHANCER, &out) == 0 &&
              out.size() == 1 && out[0] == 1);
        // Empty input vector returns full dynamic vector (NDK callers).
        out.clear();
        CHECK(core.getFeatureValue(ColorType::CLSTC_DETAIL_ENHANCER, &out) == 0 &&
              out.size() == 2 && out[0] == 1 && out[1] == 50);
    }

    // 6. POST_BLEND_PA with displayId=0 (inValues[0] == 0) + whiteRGB arbitration.
    {
        // Enable LocalEyecare (GAMUT 4-int) first.
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_GAMUT, {1, 1000, 900, 600}) == 0);
        CHECK(readFile(tmp / "mdnie/whiteRGB") == "0 -25 -100");

        // Enable PA with inValues[0] == 0 (donor OplusStc checks size == 7, not values[0] == 1).
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_PA, {0, 1, 50, 0, 0, 0, 0}) == 0);
        CHECK(readFile(tmp / "mdnie/scenario") == "11");
        CHECK(readFile(tmp / "mdnie/whiteRGB") == "0 -35 -130");

        // Disabling PA must preserve LocalEyecare's whiteRGB offset instead of zeroing it!
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_PA, {0, 0, 0, 0, 0, 0, 0}) == 0);
        CHECK(readFile(tmp / "mdnie/scenario") == "0");
        CHECK(readFile(tmp / "mdnie/whiteRGB") == "0 -25 -100");

        // Disabling PCC must also preserve LocalEyecare's whiteRGB offset.
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_PCC, {0}) == 0);
        CHECK(readFile(tmp / "mdnie/whiteRGB") == "0 -25 -100");

        // Now disabling LocalEyecare restores neutral.
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_GAMUT, {0, 1000, 1000, 1000}) == 0);
        CHECK(readFile(tmp / "mdnie/whiteRGB") == "0 0 0");
    }

    // 7. Screen-off dpms guard: when dpms == Off, state is tracked but mDNIe sysfs is untouched.
    {
        writeFile(tmp / "mdnie/mode", "4\n");
        writeFile(tmp / "mdnie/scenario", "0\n");
        writeFile(tmp / "mdnie/whiteRGB", "0 0 0\n");
        writeFile(tmp / "drm/dpms", "Off\n");
        writeFile(tmp / "backlight/actual_brightness", "0\n");

        CHECK(core.setFeatureValue(ColorType::POST_BLEND_GAMUT, {1, 1000, 800, 600}) == 0);
        CHECK(readFile(tmp / "mdnie/whiteRGB") == "0 0 0");
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_GAMUT, {1}) == 0);
        CHECK(readFile(tmp / "mdnie/mode") == "4");
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_PA, {1, 1, 50, 0, 0, 0, 0}) == 0);
        CHECK(readFile(tmp / "mdnie/scenario") == "0");

        // State was still tracked for read-back.
        std::vector<int32_t> out;
        CHECK(core.getFeatureValue(ColorType::POST_BLEND_PA, &out) == 0 &&
              out.size() == 7 && out[1] == 1 && out[2] == 50);

        // Clean up tracked state with screen back On.
        writeFile(tmp / "drm/dpms", "On\n");
        writeFile(tmp / "backlight/actual_brightness", "180\n");
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_GAMUT, {0, 1000, 1000, 1000}) == 0);
        CHECK(core.setFeatureValue(ColorType::POST_BLEND_PA, {1, 0, 0, 0, 0, 0, 0}) == 0);
        CHECK(readFile(tmp / "mdnie/whiteRGB") == "0 0 0");
    }

    fs::remove_all(tmp);
    std::cout << "core_test: " << gPassed << " passed, " << gFailed << " failed\n";
    return gFailed == 0 ? 0 : 1;
}
