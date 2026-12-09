#include "Application.hpp"

#include "Commands.hpp"
#include "Panels.hpp"
#include "Renderer.hpp"
#include "RoundaboutLayout.hpp"
#include "SimulationController.hpp"
#include "SimulationRepository.hpp"
#include "Widgets.hpp"

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <optional>
#include <vector>

namespace ui {

namespace {

constexpr int kInitialWindowWidth = 1440;
constexpr int kInitialWindowHeight = 900;

TTF_Font* openFirstAvailableFont(int ptSize) {
    const std::vector<const char*> candidates = {
        "assets/fonts/LiberationSans-Regular.ttf",
        "../assets/fonts/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/freefont/FreeSans.ttf"
    };
    for (const char* path : candidates) {
        if (TTF_Font* f = TTF_OpenFont(path, ptSize)) {
            return f;
        }
    }
    return nullptr;
}

std::optional<app::Command> commandFromKey(SDL_Keycode key, const app::Snapshot& snap) {
    switch (key) {
        case SDLK_SPACE:
            return snap.paused ? app::Command{app::Resume{}} : app::Command{app::Pause{}};
        case SDLK_n:
            return app::Step{};
        case SDLK_PLUS:
        case SDLK_EQUALS:
        case SDLK_KP_PLUS:
            return app::SetSpeed{snap.speedFactor * 2.0};
        case SDLK_MINUS:
        case SDLK_KP_MINUS:
            return app::SetSpeed{snap.speedFactor * 0.5};
        case SDLK_LEFTBRACKET:
            return app::SetBranchCount{std::max(3, snap.branchCount - 1)};
        case SDLK_RIGHTBRACKET:
            return app::SetBranchCount{std::min(12, snap.branchCount + 1)};
        case SDLK_v:
            return app::AddRandomVehicles{1};
        case SDLK_e:
            return app::SpawnEmergency{0, snap.branchCount / 2, app::EmergencyType::Ambulance};
        case SDLK_1:
            return app::LoadScenario{app::ScenarioId::A};
        case SDLK_2:
            return app::LoadScenario{app::ScenarioId::B};
        case SDLK_3:
            return app::LoadScenario{app::ScenarioId::C};
        case SDLK_r:
            return app::Reset{};
        default:
            return std::nullopt;
    }
}

} // namespace

Application::Application(app::SimulationController& controller,
                         const app::SimulationRepository& repository)
    : controller_(controller), repository_(repository) {}

int Application::run() {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::cerr << "Erreur SDL_Init : " << SDL_GetError() << "\n";
        return 1;
    }
    if (TTF_Init() != 0) {
        std::cerr << "Erreur TTF_Init : " << TTF_GetError() << "\n";
        SDL_Quit();
        return 1;
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    SDL_Window* window = SDL_CreateWindow(
        "Simulateur rond-point a n branches",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        kInitialWindowWidth, kInitialWindowHeight,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (!window) {
        std::cerr << "Erreur SDL_CreateWindow : " << SDL_GetError() << "\n";
        TTF_Quit();
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* sdlRenderer = SDL_CreateRenderer(
        window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!sdlRenderer) {
        sdlRenderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }

    TTF_Font* fontSmall = openFirstAvailableFont(12);
    TTF_Font* fontRegular = openFirstAvailableFont(13);
    TTF_Font* fontTitle = openFirstAvailableFont(15);

    {
        const TextRenderer text(sdlRenderer, fontSmall, fontRegular, fontTitle);
        RoundaboutLayout layout;
        Renderer sceneRenderer;
        Panels panels;

        bool running = true;
        std::uint64_t lastTicks = SDL_GetTicks64();
        double animClock = 0.0;

        while (running) {
            const std::uint64_t nowTicks = SDL_GetTicks64();
            const double realDt = static_cast<double>(nowTicks - lastTicks) / 1000.0;
            lastTicks = nowTicks;
            animClock += realDt;

            int winW = kInitialWindowWidth;
            int winH = kInitialWindowHeight;
            SDL_GetWindowSize(window, &winW, &winH);
            panels.layout(winH, repository_.latest());

            SDL_Event ev;
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_QUIT) {
                    running = false;
                } else if (ev.type == SDL_MOUSEMOTION) {
                    panels.updateHover(ev.motion.x, ev.motion.y);
                } else if (ev.type == SDL_MOUSEWHEEL) {
                    panels.handleScroll(ev.wheel.y, repository_.latest());
                } else if (ev.type == SDL_KEYDOWN) {
                    if (ev.key.keysym.sym == SDLK_ESCAPE) {
                        running = false;
                    } else if (const auto cmd = commandFromKey(ev.key.keysym.sym, repository_.latest())) {
                        controller_.handle(*cmd);
                    }
                } else if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
                    if (const auto cmd = panels.handleClick(ev.button.x, ev.button.y, repository_.latest())) {
                        controller_.handle(*cmd);
                    }
                }
            }

            controller_.update(realDt);
            const auto& snap = repository_.latest();
            layout.compute(snap.branchCount, static_cast<float>(winW), static_cast<float>(winH),
                           static_cast<float>(panels.reservedLeftWidth()));
            panels.layout(winH, snap);

            setDrawColor(sdlRenderer, Palette::kGrass);
            SDL_RenderClear(sdlRenderer);
            sceneRenderer.renderScene(sdlRenderer, text, layout, snap, animClock, realDt);
            panels.draw(sdlRenderer, text, snap);
            SDL_RenderPresent(sdlRenderer);
        }
    }

    if (fontSmall) TTF_CloseFont(fontSmall);
    if (fontRegular) TTF_CloseFont(fontRegular);
    if (fontTitle) TTF_CloseFont(fontTitle);
    if (sdlRenderer) SDL_DestroyRenderer(sdlRenderer);
    SDL_DestroyWindow(window);
    TTF_Quit();
    SDL_Quit();
    return 0;
}

} // namespace ui
