#pragma once
#include "ui/UiLayout.hpp"
#include <entt/entt.hpp>

// Calcula UiRect de cada widget a partir de su UiPlacement y del tamaño de pantalla.
namespace ui_layout_system {
void update(entt::registry& registry, const UiLayout& layout, int screenWidth, int screenHeight);
}
