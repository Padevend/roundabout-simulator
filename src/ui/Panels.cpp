#include "Panels.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>

namespace ui {

namespace {

constexpr float kFrameRadius = 16.0f;
constexpr float kCardRadius = 11.0f;
constexpr float kPillRadius = 8.0f;

// Teintes ultra-discrètes inspirées macOS Sonoma / Zyricon (évite les cadres marqués)
constexpr Color kGlassTopHighlight{255, 255, 255, 24};
constexpr Color kHairlineDivider{255, 255, 255, 13};
constexpr Color kHairlineBorder{255, 255, 255, 15};
constexpr Color kSubtleSurface{255, 255, 255, 8};
constexpr Color kSubtleRecessed{0, 0, 0, 62};
constexpr Color kPillNeutralBg{255, 255, 255, 12};
constexpr Color kTrackEmpty{255, 255, 255, 18};

std::string fmtDouble(double val, int precision = 1) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(precision) << val;
    return oss.str();
}

// Section épurée sans bordure : titre discret + séparation par l'espace (style Finder sidebar)
void drawSectionHeader(const TextRenderer& text,
                       int x,
                       int y,
                       const std::string& title) {
    if (!title.empty()) {
        text.drawText(title, x, y, Palette::kTextSection, TextRenderer::Size::Small);
    }
}

// Surface vitrée quasi imperceptible (sans contour dur) pour les blocs de données
void drawSoftSurface(SDL_Renderer* sdl,
                     const SDL_Rect& rect,
                     const TextRenderer& text,
                     const std::string& title,
                     bool withHairline = false) {
    fillRoundedRect(sdl, rect, kCardRadius, kSubtleSurface);
    if (withHairline) {
        drawRoundedBorder(sdl, rect, kCardRadius, kHairlineBorder);
    }
    if (!title.empty()) {
        text.drawText(title, rect.x + 12, rect.y + 8, Palette::kTextSection, TextRenderer::Size::Small);
    }
}

void drawHairline(SDL_Renderer* sdl, int x, int y, int w) {
    fillRect(sdl, SDL_Rect{x, y, w, 1}, kHairlineDivider);
}

void drawStatusDot(SDL_Renderer* sdl, int x, int y, Color color, int size = 6) {
    fillRoundedRect(sdl, SDL_Rect{x, y, size, size}, size * 0.5f, color);
}

void drawBadge(SDL_Renderer* sdl,
               const TextRenderer& text,
               const SDL_Rect& rect,
               const std::string& label,
               bool ok) {
    const Color bg = ok ? Color{68, 214, 134, 26} : Color{242, 86, 86, 34};
    const Color border = ok ? Color{68, 214, 134, 65} : Color{242, 86, 86, 80};
    const Color fg = ok ? Palette::kStatusOk : Palette::kStatusKo;

    fillRoundedRect(sdl, rect, 6.0f, bg);
    drawRoundedBorder(sdl, rect, 6.0f, border);
    text.drawCenteredText(label + (ok ? " OK" : " KO"), rect, fg, TextRenderer::Size::Small);
}

void drawCreditPills(SDL_Renderer* sdl, int x, int y, const app::Snapshot& snap) {
    int cx = x;
    for (int i = 0; i < snap.maxNormalCredits; ++i) {
        const bool active = (i < snap.normalCreditsRemaining);
        const Color c = active ? Palette::kCreditNormal : kTrackEmpty;
        fillRoundedRect(sdl, SDL_Rect{cx, y + 1, 13, 8}, 4.0f, c);
        cx += 16;
    }
    cx += 6;
    for (int i = 0; i < snap.maxEmergencyCredits; ++i) {
        const bool active = (i < snap.emergencyCreditsRemaining);
        const Color c = active ? Palette::kCreditReserved : kTrackEmpty;
        fillRoundedRect(sdl, SDL_Rect{cx, y + 1, 13, 8}, 4.0f, c);
        cx += 16;
    }
}

Color logLineColor(const std::string& line) {
    if (line.find("Urgence") != std::string::npos || line.find("Detection") != std::string::npos) {
        return Palette::kLightRed;
    }
    if (line.find("sorti") != std::string::npos || line.find("libere") != std::string::npos) {
        return Palette::kStatusOk;
    }
    if (line.find("Pietons") != std::string::npos || line.find("pieton") != std::string::npos) {
        return Palette::kPedestrianYellow;
    }
    return Palette::kTextMuted;
}

} // namespace

