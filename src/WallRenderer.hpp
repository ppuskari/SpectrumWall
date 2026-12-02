#pragma once
#include "SpectrumAnalyzer.hpp"
#include "Retro3D.hpp"
#include "RetroAssets.hpp"
#include "FireHeat.hpp"
#include "FireAccents.hpp"
#include "SnowField.hpp"
#include <filesystem>
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <deque>
#include <cstdint>
#include <vector>

namespace spectrum {
enum class ScreenRole { Center, Left, Right, Waterfall };
enum class SpectrumStyle { Led = 0, Lines = 1, Hybrid = 2, Fire = 3, Snow = 4 };
inline const char* spectrumStyleName(SpectrumStyle style) {
    switch (style) {
    case SpectrumStyle::Led: return "LED";
    case SpectrumStyle::Lines: return "FLUID LINES";
    case SpectrumStyle::Hybrid: return "HYBRID";
    case SpectrumStyle::Fire: return "FIRE";
    case SpectrumStyle::Snow: return "SNOW";
    }
    return "LED";
}

struct AudioSpark {
    float x=0.0f, y=0.0f; // normalized viewport coordinates
    float vx=0.0f, vy=0.0f; // normalized units per second
    float age=0.0f, life=1.0f, size=3.0f, heat=0.5f, frequency=0.5f;
    bool right=false;
};

struct FireLayer {
    FireHeatField cpu{};
    FirePeakTracker accents{};
    SDL_Texture* texture = nullptr;
};

struct ScreenWindow {
    ScreenRole role = ScreenRole::Center;
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Rect bounds{};
    SDL_Texture* glowTarget = nullptr;
    int glowWidth = 0;
    int glowHeight = 0;
    bool glowUnsupported = false;
    std::vector<AudioSpark> sparks{};
    FireLayer leftFire{}, rightFire{};
    SnowField snow{};
    bool snowInitialized=false;
    float sparkBudget=0.0f;
    std::uint32_t sparkRandomState=0x19d04b7du;
};

class WallRenderer {
public:
    WallRenderer() = default;
    ~WallRenderer();
    WallRenderer(const WallRenderer&) = delete;
    WallRenderer& operator=(const WallRenderer&) = delete;
    bool initialize(bool enableFourth, bool windowed);
    void draw(const VisualState& state, int palette, float dt,
              SmoothingMode smoothing = SmoothingMode::Balanced);
    void cycleGlow() { glowMode_ = (glowMode_ + 1) % 3; }
    int glowMode() const { return glowMode_; }
    void setGlowMode(int mode) { glowMode_ = std::clamp(mode, 0, 2); }
    void toggleTrails() { trailsEnabled_ = !trailsEnabled_; }
    bool trailsEnabled() const { return trailsEnabled_; }
    void setTrails(bool enabled) { trailsEnabled_ = enabled; }
    void toggleReflections() { reflectionsEnabled_ = !reflectionsEnabled_; }
    bool reflectionsEnabled() const { return reflectionsEnabled_; }
    void setReflections(bool enabled) { reflectionsEnabled_ = enabled; }
    void toggleParticles() { particlesEnabled_ = !particlesEnabled_; }
    void cycleSpectrumStyle() {
        spectrumStyle_ = static_cast<SpectrumStyle>(
            (static_cast<int>(spectrumStyle_) + 1) % 5);
    }
    void setSpectrumStyle(SpectrumStyle style) { spectrumStyle_ = style; }
    SpectrumStyle spectrumStyle() const { return spectrumStyle_; }
    void cycleSnowDensity() { snowDensity_=(snowDensity_+1)%3; }
    void setSnowDensity(int value) { snowDensity_=std::clamp(value,0,2); }
    int snowDensity() const { return snowDensity_; }
    void cycleFirePalette() { firePalette_=(firePalette_+1)%3; }
    void setFirePalette(int value) { firePalette_=std::clamp(value,0,2); }
    int firePalette() const { return firePalette_; }
    void cycleFirePeaks() { firePeaks_=(firePeaks_+1)%3; }
    void setFirePeaks(int value) { firePeaks_=std::clamp(value,0,2); }
    int firePeaks() const { return firePeaks_; }
    void toggleFireLines() { fireLines_=!fireLines_; }
    void setFireLines(bool value) { fireLines_=value; }
    bool fireLines() const { return fireLines_; }
    void toggleFireMeters() { fireMeters_=!fireMeters_; }
    void setFireMeters(bool value) { fireMeters_=value; }
    bool fireMeters() const { return fireMeters_; }
    void cycleFireSpeed() { fireSpeed_=(fireSpeed_+1)%3; }
    void setFireSpeed(int value) { fireSpeed_=std::clamp(value,0,2); }
    int fireSpeed() const { return fireSpeed_; }
    void cycleFireQuality() { fireQuality_=(fireQuality_+1)%3; }
    void setFireQuality(int value) { fireQuality_=std::clamp(value,0,2); }
    int fireQuality() const { return fireQuality_; }
    void toggleFireFourth() { fireFourth_=!fireFourth_; }
    void setFireFourth(bool value) { fireFourth_=value; }
    bool fireFourth() const { return fireFourth_; }
    void toggleCenterMirror() { centerMirror_ = !centerMirror_; }
    bool centerMirrored() const { return centerMirror_; }
    void setCenterMirror(bool enabled) { centerMirror_ = enabled; }
    void toggleRightPortraitMirror() { rightPortraitMirror_ = !rightPortraitMirror_; }
    bool rightPortraitMirrored() const { return rightPortraitMirror_; }
    void setRightPortraitMirror(bool enabled) { rightPortraitMirror_ = enabled; }
    bool particlesEnabled() const { return particlesEnabled_; }
    void setParticles(bool enabled) { particlesEnabled_ = enabled; }
    void toggleEngineering() { engineeringEnabled_ = !engineeringEnabled_; }
    bool engineeringEnabled() const { return engineeringEnabled_; }
    void setEngineering(bool enabled) { engineeringEnabled_ = enabled; }
    void toggleStereoBalance() { stereoBalanceEnabled_ = !stereoBalanceEnabled_; }
    bool stereoBalanceEnabled() const { return stereoBalanceEnabled_; }
    void setStereoBalance(bool enabled) { stereoBalanceEnabled_ = enabled; }
    std::size_t screenCount() const { return screens_.size(); }
    // The context-help popup is transient UI, never written to the INI.
    void toggleShortcutHelp(SDL_WindowID windowId, float windowX = -1.0f,
                            float windowY = -1.0f);
    void dismissShortcutHelp() { helpWindowId_ = 0; helpPage_ = 0; }
    bool shortcutHelpOpen() const { return helpWindowId_ != 0; }
    void advanceShortcutHelpPage(int direction);
    void cycleRetro3DMode() {
        retro3dMode_=static_cast<Retro3DMode>(
            (static_cast<int>(retro3dMode_)+1)%4);
    }
    void setRetro3DMode(Retro3DMode mode) { retro3dMode_=mode; }
    Retro3DMode retro3dMode() const { return retro3dMode_; }
    void toggleRetro3DBeat() { retro3dBeatReactive_=!retro3dBeatReactive_; }
    bool retro3dBeatReactive() const { return retro3dBeatReactive_; }
    void setRetro3DBeat(bool enabled) { retro3dBeatReactive_=enabled; }
    void cycleRetro3DSize() { retro3dSize_=(retro3dSize_+1)%3; }
    void setRetro3DSize(int size) {retro3dSize_=std::clamp(size,0,2);}
    int retro3dSize() const {return retro3dSize_;}
    void setRetroAssetsRoot(const std::filesystem::path& root);


private:
    void drawScreen(ScreenWindow& screen, const VisualState& state, int palette,
                    SmoothingMode smoothing,float dt);
    void drawShortcutHelp(const ScreenWindow& screen, float width, float height);
    void drawSnowScreen(ScreenWindow& screen, const VisualState& state,
                        float width,float height,float dt);
    void drawRetro3D(SDL_Renderer* r,float width,float height);
    void drawFirePane(ScreenWindow& screen, FireLayer& layer,
                      SDL_FRect plot,
                      const std::array<float,kMaxBands>& values,
                      std::size_t bands,bool mirror,float bassPulse,float dt);
    void drawFirePilotMeter(SDL_Renderer* renderer,SDL_FRect plot,
                            float smoothedRms,bool mirror);
    void drawFireAccents(ScreenWindow& screen, FireLayer& layer,
                         SDL_FRect plot,
                         const std::array<float,kMaxBands>& values,
                         std::size_t bands,bool mirror,float dt);
    void drawEngineeringOverlay(const ScreenWindow& screen,
                                const VisualState& state, float w, float h);
    void drawStereoBalance(SDL_Renderer* renderer, float w, float h,
                           const VisualState& state);
    void drawBloom(ScreenWindow& screen, float w, float h, const VisualState& state,
                   int palette);
    void drawGlowBars(SDL_Renderer* r, SDL_FRect plot,
                      const std::array<float, kMaxBands>& values,
                      std::size_t bands, int palette, bool right, bool mirror = false);
    void drawReflections(SDL_Renderer* r, SDL_FRect plot,
                         const std::array<float, kMaxBands>& values,
                         std::size_t bands, int palette, bool right, bool mirror = false);
    void drawParticles(ScreenWindow& screen, const VisualState& state,
                       float w, float h, float dt, int palette);
    void drawCurveSpectrum(SDL_Renderer* r, SDL_FRect plot,
                           const std::array<float, kMaxBands>& values,
                           const std::array<float, kMaxBands>& peaks,
                           const std::array<float, kMaxBands>& trails,
                           std::size_t bands, int palette, bool right,
                           bool mirror, bool fill);
    void drawCurveGlow(SDL_Renderer* r, SDL_FRect plot,
                       const std::array<float, kMaxBands>& values,
                       std::size_t bands, int palette, bool right,
                       bool mirror);
    void drawSpectrumStyled(SDL_Renderer* r, SDL_FRect plot,
                            const std::array<float, kMaxBands>& values,
                            const std::array<float, kMaxBands>& peaks,
                            const std::array<float, kMaxBands>& trails,
                            std::size_t bands, int palette, bool right,
                            bool mirror = false);
    void drawPortrait(ScreenWindow& screen, float w, float h,
                      const VisualState& state, bool left, int theme,float dt);
    void drawCenter(ScreenWindow& screen, float w, float h,
                    const VisualState& state, int theme,float dt);
    void drawWaterfall(SDL_Renderer* r, float w, float h,
                       std::size_t bands, int theme);
    void drawSpectrum(SDL_Renderer* r, SDL_FRect rect,
                      const std::array<float, kMaxBands>& values,
                      const std::array<float, kMaxBands>& peaks,
                      const std::array<float, kMaxBands>& trails,
                      std::size_t bands, int palette, bool right, bool mirror = false);
    void drawWave(SDL_Renderer* r, SDL_FRect rect,
                  const std::array<float, kWavePoints>& samples, SDL_Color color);
    void drawLevel(SDL_Renderer* r, SDL_FRect rect, float rms,
                   float peak, int theme, bool mirror = false);
    std::vector<ScreenWindow> screens_;
    std::deque<std::array<float, kMaxBands>> history_;
    std::size_t historyBandCount_ = 0;
    std::array<float, kMaxBands> afterglowLeft_{};
    std::array<float, kMaxBands> afterglowRight_{};
    float latestPulse_ = 0.0f;
    int glowMode_ = 2; // 0 off, 1 soft, 2 vivid
    bool trailsEnabled_ = true;
    bool reflectionsEnabled_ = true;
    bool particlesEnabled_ = true;
    bool centerMirror_ = true;
    bool rightPortraitMirror_ = true;
    SpectrumStyle spectrumStyle_ = SpectrumStyle::Lines;
    int snowDensity_=1; // light / normal / blizzard, also modulated by VU
    int firePalette_ = 0; // 0 classic / 1 blue gas / 2 plasma
    int firePeaks_ = 0; // 0 off / 1 flashes / 2 hold
    bool fireLines_ = false;
    bool fireMeters_ = false; // purely decorative pilot flames; dBFS bars untouched
    int fireSpeed_ = 1; // slow/normal/fast
    int fireQuality_ = 2; // eco/balanced/high (default unchanged)
    bool fireFourth_ = false; // optional fourth monitor flame stereo view
    bool engineeringEnabled_ = false;
    bool stereoBalanceEnabled_ = false;
    SDL_WindowID helpWindowId_ = 0;
    int helpPage_ = 0;
    float helpAnchorX_ = 0.5f;
    float helpAnchorY_ = 0.35f;
    Retro3DMode retro3dMode_ = Retro3DMode::Off; // opt in
    bool retro3dBeatReactive_ = true;
    int retro3dSize_ = 1;
    float retro3dTime_ = 0.0f;
    float retro3dDancePhase_ = 0.0f;
    float retro3dEnergy_ = 0.0f;
    float retro3dLastPulse_ = 0.0f;
    float retro3dBeatCooldown_ = 0.0f;
    RetroAssetClip retroDancerClip_{};
    RetroAssetClip retroCanClip_{};
    std::vector<SDL_Texture*> retroDancerTextures_;
    std::vector<SDL_Texture*> retroCanTextures_;
};
} // namespace spectrum
