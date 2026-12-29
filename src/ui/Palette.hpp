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

// Source unique des couleurs (carrefour réaliste et interface verre dépoli sombre).
struct Palette {
    // Décors naturels et voirie (inspirés de la vue de dessus de référence)
    static constexpr Color kGrass{76, 108, 46, 255};
    static constexpr Color kGrassDark{58, 86, 36, 255};
    static constexpr Color kIslandGrass{82, 118, 52, 255};
    static constexpr Color kSidewalk{202, 196, 184, 255};
    static constexpr Color kSidewalkBorder{162, 156, 144, 255};
    static constexpr Color kCurb{142, 138, 130, 255};
    static constexpr Color kAsphalt{76, 75, 74, 255};
    static constexpr Color kAsphaltEdge{58, 57, 56, 255};
    static constexpr Color kAsphaltDark{42, 42, 44, 255};
    static constexpr Color kTireWear{58, 57, 56, 70};
    static constexpr Color kMarkingWhite{238, 236, 228, 215};
    static constexpr Color kCrosswalkWhite{244, 242, 236, 240};

    // Végétation et ombres portées (soleil haut-gauche)
    static constexpr Color kTreeShadow{22, 34, 18, 95};
    static constexpr Color kTreeDark{38, 72, 28, 255};
    static constexpr Color kTreeMid{58, 98, 38, 255};
    static constexpr Color kTreeLight{86, 128, 52, 255};
    static constexpr Color kFountainRim{206, 174, 128, 255};
    static constexpr Color kFountainShadow{88, 76, 62, 160};
    static constexpr Color kFountainWater{78, 128, 152, 255};
    static constexpr Color kFountainHighlight{144, 194, 214, 185};

    // Passages piétons, feux et inhibitions
    static constexpr Color kCrosswalkPedGreen{52, 211, 122, 245};
    static constexpr Color kCrosswalkPedRed{220, 72, 68, 215};
    static constexpr Color kLightGreen{46, 232, 128, 255};
    static constexpr Color kLightOrange{255, 178, 32, 255};
    static constexpr Color kLightRed{255, 72, 68, 255};
    static constexpr Color kLightGreenDim{22, 64, 42, 255};
    static constexpr Color kLightOrangeDim{72, 50, 18, 255};
    static constexpr Color kLightRedDim{74, 24, 24, 255};
    static constexpr Color kSignalHousing{28, 30, 36, 255};
    static constexpr Color kSignalBezel{120, 128, 142, 220};
    static constexpr Color kSignalPedBezel{210, 216, 226, 235};
    static constexpr Color kSignalPole{142, 148, 158, 255};
    static constexpr Color kTurnSignalAmber{255, 190, 40, 245};
    static constexpr Color kInhibitedRed{224, 52, 52, 150};

    // Usagers et véhicules réalistes
    static constexpr Color kVehicleShadow{12, 14, 18, 135};
    static constexpr Color kVehicleNormal{52, 136, 232, 255};
    static constexpr Color kVehicleNormalRoof{82, 160, 244, 255};
    static constexpr Color kVehicleEmergency{224, 48, 48, 255};
    static constexpr Color kVehicleEmergencyRoof{244, 78, 78, 255};
    static constexpr Color kVehicleGlass{28, 38, 52, 240};
    static constexpr Color kHeadlightGlow{255, 246, 190, 225};
    static constexpr Color kBrakelightGlow{255, 48, 48, 245};
    static constexpr Color kEmergencyHalo{255, 82, 82, 135};
    static constexpr Color kTrimPolice{64, 196, 255, 255};
    static constexpr Color kTrimFire{255, 167, 38, 255};
    static constexpr Color kTrimAmbulance{250, 250, 250, 255};
    static constexpr Color kPedestrianYellow{250, 214, 48, 255};

    // Contours d'attente et interblocage
    static constexpr Color kOutlineNoCredit{245, 130, 32, 255};
    static constexpr Color kOutlineWaiting{245, 208, 42, 255};
    static constexpr Color kDeadlockPulseDark{132, 20, 26, 255};
    static constexpr Color kDeadlockPulseBright{255, 68, 68, 255};

    // Crédits
    static constexpr Color kCreditNormal{114, 137, 255, 255};
    static constexpr Color kCreditReserved{240, 84, 84, 255};
    static constexpr Color kCreditEmpty{255, 255, 255, 26};

    // Interface verre dépoli sombre (style macOS / Explorer moderne)
    static constexpr Color kOverlayShadow{0, 0, 0, 130};
    static constexpr Color kPanelGlass{18, 19, 24, 218};
    static constexpr Color kPanelTopTint{255, 255, 255, 10};
    static constexpr Color kCardGlass{255, 255, 255, 11};
    static constexpr Color kCardSubtle{255, 255, 255, 16};
    static constexpr Color kGlassBorder{255, 255, 255, 34};
    static constexpr Color kCardBorder{255, 255, 255, 22};
    static constexpr Color kDivider{255, 255, 255, 16};
    static constexpr Color kButtonBg{255, 255, 255, 14};
    static constexpr Color kButtonHover{255, 255, 255, 28};
    static constexpr Color kButtonActive{112, 124, 255, 76};
    static constexpr Color kButtonActiveBorder{148, 160, 255, 185};
    static constexpr Color kAccentBlue{132, 146, 255, 255};
    static constexpr Color kTextPrimary{245, 246, 250, 248};
    static constexpr Color kTextMuted{168, 174, 188, 220};
    static constexpr Color kTextSection{146, 152, 166, 200};
    static constexpr Color kStatusOk{68, 214, 134, 255};
    static constexpr Color kStatusKo{242, 86, 86, 255};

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
