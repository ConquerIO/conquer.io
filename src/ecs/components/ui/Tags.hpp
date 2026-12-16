#pragma once

// Etiquetas de estado de los widgets.

struct Visible {};   // su pantalla está activa
struct Hidden {};    // oculto individualmente aunque su pantalla esté activa
struct Disabled {};  // visible pero no se puede pulsar
struct Hovered {};   // el ratón está encima
struct Selected {};  // seleccionado con el teclado
struct Focused {};   // recibe la entrada de texto
