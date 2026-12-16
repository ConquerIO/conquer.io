#pragma once
#include "ui/UiTheme.hpp"
#include <entt/entt.hpp>

// Dibuja los widgets visibles de una pantalla ordenados por UiOrder.
namespace ui_render_system {
void drawScreen(const entt::registry& registry, int screen, const UiTheme& theme, float scale);
}
