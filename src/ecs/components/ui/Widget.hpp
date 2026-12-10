#pragma once
#include "ui/UiDraw.hpp"
#include <raylib.h>
#include <entt/entt.hpp>
#include <string>

// Componentes de los widgets de la interfaz (registry propio de cada estado).

// Cómo se coloca el widget en pantalla; UiLayoutSystem calcula UiRect a partir de esto.
enum class UiAnchor {
    Absolute,     // rect en píxeles de pantalla
    Design,       // rect en coordenadas de diseño 1920x1080 (escalado con UiLayout)
    TopRight,     // rect.x = distancia del borde derecho al lado izquierdo del widget
    BottomCenter, // centrado en horizontal; rect.y = distancia del borde inferior
    Relative      // rect relativo a la esquina del padre
};

struct UiPlacement {
    UiAnchor anchor = UiAnchor::Absolute;
    Rectangle rect{};
    entt::entity parent = entt::null; // solo para Relative
    float autoWidthPadding = 0.0f;    // BottomCenter con rect.width == 0: ancho = texto + padding
};

// Rectángulo final en pantalla (calculado cada frame).
struct UiRect {
    Rectangle bounds{};
};

// Pantalla o grupo al que pertenece el widget (se muestran/ocultan juntos).
struct UiScreen {
    int id = 0;
};

// Orden de dibujo dentro de su pantalla (mayor = encima).
struct UiOrder {
    int z = 0;
};

// Fondo semitransparente a pantalla completa.
struct Backdrop {
    Color color{};
};

enum class PanelStyle {
    Themed,      // panel del tema (pausa, salir)
    Floating,    // panel redondeado con sombra (solicitud de alianza)
    ContextMenu, // como Floating, con separador bajo la cabecera
    Toast        // aviso que se desvanece
};

struct UiPanel {
    PanelStyle style = PanelStyle::Themed;
};

enum class TextAlign { Left, Center };

// Texto. Si la entidad tiene también UiPanel, se centra dentro de él.
struct UiLabel {
    std::string text;
    float fontSize = 16.0f;
    Color color = RAYWHITE;
    const char* fontKey = nullptr; // nullptr = fuente por defecto de raylib
    TextAlign align = TextAlign::Left;
    bool scaled = false;           // multiplica fontSize por la escala de UiLayout
};

// Botón con el estilo del tema.
struct ThemedButton {
    std::string label;
    ButtonStyle style = ButtonStyle::Primary;
    int fontSize = 0;
    const char* fontKey = nullptr;
};

// Botón plano de dos colores con texto centrado.
struct ColorButton {
    std::string label;
    Color normal{};
    Color hover{};
    int fontSize = 16;
};

// Botón cuadrado con un icono (zoom).
struct IconButton {
    const char* sprite = nullptr;
};

// Opción de un menú con icono, texto y color de resaltado.
struct MenuItem {
    std::string label;
    const char* sprite = nullptr;
    Color hover{};
    float textOffsetY = 8.0f;
};

// Barra de progreso (0..1).
struct UiProgress {
    float value = 0.0f;
    Color background{};
    Color fill{};
};

// Tiempo de vida restante; al agotarse el widget se oculta. El último segundo se desvanece.
struct Lifetime {
    float remaining = 0.0f;
};
