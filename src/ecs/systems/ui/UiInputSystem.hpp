#pragma once
#include <raylib.h>
#include <entt/entt.hpp>
#include <vector>

namespace ui_input_system {

struct Result {
    std::vector<int> actions; // acciones de los widgets pulsados (OnClick)
    bool consumed = false;    // el clic ha caído sobre un widget de la pantalla
};

// Actualiza Hovered en los widgets visibles (y los sonidos de hover). Si
// `onlyScreen` no es 0, solo esa pantalla responde (una pantalla modal encima).
void updateHover(entt::registry& registry, Vector2 mouse, int onlyScreen = 0);

// Procesa los clics (y, si keyboardNav, el teclado) de una pantalla.
Result processScreen(entt::registry& registry, int screen, Vector2 mouse, bool keyboardNav = false);

// Con un clic, el campo pulsado de la pantalla pasa a tener el foco y los demás lo pierden.
// Devuelve true si el clic ha caído en un campo.
bool updateFocus(entt::registry& registry, int screen, Vector2 mouse);

// Escritura en la caja de texto o el contador con el foco.
void updateTextInput(entt::registry& registry, float deltaTime);

// Arrastre de los sliders de la pantalla; devuelve true si alguno ha cambiado de valor.
bool updateSliders(entt::registry& registry, int screen, Vector2 mouse);

// Botones - y + de los contadores de la pantalla.
void updateSteppers(entt::registry& registry, int screen, Vector2 mouse);

} // namespace ui_input_system