void Panels::layout(int windowHeight, const app::Snapshot& snap) {
    windowHeight_ = std::max(580, windowHeight);
    selectedBranch_ = ((selectedBranch_ % snap.branchCount) + snap.branchCount) % snap.branchCount;

    frameRect_ = SDL_Rect{kMargin, kMargin, kPanelWidth, windowHeight_ - 2 * kMargin};
    const int pad = 15;
    const int x = frameRect_.x + pad;
    const int w = frameRect_.w - 2 * pad;
    int y = frameRect_.y + 42;

    // Barre d'onglets style Segmented Control (Globale | Journal)
    tabBarRect_ = SDL_Rect{x, y, w, 32};
    const int tabW = (w - 8) / 2;
    tabGlobalBtn_ = {SDL_Rect{x + 3, y + 3, tabW, 26}, "Globale",
                     activeTab_ == Tab::Global, tabGlobalBtn_.hovered, kPillRadius};
    tabJournalBtn_ = {SDL_Rect{x + tabW + 5, y + 3, tabW, 26},
                      "Journal (" + std::to_string(snap.eventLog.size()) + ")",
                      activeTab_ == Tab::Journal, tabJournalBtn_.hovered, kPillRadius};
    y += 44;

    const int gap = 5;
    const int btnW3 = (w - 2 * gap) / 3;

    // Section 1 : Contrôles (sans cadre, aligné sur toute la largeur)
    controlsCard_ = SDL_Rect{x, y, w, 46};
    const int cy = y + 19;
    btnPlayPause_ = {SDL_Rect{x, cy, btnW3, 25}, snap.paused ? "Reprendre" : "Pause",
                     snap.paused, btnPlayPause_.hovered, kPillRadius};
    btnStep_ = {SDL_Rect{x + btnW3 + gap, cy, btnW3, 25}, "Pas (N)", false, btnStep_.hovered, kPillRadius};
    btnReset_ = {SDL_Rect{x + 2 * (btnW3 + gap), cy, btnW3, 25}, "Reset (R)", false, btnReset_.hovered, kPillRadius};
    y += controlsCard_.h + 12;

    // Section 2 : Paramètres & trafic (aéré, séparé par un filet subtil)
    paramsCard_ = SDL_Rect{x, y, w, 186};
    int py = y + 20;
    stepBranches_.layout(x, py, w, 23, "Branches (n)", std::to_string(snap.branchCount));
    py += 27;
    stepCapacity_.layout(x, py, w, 23, "Capacite (K)", std::to_string(snap.arcCapacity));
    py += 27;
    stepSpeed_.layout(x, py, w, 23, "Vitesse", fmtDouble(snap.speedFactor, 2) + "x");
    py += 30;

    togglePolicy_.buttons = {
        {SDL_Rect{x, py, btnW3, 24}, "Libre", snap.policy == app::PolicyType::NoRegulation, false, kPillRadius},
        {SDL_Rect{x + btnW3 + gap, py, btnW3, 24}, "Credits", snap.policy == app::PolicyType::CreditRegulation, false, kPillRadius},
        {SDL_Rect{x + 2 * (btnW3 + gap), py, btnW3, 24}, "Banquier", snap.policy == app::PolicyType::BankerRegulation, false, kPillRadius},
    };
    py += 31;

    btnAddVehicle_ = {SDL_Rect{x, py, btnW3, 23}, "+Veh (V)", false, btnAddVehicle_.hovered, kPillRadius};
    btnAddRandom_ = {SDL_Rect{x + btnW3 + gap, py, btnW3, 23}, "+5 Alea", false, btnAddRandom_.hovered, kPillRadius};
    btnAddPeds_ = {SDL_Rect{x + 2 * (btnW3 + gap), py, btnW3, 23}, "+Pietons", false, btnAddPeds_.hovered, kPillRadius};
    py += 27;

    btnAmbulance_ = {SDL_Rect{x, py, btnW3, 23}, "+Amb (E)", false, btnAmbulance_.hovered, kPillRadius};
    btnFire_ = {SDL_Rect{x + btnW3 + gap, py, btnW3, 23}, "+Pompier", false, btnFire_.hovered, kPillRadius};
    btnPolice_ = {SDL_Rect{x + 2 * (btnW3 + gap), py, btnW3, 23}, "+Police", false, btnPolice_.hovered, kPillRadius};
    y += paramsCard_.h + 12;

    // Section 3 : Scénarios
    scenariosCard_ = SDL_Rect{x, y, w, 46};
    const int sy = y + 19;
    toggleScenario_.buttons = {
        {SDL_Rect{x, sy, btnW3, 24}, "Scen. A (1)", snap.activeScenario == app::ScenarioId::A, false, kPillRadius},
        {SDL_Rect{x + btnW3 + gap, sy, btnW3, 24}, "Scen. B (2)", snap.activeScenario == app::ScenarioId::B, false, kPillRadius},
        {SDL_Rect{x + 2 * (btnW3 + gap), sy, btnW3, 24}, "Scen. C (3)", snap.activeScenario == app::ScenarioId::C, false, kPillRadius},
    };
    y += scenariosCard_.h + 12;

    // Section 4 : Informations (surface vitrée douce sans bordure dure)
    infoCard_ = SDL_Rect{x, y, w, 174};
    y += infoCard_.h + 12;

    // Section 5 : Légende (épurée en bas du panneau)
    legendCard_ = SDL_Rect{x, y, w, std::max(98, frameRect_.y + frameRect_.h - y - pad)};

    // Onglet Journal
    const int jy = tabBarRect_.y + tabBarRect_.h + 12;
    journalCard_ = SDL_Rect{x, jy, w, frameRect_.y + frameRect_.h - jy - pad};
}

