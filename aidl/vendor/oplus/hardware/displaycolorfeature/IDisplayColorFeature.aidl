package vendor.oplus.hardware.displaycolorfeature;

import vendor.oplus.hardware.displaycolorfeature.DisplayColorFeatureType;

@VintfStability
interface IDisplayColorFeature {
    int getDisplayColorFeatureValue(in DisplayColorFeatureType type, out int[] values);
    int setDisplayColorFeatureValue(in DisplayColorFeatureType type, in int[] values);
}
