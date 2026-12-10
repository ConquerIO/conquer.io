#pragma once
#include <raylib.h>
#include <entt/entt.hpp>
#include <vector>

namespace ui_input_system {

struct Result {
    std::vector<int> actions; // acciones de los widgets pulsados (OnClick)
    bool consumed = false;    // el clic ha caído sobre un widget de la pantalla
};

// Actualiza Hovered en todos los widgets visibles (y los sonidos de hover).
void updateHover(entt::registry& registry, Vector2 mouse);

// Procesa los clics (y, si keyboardNav, el teclado) de una pantalla.
Result processScreen(entt::registry& registry, int screen, Vector2 mouse, bool keyboardNav = false);

} // namespace ui_input_system
