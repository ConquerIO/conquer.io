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

private:
    // Las estadísticas (centroide/tamaño de etiqueta) solo se recalculan si el
    // mapa ha cambiado y como mucho cada STATS_REFRESH segundos.
    std::unordered_map<entt::entity, TerritoryStats> cache_stats;
    unsigned cache_generation = ~0u;
    unsigned cache_version = ~0u;
    double cache_time = 0.0;
};
