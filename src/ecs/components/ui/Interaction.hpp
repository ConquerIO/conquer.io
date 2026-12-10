#pragma once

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

// Suena al pasar por encima y al pulsar.
struct UiSound {};

// Los clics dentro del widget no llegan a lo que haya debajo (paneles).
struct BlocksInput {};
