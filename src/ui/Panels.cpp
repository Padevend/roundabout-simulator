#include "Panels.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>

namespace ui {

namespace {

std::string fmtDouble(double val, int precision = 1) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(precision) << val;
    return oss.str();
}

void drawBadge(SDL_Renderer* sdl,
               const TextRenderer& text,
               int x,
               int y,
               const std::string& label,
               bool ok) {
    const SDL_Rect r{x, y, 66, 20};
    fillRect(sdl, r, ok ? Palette::kStatusOk : Palette::kStatusKo);
    text.drawCenteredText(label + (ok ? " OK" : " KO"), r, Palette::kPanelBg, true);
}

void drawCreditPills(SDL_Renderer* sdl,
                     int x,
                     int y,
                     const app::Snapshot& snap) {
    int cx = x;
    for (int i = 0; i < snap.maxNormalCredits; ++i) {
        const Color c = (i < snap.normalCreditsRemaining)
                            ? Palette::kCreditNormal
                            : Palette::kCreditEmpty;
        fillRect(sdl, SDL_Rect{cx, y, 12, 12}, c);
        drawRect(sdl, SDL_Rect{cx, y, 12, 12}, Palette::kBorder);
        cx += 16;
    }
    cx += 6;
    for (int i = 0; i < snap.maxEmergencyCredits; ++i) {
        const Color c = (i < snap.emergencyCreditsRemaining)
                            ? Palette::kCreditReserved
                            : Palette::kCreditEmpty;
        fillRect(sdl, SDL_Rect{cx, y, 12, 12}, c);
        drawRect(sdl, SDL_Rect{cx, y, 12, 12}, Palette::kBorder);
        cx += 16;
    }
}

} // namespace

void Panels::layout(int panelX, int panelWidth, int windowHeight, const app::Snapshot& snap) {
    panelX_ = panelX;
    panelWidth_ = panelWidth;
    windowHeight_ = windowHeight;
    selectedBranch_ = ((selectedBranch_ % snap.branchCount) + snap.branchCount) % snap.branchCount;

    const int pad = 12;
    const int x = panelX_ + pad;
    const int w = panelWidth_ - 2 * pad;
    int y = 12;

    const int thirdW = (w - 8) / 3;
    btnPlayPause_ = {SDL_Rect{x, y, thirdW, 26}, snap.paused ? "Reprendre" : "Pause", snap.paused};
    btnStep_ = {SDL_Rect{x + thirdW + 4, y, thirdW, 26}, "Pas (N)", false};
    btnReset_ = {SDL_Rect{x + 2 * (thirdW + 4), y, thirdW, 26}, "Reset (R)", false};
    y += 32;

    stepBranches_.layout(x, y, w, 24, "Branches n", std::to_string(snap.branchCount));
    y += 28;
    stepCapacity_.layout(x, y, w, 24, "Capacite K", std::to_string(snap.arcCapacity));
    y += 28;
    stepSpeed_.layout(x, y, w, 24, "Vitesse", fmtDouble(snap.speedFactor, 2) + "x");
    y += 30;

    togglePolicy_.buttons = {
        {SDL_Rect{x, y, thirdW, 24}, "Libre", snap.policy == app::PolicyType::NoRegulation},
        {SDL_Rect{x + thirdW + 4, y, thirdW, 24}, "Credits", snap.policy == app::PolicyType::CreditRegulation},
        {SDL_Rect{x + 2 * (thirdW + 4), y, thirdW, 24}, "Banquier", snap.policy == app::PolicyType::BankerRegulation},
    };
    y += 28;

    toggleScenario_.buttons = {
        {SDL_Rect{x, y, thirdW, 24}, "Scen. A (1)", snap.activeScenario == app::ScenarioId::A},
        {SDL_Rect{x + thirdW + 4, y, thirdW, 24}, "Scen. B (2)", snap.activeScenario == app::ScenarioId::B},
        {SDL_Rect{x + 2 * (thirdW + 4), y, thirdW, 24}, "Scen. C (3)", snap.activeScenario == app::ScenarioId::C},
    };
    y += 30;

    btnAddVehicle_ = {SDL_Rect{x, y, thirdW, 24}, "+Veh (V)", false};
    btnAddRandom_ = {SDL_Rect{x + thirdW + 4, y, thirdW, 24}, "+5 Alea", false};
    btnAddPeds_ = {SDL_Rect{x + 2 * (thirdW + 4), y, thirdW, 24}, "+Pietons", false};
    y += 28;

    btnAmbulance_ = {SDL_Rect{x, y, thirdW, 24}, "+Amb (E)", false};
    btnFire_ = {SDL_Rect{x + thirdW + 4, y, thirdW, 24}, "+Pompier", false};
    btnPolice_ = {SDL_Rect{x + 2 * (thirdW + 4), y, thirdW, 24}, "+Police", false};
    y += 32;

    statusCard_ = SDL_Rect{x, y, w, 176};
    y += 184;
    legendCard_ = SDL_Rect{x, y, w, 136};
    y += 144;
    logCard_ = SDL_Rect{x, y, w, std::max(80, windowHeight_ - y - 10)};
}