void Panels::updateHover(int mouseX, int mouseY) {
    tabGlobalBtn_.updateHover(mouseX, mouseY);
    tabJournalBtn_.updateHover(mouseX, mouseY);
    if (activeTab_ != Tab::Global) return;

    btnPlayPause_.updateHover(mouseX, mouseY);
    btnStep_.updateHover(mouseX, mouseY);
    btnReset_.updateHover(mouseX, mouseY);
    stepBranches_.updateHover(mouseX, mouseY);
    stepCapacity_.updateHover(mouseX, mouseY);
    stepSpeed_.updateHover(mouseX, mouseY);
    togglePolicy_.updateHover(mouseX, mouseY);
    btnAddVehicle_.updateHover(mouseX, mouseY);
    btnAddRandom_.updateHover(mouseX, mouseY);
    btnAddPeds_.updateHover(mouseX, mouseY);
    btnAmbulance_.updateHover(mouseX, mouseY);
    btnFire_.updateHover(mouseX, mouseY);
    btnPolice_.updateHover(mouseX, mouseY);
    toggleScenario_.updateHover(mouseX, mouseY);
}

void Panels::handleScroll(int wheelY, const app::Snapshot& snap) {
    if (activeTab_ != Tab::Journal) return;
    const int maxVisible = std::max(1, (journalCard_.h - 46) / 18);
    const int maxScroll = std::max(0, static_cast<int>(snap.eventLog.size()) - maxVisible);
    journalScrollLines_ = std::clamp(journalScrollLines_ + wheelY, 0, maxScroll);
}

void Panels::draw(SDL_Renderer* sdl, const TextRenderer& text, const app::Snapshot& snap) const {
    // Ombre ambiante douce + fond verre dépoli sombre
    fillRoundedRect(sdl, SDL_Rect{frameRect_.x + 4, frameRect_.y + 10, frameRect_.w, frameRect_.h},
                    kFrameRadius, Palette::kOverlayShadow);
    fillRoundedRect(sdl, frameRect_, kFrameRadius, Palette::kPanelGlass);
    // Reflet supérieur ultra-fin façon verre macOS
    fillRect(sdl, SDL_Rect{frameRect_.x + 16, frameRect_.y + 1, frameRect_.w - 32, 1}, kGlassTopHighlight);
    drawRoundedBorder(sdl, frameRect_, kFrameRadius, kHairlineBorder);

    drawHeader(sdl, text, snap);

    // Barre d'onglets Segmented Control (fond creux, bordure quasi invisible)
    fillRoundedRect(sdl, tabBarRect_, 10.0f, kSubtleRecessed);
    drawRoundedBorder(sdl, tabBarRect_, 10.0f, kHairlineBorder);
    tabGlobalBtn_.draw(sdl, text);
    tabJournalBtn_.draw(sdl, text);

    if (activeTab_ == Tab::Global) {
        drawGlobalTab(sdl, text, snap);
    } else {
        drawJournalTab(sdl, text, snap);
    }
}

