#pragma once
#include "match/Match.hpp"
#include <raylib.h>
#include <limits>
#include <unordered_map>

// Segundos en la pantalla de Game Over antes de aceptar teclas para volver al menú.
constexpr float GAME_OVER_INPUT_DELAY = 1.0f;

//aqui estan los datos de un territorio
struct TerritoryStats{
    int minColumn = std::numeric_limits<int>::max();
    int maxColumn = std::numeric_limits<int>::min();
    int minRow = std::numeric_limits<int>::max();
    int maxRow = std::numeric_limits<int>::min();
    double columnSum = 0.0;
    double rowSum = 0.0;
    std::size_t cells = 0;
};

/*
    HUD de la partida: etiquetas de los territorios, barra superior,
    clasificación, estadísticas, slider de ataque y pantallas de fin.
    Solo lee el estado de la partida a través de Match.
*/
class Hud
{
public:
    void drawTerritoryLabels(const Match& game, const Camera2D& camera, int screenWidth, int screenHeight);
    void drawTopBar(const Match& game, int screenWidth) const;
    void drawPlayingPanels(const Match& game, int screenWidth) const;
    void drawAttackSlider(const Match& game, Rectangle slider, int attackPercent) const;
    void drawEndScreen(const Match& game, float gameOverTimer, int screenWidth, int screenHeight) const;

    // Última celda ancla de la etiqueta de una nación y el centroide con el que se calculó.
    struct LabelAnchor {
        int centroid = -1;
        int anchor = -1;
    };

private:
    std::unordered_map<entt::entity, LabelAnchor> anchors;
    unsigned anchors_generation = ~0u;
};