void Panels::draw(SDL_Renderer* sdl, const TextRenderer& text, const app::Snapshot& snap) const {
    fillRect(sdl, SDL_Rect{panelX_, 0, panelWidth_, windowHeight_}, Palette::kPanelBg);
    drawRect(sdl, SDL_Rect{panelX_, 0, panelWidth_, windowHeight_}, Palette::kBorder);

    btnPlayPause_.draw(sdl, text);
    btnStep_.draw(sdl, text);
    btnReset_.draw(sdl, text);
    stepBranches_.draw(sdl, text);
    stepCapacity_.draw(sdl, text);
    stepSpeed_.draw(sdl, text);
    togglePolicy_.draw(sdl, text);
    toggleScenario_.draw(sdl, text);
    btnAddVehicle_.draw(sdl, text);
    btnAddRandom_.draw(sdl, text);
    btnAddPeds_.draw(sdl, text);
    btnAmbulance_.draw(sdl, text);
    btnFire_.draw(sdl, text);
    btnPolice_.draw(sdl, text);

    // Carte d'état, invariants, interblocage, banquier et métriques
    fillRect(sdl, statusCard_, Palette::kCardBg);
    drawRect(sdl, statusCard_, Palette::kBorder);
    int sy = statusCard_.y + 8;
    const int sx = statusCard_.x + 10;

    text.drawText("t = " + fmtDouble(snap.timeSeconds, 2) + " s | Anneau : " +
                  std::to_string(snap.totalRingOccupancy) + " / " + std::to_string(snap.ringLimit),
                  sx, sy, Palette::kTextPrimary, true);
    sy += 20;

    text.drawText("Credits :", sx, sy, Palette::kTextMuted, true);
    drawCreditPills(sdl, sx + 68, sy + 2, snap);
    sy += 22;

    drawBadge(sdl, text, sx, sy, "I1", snap.invariants.i1Ok);
    drawBadge(sdl, text, sx + 72, sy, "I2", !snap.invariants.i2Applicable || snap.invariants.i2Ok);
    drawBadge(sdl, text, sx + 144, sy, "Th1", !snap.invariants.i2Applicable || snap.invariants.th1Ok);
    drawBadge(sdl, text, sx + 216, sy, "I3", snap.invariants.i3Ok);
    drawBadge(sdl, text, sx + 288, sy, "S3", snap.invariants.s3Ok);
    sy += 26;

    const std::string dlStr = snap.deadlockDetected ? "INTERBLOCAGE : OUI" : "Interblocage : NON";
    text.drawText(dlStr, sx, sy,
                  snap.deadlockDetected ? Palette::kStatusKo : Palette::kStatusOk, true);
    text.drawText(snap.bankerSafe ? "Banquier : SUR" : "Banquier : NON SUR",
                  sx + 185, sy,
                  snap.bankerSafe ? Palette::kStatusOk : Palette::kOutlineNoCredit, true);
    sy += 20;

    if (snap.deadlockDetected && !snap.deadlockCycleVehicleIds.empty()) {
        std::string cyc = "Circuit : ";
        for (std::size_t i = 0; i < snap.deadlockCycleVehicleIds.size(); ++i) {
            if (i > 0) cyc += "->";
            cyc += "V" + std::to_string(snap.deadlockCycleVehicleIds[i]);
        }
        text.drawText(cyc, sx, sy, Palette::kStatusKo, true);
    } else {
        text.drawText("Sortis : " + std::to_string(snap.exitedCount) +
                      " | Debit : " + fmtDouble(snap.throughputPerHour, 0) + " veh/h",
                      sx, sy, Palette::kTextPrimary, true);
    }
    sy += 20;

    text.drawText("Att. moy : " + fmtDouble(snap.averageWaitSeconds, 2) + " s | max : " +
                  fmtDouble(snap.maxWaitSeconds, 2) + " s",
                  sx, sy, Palette::kTextMuted, true);
    sy += 18;
    text.drawText("Att. pietons max : " + fmtDouble(snap.maxPedWaitSeconds, 2) + " s (<= 51 s)",
                  sx, sy, Palette::kTextMuted, true);

    // Carte légende visuelle
    fillRect(sdl, legendCard_, Palette::kCardBg);
    drawRect(sdl, legendCard_, Palette::kBorder);
    int ly = legendCard_.y + 8;
    const int lx = legendCard_.x + 10;
    text.drawText("Legende :", lx, ly, Palette::kTextPrimary, true);
    ly += 18;

    auto drawSwatch = [&](int ox, int oy, Color fill, Color border, const std::string& lbl) {
        fillRect(sdl, SDL_Rect{ox, oy, 12, 10}, border);
        fillRect(sdl, SDL_Rect{ox + 2, oy + 2, 8, 6}, fill);
        text.drawText(lbl, ox + 17, oy - 2, Palette::kTextMuted, true);
    };
    drawSwatch(lx, ly, Palette::kVehicleNormal, Palette::kVehicleNormal, "Normal");
    drawSwatch(lx + 110, ly, Palette::kVehicleEmergency, Palette::kTrimAmbulance, "Ambulance");
    drawSwatch(lx + 230, ly, Palette::kVehicleEmergency, Palette::kTrimPolice, "Police");
    ly += 18;
    drawSwatch(lx, ly, Palette::kVehicleEmergency, Palette::kTrimFire, "Pompier");
    drawSwatch(lx + 110, ly, Palette::kVehicleNormal, Palette::kOutlineNoCredit, "Refus credit");
    drawSwatch(lx + 230, ly, Palette::kVehicleNormal, Palette::kOutlineWaiting, "Attente");
    ly += 18;
    drawSwatch(lx, ly, Palette::kPedestrianYellow, Palette::kPedestrianYellow, "Pietons");
    drawSwatch(lx + 110, ly, Palette::kCrosswalkPedGreen, Palette::kCrosswalkPedGreen, "Passage occ.");
    drawSwatch(lx + 230, ly, Palette::kDeadlockPulseBright, Palette::kDeadlockPulseDark, "Blocage");
    ly += 18;
    drawSwatch(lx, ly, Palette::kInhibitedRed, Palette::kInhibitedRed, "Entree inhibee (U_j)");
    ly += 20;
    text.drawText("Raccourcis : Espace Pause | [/] n | V Veh | E Urg | 1/2/3 Scen.",
                  lx, ly, Palette::kTextMuted, true);

    // Journal d'événements horodatés
    fillRect(sdl, logCard_, Palette::kCardBg);
    drawRect(sdl, logCard_, Palette::kBorder);
    int gy = logCard_.y + 8;
    text.drawText("Journal :", logCard_.x + 10, gy, Palette::kTextPrimary, true);
    gy += 18;
    const int maxLines = std::max(1, (logCard_.h - 30) / 16);
    const std::size_t total = snap.eventLog.size();
    const std::size_t start = (total > static_cast<std::size_t>(maxLines))
                                  ? (total - static_cast<std::size_t>(maxLines))
                                  : 0;
    for (std::size_t i = start; i < total; ++i) {
        text.drawText(snap.eventLog[i], logCard_.x + 10, gy, Palette::kTextMuted, true);
        gy += 16;
    }
}

std::optional<app::Command> Panels::handleClick(int mouseX, int mouseY, const app::Snapshot& snap) {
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