void Panels::drawHeader(SDL_Renderer* sdl, const TextRenderer& text, const app::Snapshot& snap) const {
    const int hx = frameRect_.x + 16;
    const int hy = frameRect_.y + 14;
    const Color statusDot = snap.deadlockDetected
                                ? Palette::kStatusKo
                                : (snap.paused ? Palette::kLightOrange : Palette::kStatusOk);

    // Pastilles macOS minimalistes
    fillRoundedRect(sdl, SDL_Rect{hx, hy + 3, 9, 9}, 4.5f, Palette::kLightRed);
    fillRoundedRect(sdl, SDL_Rect{hx + 15, hy + 3, 9, 9}, 4.5f, Palette::kLightOrange);
    fillRoundedRect(sdl, SDL_Rect{hx + 30, hy + 3, 9, 9}, 4.5f, statusDot);

    text.drawText("Rond-point", hx + 50, hy, Palette::kTextPrimary, TextRenderer::Size::Regular);

    // Pilule horloge alignée à droite
    const SDL_Rect clockPill{frameRect_.x + frameRect_.w - 76, hy - 2, 61, 20};
    fillRoundedRect(sdl, clockPill, 10.0f, kPillNeutralBg);
    text.drawCenteredText(fmtDouble(snap.timeSeconds, 1) + " s", clockPill,
                          Palette::kTextMuted, TextRenderer::Size::Small);
}

