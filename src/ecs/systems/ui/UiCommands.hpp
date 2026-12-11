#pragma once
#include <entt/entt.hpp>
#include <cstddef>
#include <string>

struct UiStepper;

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

// Valor numérico de un contador (el valor por defecto si está vacío o no es válido).
std::size_t stepperValue(const UiStepper& stepper);

// Rellena un contador vacío con su valor por defecto y lo ajusta a sus límites.
void normalizeStepper(UiStepper& stepper);

} // namespace ui
