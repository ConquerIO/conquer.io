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

// Caja de texto (nombre del jugador) con cursor parpadeante si tiene el foco.
void textField(Rectangle bounds, const char* text, const char* placeholder, bool focused,
               float cursorTimer, const UiTheme& theme, float scale, const Font* font);

// Casilla de verificación con su etiqueta.
void checkbox(Rectangle bounds, const char* label, bool checked, bool enabled,
              const UiTheme& theme, float scale, const Font* font);

// Slider horizontal (value de 0 a 1).
void slider(Rectangle bounds, float value, const UiTheme& theme, float scale);

// Contador numérico con botones - y +.
void stepper(Rectangle bounds, const char* value, bool focused, const UiTheme& theme, float scale, const Font* font);

// Desplegable: caja con el valor actual y flecha.
void dropdownBox(Rectangle bounds, const char* value, bool open, bool hovered,
                 const UiTheme& theme, float scale, const Font* font);

// Opción de un desplegable abierto.
void dropdownOption(Rectangle bounds, const char* option, bool selected, bool highlighted,
                    const UiTheme& theme, float scale, const Font* font);

// Rectángulo de la opción `index` (se dibuja debajo de la caja del desplegable).
Rectangle dropdownOptionRect(Rectangle bounds, int index);

// Partes del contador (ancho de diseño total: 210).
Rectangle stepperMinus(Rectangle bounds);
Rectangle stepperField(Rectangle bounds);
Rectangle stepperPlus(Rectangle bounds);

} // namespace UiDraw