void Panels::drawGlobalTab(SDL_Renderer* sdl, const TextRenderer& text, const app::Snapshot& snap) const {
    // Section 1 : Contrôles (sans cadre)
    drawSectionHeader(text, controlsCard_.x, controlsCard_.y, "Controles");
    btnPlayPause_.draw(sdl, text);
    btnStep_.draw(sdl, text);
    btnReset_.draw(sdl, text);

    drawHairline(sdl, controlsCard_.x, controlsCard_.y + controlsCard_.h + 6, controlsCard_.w);

    // Section 2 : Paramètres & trafic (sans cadre)
    drawSectionHeader(text, paramsCard_.x, paramsCard_.y, "Parametres & trafic");
    stepBranches_.draw(sdl, text);
    stepCapacity_.draw(sdl, text);
    stepSpeed_.draw(sdl, text);
    togglePolicy_.draw(sdl, text);
    btnAddVehicle_.draw(sdl, text);
    btnAddRandom_.draw(sdl, text);
    btnAddPeds_.draw(sdl, text);
    btnAmbulance_.draw(sdl, text);
    btnFire_.draw(sdl, text);
    btnPolice_.draw(sdl, text);

    drawHairline(sdl, paramsCard_.x, paramsCard_.y + paramsCard_.h + 6, paramsCard_.w);

    // Section 3 : Scénarios (sans cadre)
    drawSectionHeader(text, scenariosCard_.x, scenariosCard_.y, "Scenarios");
    toggleScenario_.draw(sdl, text);

    // Section 4 : Informations (surface vitrée douce, pas de bordure dure)
    drawSoftSurface(sdl, infoCard_, text, "Informations", false);
    const int sx = infoCard_.x + 12;
    const int innerW = infoCard_.w - 24;
    int sy = infoCard_.y + 26;

    // Occupation + barre de progression fine
    text.drawText("Anneau : " + std::to_string(snap.totalRingOccupancy) + " / " +
                      std::to_string(snap.ringLimit) + "   |   Sortis : " + std::to_string(snap.exitedCount),
                  sx, sy, Palette::kTextPrimary, TextRenderer::Size::Small);
    sy += 17;

    const SDL_Rect occTrack{sx, sy, innerW, 4};
    fillRoundedRect(sdl, occTrack, 2.0f, kTrackEmpty);
    if (snap.ringLimit > 0 && snap.totalRingOccupancy > 0) {
        const float ratio = std::clamp(
            static_cast<float>(snap.totalRingOccupancy) / static_cast<float>(snap.ringLimit),
            0.0f, 1.0f);
        const int fillW = std::max(4, static_cast<int>(innerW * ratio));
        const Color occColor = snap.deadlockDetected
                                   ? Palette::kStatusKo
                                   : (ratio > 0.8f ? Palette::kLightOrange : Palette::kStatusOk);
        fillRoundedRect(sdl, SDL_Rect{sx, sy, fillW, 4}, 2.0f, occColor);
    }
    sy += 10;

    text.drawText("Credits :", sx, sy, Palette::kTextMuted, TextRenderer::Size::Small);
    drawCreditPills(sdl, sx + 58, sy + 1, snap);
    sy += 21;

    // 5 badges d'invariants répartis proprement sur toute la largeur interne
    const int badgeGap = 5;
    const int badgeW = (innerW - 4 * badgeGap) / 5;
    const int badgeH = 19;
    drawBadge(sdl, text, SDL_Rect{sx + 0 * (badgeW + badgeGap), sy, badgeW, badgeH},
              "I1", snap.invariants.i1Ok);
    drawBadge(sdl, text, SDL_Rect{sx + 1 * (badgeW + badgeGap), sy, badgeW, badgeH},
              "I2", !snap.invariants.i2Applicable || snap.invariants.i2Ok);
    drawBadge(sdl, text, SDL_Rect{sx + 2 * (badgeW + badgeGap), sy, badgeW, badgeH},
              "Th1", !snap.invariants.i2Applicable || snap.invariants.th1Ok);
    drawBadge(sdl, text, SDL_Rect{sx + 3 * (badgeW + badgeGap), sy, badgeW, badgeH},
              "I3", snap.invariants.i3Ok);
    drawBadge(sdl, text, SDL_Rect{sx + 4 * (badgeW + badgeGap), sy, badgeW, badgeH},
              "S3", snap.invariants.s3Ok);
    sy += 25;

    // États Interblocage & Banquier avec pastilles lumineuses
    const Color dlColor = snap.deadlockDetected ? Palette::kStatusKo : Palette::kStatusOk;
    drawStatusDot(sdl, sx, sy + 4, dlColor);
    text.drawText(snap.deadlockDetected ? "Interblocage : OUI" : "Interblocage : NON",
                  sx + 11, sy, dlColor, TextRenderer::Size::Small);

    const int col2X = sx + innerW / 2 + 6;
    const Color bkColor = snap.bankerSafe ? Palette::kStatusOk : Palette::kOutlineNoCredit;
    drawStatusDot(sdl, col2X, sy + 4, bkColor);
    text.drawText(snap.bankerSafe ? "Banquier : SUR" : "Banquier : NON SUR",
                  col2X + 11, sy, bkColor, TextRenderer::Size::Small);
    sy += 19;

    if (snap.deadlockDetected && !snap.deadlockCycleVehicleIds.empty()) {
        std::string cyc = "Circuit : ";
        for (std::size_t i = 0; i < snap.deadlockCycleVehicleIds.size(); ++i) {
            if (i > 0) cyc += "->";
            cyc += "V" + std::to_string(snap.deadlockCycleVehicleIds[i]);
        }
        text.drawText(cyc, sx, sy, Palette::kStatusKo, TextRenderer::Size::Small);
    } else {
        text.drawText("Debit : " + fmtDouble(snap.throughputPerHour, 0) + " veh/h",
                      sx, sy, Palette::kTextPrimary, TextRenderer::Size::Small);
    }
    sy += 17;
    text.drawText("Attente moy : " + fmtDouble(snap.averageWaitSeconds, 2) + " s  |  max : " +
                      fmtDouble(snap.maxWaitSeconds, 2) + " s",
                  sx, sy, Palette::kTextMuted, TextRenderer::Size::Small);
    sy += 16;
    text.drawText("Attente pietons max : " + fmtDouble(snap.maxPedWaitSeconds, 2) + " s (<= 51 s)",
                  sx, sy, Palette::kTextMuted, TextRenderer::Size::Small);

    // Section 5 : Légende (épurée, sans boîte autour)
    drawSectionHeader(text, legendCard_.x, legendCard_.y, "Legende");
    const int lx = legendCard_.x;
    const int colW = legendCard_.w / 3;
    int ly = legendCard_.y + 20;

    auto drawSwatch = [&](int ox, int oy, Color fill, Color border, const std::string& lbl) {
        fillRoundedRect(sdl, SDL_Rect{ox, oy + 1, 10, 10}, 5.0f, border);
        fillRoundedRect(sdl, SDL_Rect{ox + 2, oy + 3, 6, 6}, 3.0f, fill);
        text.drawText(lbl, ox + 15, oy - 1, Palette::kTextMuted, TextRenderer::Size::Small);
    };

    drawSwatch(lx, ly, Palette::kVehicleNormal, Palette::kVehicleNormal, "Normal");
    drawSwatch(lx + colW, ly, Palette::kVehicleEmergency, Palette::kTrimAmbulance, "Ambulance");
    drawSwatch(lx + 2 * colW, ly, Palette::kVehicleEmergency, Palette::kTrimPolice, "Police");
    ly += 17;
    drawSwatch(lx, ly, Palette::kVehicleEmergency, Palette::kTrimFire, "Pompier");
    drawSwatch(lx + colW, ly, Palette::kVehicleNormal, Palette::kOutlineNoCredit, "Refus credit");
    drawSwatch(lx + 2 * colW, ly, Palette::kVehicleNormal, Palette::kOutlineWaiting, "Attente");
    ly += 17;
    drawSwatch(lx, ly, Palette::kPedestrianYellow, Palette::kPedestrianYellow, "Pietons");
    drawSwatch(lx + colW, ly, Palette::kCrosswalkPedGreen, Palette::kCrosswalkPedGreen, "Passage occ.");
    drawSwatch(lx + 2 * colW, ly, Palette::kDeadlockPulseBright, Palette::kDeadlockPulseDark, "Blocage");
    ly += 17;
    drawSwatch(lx, ly, Palette::kInhibitedRed, Palette::kInhibitedRed, "Entree inhibee (U_j)");
    ly += 18;
    text.drawText("Espace Pause | [/] n | V Veh | E Urg | 1/2/3 Scen.",
                  lx, ly, Palette::kTextSection, TextRenderer::Size::Small);
}

