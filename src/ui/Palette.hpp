#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ui {

struct Color {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;
};

// Source unique des couleurs de l'interface (véhicules, feux, décors, panneaux).
struct Palette {
    // Décors (inspirés de la vue de dessus de référence)
    static constexpr Color kGrass{72, 118, 56, 255};
    static constexpr Color kGrassAccent{62, 104, 48, 255};
    static constexpr Color kIslandGrass{78, 128, 60, 255};
    static constexpr Color kSidewalk{198, 195, 186, 255};
    static constexpr Color kCurb{158, 154, 146, 255};
    static constexpr Color kAsphalt{66, 68, 74, 255};
    static constexpr Color kAsphaltDark{54, 56, 62, 255};
    static constexpr Color kMarkingWhite{232, 232, 226, 255};
    static constexpr Color kCrosswalkWhite{242, 242, 238, 255};
    static constexpr Color kTreeShadow{36, 58, 30, 120};
    static constexpr Color kTreeDark{42, 86, 36, 255};
    static constexpr Color kTreeLight{68, 122, 52, 255};
    static constexpr Color kFountainRim{195, 170, 130, 255};
    static constexpr Color kFountainWater{86, 138, 162, 255};

    // Passages piétons, feux et inhibitions
    static constexpr Color kCrosswalkPedGreen{46, 204, 113, 255};
    static constexpr Color kCrosswalkPedRed{214, 69, 65, 255};
    static constexpr Color kLightGreen{46, 204, 113, 255};
    static constexpr Color kLightOrange{243, 156, 18, 255};
    static constexpr Color kLightRed{231, 76, 60, 255};
    static constexpr Color kInhibitedRed{220, 48, 48, 170};

    // Usagers et états
    static constexpr Color kVehicleNormal{52, 132, 224, 255};
    static constexpr Color kVehicleEmergency{226, 48, 48, 255};
    static constexpr Color kEmergencyHalo{255, 82, 82, 150};
    static constexpr Color kTrimPolice{64, 196, 255, 255};
    static constexpr Color kTrimFire{255, 167, 38, 255};
    static constexpr Color kTrimAmbulance{250, 250, 250, 255};
    static constexpr Color kPedestrianYellow{250, 214, 48, 255};

    // Contours d'attente et interblocage
    static constexpr Color kOutlineNoCredit{245, 130, 32, 255};
    static constexpr Color kOutlineWaiting{245, 208, 42, 255};
    static constexpr Color kDeadlockPulseDark{128, 18, 24, 255};
    static constexpr Color kDeadlockPulseBright{255, 64, 64, 255};

    // Crédits et interface
    static constexpr Color kCreditNormal{52, 152, 219, 255};
    static constexpr Color kCreditReserved{231, 76, 60, 255};
    static constexpr Color kCreditEmpty{60, 66, 76, 255};

    static constexpr Color kPanelBg{24, 28, 36, 255};
    static constexpr Color kCardBg{34, 39, 50, 255};
    static constexpr Color kBorder{64, 72, 88, 255};
    static constexpr Color kButtonBg{52, 60, 76, 255};
    static constexpr Color kButtonActive{56, 124, 200, 255};
    static constexpr Color kTextPrimary{236, 240, 246, 255};
    static constexpr Color kTextMuted{160, 170, 185, 255};
    static constexpr Color kStatusOk{46, 204, 113, 255};
    static constexpr Color kStatusKo{231, 76, 60, 255};

    // Couleur distincte par branche destination (paramétrique en n).
    static Color branchDestinationColor(int branch, int branchCount) {
        const int n = std::max(1, branchCount);
        const float hue = (360.0f * static_cast<float>((branch % n + n) % n)) / static_cast<float>(n);
        return hsvToRgb(hue, 0.80f, 0.95f);
    }

private:
    static Color hsvToRgb(float h, float s, float v) {
        const float c = v * s;
        const float x = c * (1.0f - std::abs(std::fmod(h / 60.0f, 2.0f) - 1.0f));
        const float m = v - c;
        float r = 0.0f, g = 0.0f, b = 0.0f;
        if (h < 60.0f) { r = c; g = x; }
        else if (h < 120.0f) { r = x; g = c; }
        else if (h < 180.0f) { g = c; b = x; }
        else if (h < 240.0f) { g = x; b = c; }
        else if (h < 300.0f) { r = x; b = c; }
        else { r = c; b = x; }
        return Color{
            static_cast<std::uint8_t>((r + m) * 255.0f),
            static_cast<std::uint8_t>((g + m) * 255.0f),
            static_cast<std::uint8_t>((b + m) * 255.0f),
            255
        };
    }
};

} // namespace ui
