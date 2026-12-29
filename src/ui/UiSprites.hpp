#pragma once
#include <raylib.h>

namespace UiSprites{
    inline constexpr const char* Sword= "ui.sprite.sword";
    inline constexpr const char* Handshake= "ui.sprite.handshake";
    inline constexpr const char* HandshakeSmall = "ui.sprite.handshake.small";
    inline constexpr const char* Money= "ui.sprite.money";
    inline constexpr const char* Crown= "ui.sprite.crown";
    inline constexpr const char* Ship= "ui.sprite.ship";
    inline constexpr const char* ZoomIn= "ui.sprite.zoom.in";
    inline constexpr const char* ZoomOut = "ui.sprite.zoom.out";
    inline constexpr const char* Target = "ui.sprite.target";

    void load();

    // Dibuja el sprite `key` ajustado a `dest`; false si no está cargado.
    bool drawInRect(const char* key, Rectangle dest, Color tint);
}