void Panels::drawJournalTab(SDL_Renderer* sdl, const TextRenderer& text, const app::Snapshot& snap) const {
    drawSoftSurface(sdl, journalCard_, text, "Journal d'evenements horodate", false);
    drawHairline(sdl, journalCard_.x + 12, journalCard_.y + 26, journalCard_.w - 24);

    const int maxLines = std::max(1, (journalCard_.h - 52) / 18);
    const int total = static_cast<int>(snap.eventLog.size());
    const int endIdx = std::max(0, total - journalScrollLines_);
    const int startIdx = std::max(0, endIdx - maxLines);

    int gy = journalCard_.y + 33;
    if (total == 0) {
        text.drawText("Aucun evenement enregistre.",
                      journalCard_.x + 12, gy, Palette::kTextMuted, TextRenderer::Size::Small);
        return;
    }

    for (int i = startIdx; i < endIdx; ++i) {
        const auto& line = snap.eventLog[static_cast<std::size_t>(i)];
        text.drawText(line, journalCard_.x + 12, gy, logLineColor(line), TextRenderer::Size::Small);
        gy += 18;
    }

    // Barre de défilement minimaliste à droite si le journal dépasse la hauteur
    if (total > maxLines) {
        const int trackX = journalCard_.x + journalCard_.w - 6;
        const int trackY = journalCard_.y + 33;
        const int trackH = journalCard_.h - 56;
        fillRoundedRect(sdl, SDL_Rect{trackX, trackY, 3, trackH}, 1.5f, kTrackEmpty);

        const float visibleRatio = static_cast<float>(maxLines) / static_cast<float>(total);
        const int thumbH = std::max(18, static_cast<int>(trackH * visibleRatio));
        const int maxScroll = total - maxLines;
        const float scrollRatio = maxScroll > 0
                                      ? 1.0f - (static_cast<float>(journalScrollLines_) / static_cast<float>(maxScroll))
                                      : 1.0f;
        const int thumbY = trackY + static_cast<int>((trackH - thumbH) * scrollRatio);
        fillRoundedRect(sdl, SDL_Rect{trackX, thumbY, 3, thumbH}, 1.5f, Color{255, 255, 255, 70});

        text.drawText("Molette pour defiler (" + std::to_string(startIdx + 1) + "-" +
                          std::to_string(endIdx) + " / " + std::to_string(total) + ")",
                      journalCard_.x + 12, journalCard_.y + journalCard_.h - 19,
                      Palette::kTextSection, TextRenderer::Size::Small);
    }
}

