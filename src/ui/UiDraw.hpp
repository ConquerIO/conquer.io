#pragma once
#include "ui/UiTheme.hpp"
#include <raylib.h>

// Funciones de dibujo de widgets compartidas por los widgets clásicos y el
// sistema de render de la UI en ECS.

enum class ButtonStyle {
    Primary,
    Secondary,
    Text,
};

namespace UiDraw {

// Fuente cargada con esa clave o la fuente por defecto de raylib.
const Font& fontOrDefault(const char* key);

// Botón con el estilo del tema (menús, pausa, confirmación de salida).
void themedButton(Rectangle bounds, const char* label, ButtonStyle style, int fontSize,
                  bool enabled, bool hovered, const UiTheme& theme, float scale, const Font* font);

// Marco alrededor de la opción seleccionada con el teclado.
void selectionFrame(Rectangle bounds, const UiTheme& theme, float scale);

} // namespace UiDraw
