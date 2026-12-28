#pragma once
#include <cstdint>
#include <optional>
#include <string>

enum class DisplayMode {
    Windowed,
    Maximized,
    Fullscreen
};

namespace AppSettings {
    inline DisplayMode displayMode = DisplayMode::Windowed;
    inline float sfxVolume = 1.0f;
    inline std::string language = "es";
    // Semilla fija para todas las partidas (./game --seed N); sin valor = aleatoria.
    inline std::optional<std::uint32_t> fixedSeed;
    void resetToWindowed();
    void applyTargetDisplayMode(DisplayMode mode);
}
