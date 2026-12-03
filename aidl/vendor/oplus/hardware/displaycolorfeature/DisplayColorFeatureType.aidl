package vendor.oplus.hardware.displaycolorfeature;

@VintfStability
@Backing(type="int")
enum DisplayColorFeatureType {
    DISPLAY_COLOR_DEFAULT = 0,
    POST_BLEND_PCC = 1,
    POST_BLEND_PA = 2,
    POST_BLEND_DITHER = 3,
    POST_BLEND_PA_DITHER = 4,
    POST_BLEND_DE = 5,
    POST_BLEND_GC = 6,
    POST_BLEND_GAMUT = 7,
    POST_BLEND_IGC = 8,
    STC_DEBUG_ENABLE = 19,
    CLSTC_DETAIL_ENHANCER = 20,
    CLSTC_IGC_FEATURE = 21,
    CLSTC_CSC_FEATURE = 22,
    CLSTC_GC_FEATURE = 23,
    CLSTC_DLUT_FEATURE = 24,
    CLSTC_DEBUG_ENABLE = 30,
    SF_SHARPNESS = 4096,
}
