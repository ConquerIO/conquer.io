#pragma once
#include <entt/entt.hpp>
#include <string>

// Operaciones sobre los widgets que usan los estados y las factorías.
namespace ui {

// Muestra u oculta todos los widgets de una pantalla (etiqueta Visible).
void showScreen(entt::registry& registry, int screen, bool visible);
bool isScreenVisible(const entt::registry& registry, int screen);

void setHidden(entt::registry& registry, entt::entity widget, bool hidden);
void setEnabled(entt::registry& registry, entt::entity widget, bool enabled);
void setText(entt::registry& registry, entt::entity widget, const std::string& text);

// Deja seleccionado (teclado) solo `widget` dentro de su pantalla.
void select(entt::registry& registry, entt::entity widget);

} // namespace ui
