#pragma once
#include "services/AudioManager.hpp"

// Componentes de interacción de la UI.

// Responde al ratón (hover y clic).
struct Clickable {};

// Acción que se emite al pulsar el widget (el estado decide qué significa).
struct OnClick {
    int action = 0;
};

// Participa en la navegación con teclado de su pantalla, en este orden.
struct Selectable {
    int order = 0;
};

// Sonidos del widget al pulsarlo y (opcionalmente) al pasar por encima.
struct UiSound {
    Sfx click = Sfx::UiClick;
    bool hover = true;
};

// Puede recibir el foco del teclado con un clic (cajas de texto, contadores).
struct Focusable {};

// Los clics dentro del widget no llegan a lo que haya debajo (paneles).
struct BlocksInput {};