std::optional<app::Command> Panels::handleClick(int mouseX, int mouseY, const app::Snapshot& snap) {
    if (tabGlobalBtn_.contains(mouseX, mouseY)) {
        activeTab_ = Tab::Global;
        return std::nullopt;
    }
    if (tabJournalBtn_.contains(mouseX, mouseY)) {
        activeTab_ = Tab::Journal;
        journalScrollLines_ = 0;
        return std::nullopt;
    }
    if (activeTab_ != Tab::Global) {
        return std::nullopt;
    }

    if (btnPlayPause_.contains(mouseX, mouseY)) {
        return snap.paused ? app::Command{app::Resume{}} : app::Command{app::Pause{}};
    }
    if (btnStep_.contains(mouseX, mouseY)) return app::Step{};
    if (btnReset_.contains(mouseX, mouseY)) return app::Reset{};

    if (stepBranches_.minusBtn.contains(mouseX, mouseY)) {
        return app::SetBranchCount{std::max(3, snap.branchCount - 1)};
    }
    if (stepBranches_.plusBtn.contains(mouseX, mouseY)) {
        return app::SetBranchCount{std::min(12, snap.branchCount + 1)};
    }
    if (stepCapacity_.minusBtn.contains(mouseX, mouseY)) {
        return app::SetCapacity{std::max(1, snap.arcCapacity - 1)};
    }
    if (stepCapacity_.plusBtn.contains(mouseX, mouseY)) {
        return app::SetCapacity{std::min(4, snap.arcCapacity + 1)};
    }
    if (stepSpeed_.minusBtn.contains(mouseX, mouseY)) {
        return app::SetSpeed{snap.speedFactor * 0.5};
    }
    if (stepSpeed_.plusBtn.contains(mouseX, mouseY)) {
        return app::SetSpeed{snap.speedFactor * 2.0};
    }

    if (togglePolicy_.buttons[0].contains(mouseX, mouseY)) return app::SetPolicy{app::PolicyType::NoRegulation};
    if (togglePolicy_.buttons[1].contains(mouseX, mouseY)) return app::SetPolicy{app::PolicyType::CreditRegulation};
    if (togglePolicy_.buttons[2].contains(mouseX, mouseY)) return app::SetPolicy{app::PolicyType::BankerRegulation};

    if (toggleScenario_.buttons[0].contains(mouseX, mouseY)) return app::LoadScenario{app::ScenarioId::A};
    if (toggleScenario_.buttons[1].contains(mouseX, mouseY)) return app::LoadScenario{app::ScenarioId::B};
    if (toggleScenario_.buttons[2].contains(mouseX, mouseY)) return app::LoadScenario{app::ScenarioId::C};

    if (btnAddVehicle_.contains(mouseX, mouseY)) return app::AddRandomVehicles{1};
    if (btnAddRandom_.contains(mouseX, mouseY)) return app::AddRandomVehicles{5};
    if (btnAddPeds_.contains(mouseX, mouseY)) {
        const int br = selectedBranch_;
        selectedBranch_ = (selectedBranch_ + 1) % snap.branchCount;
        return app::AddPedestrians{br, 2};
    }
    if (btnAmbulance_.contains(mouseX, mouseY)) {
        return app::SpawnEmergency{0, snap.branchCount / 2, app::EmergencyType::Ambulance};
    }
    if (btnFire_.contains(mouseX, mouseY)) {
        return app::SpawnEmergency{0, snap.branchCount / 2, app::EmergencyType::Fire};
    }
    if (btnPolice_.contains(mouseX, mouseY)) {
        return app::SpawnEmergency{0, snap.branchCount / 2, app::EmergencyType::Police};
    }
    return std::nullopt;
}

} // namespace ui