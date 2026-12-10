#pragma once
#include "match/Match.hpp"
#include <raylib.h>
#include <cstddef>
#include <vector>

/*
    Dibuja el mapa de la partida: territorio (cacheado en una textura que solo
    repinta las celdas cambiadas), fronteras, barcos y la vista previa de la
    base durante la fase de spawn.
*/
class MapRenderer
{
public:
    MapRenderer() = default;
    ~MapRenderer();
    MapRenderer(const MapRenderer&) = delete;
    MapRenderer& operator=(const MapRenderer&) = delete;

    // Libera la textura; la siguiente llamada a draw() la reconstruye.
    void reset();

    void draw(Match& game, const Camera2D& camera);
    void drawSpawnPreview(const Match& game, const Camera2D& camera) const;

private:
    RenderTexture2D texture{};
    bool ready = false;
    std::vector<std::size_t> changed_cells;
    unsigned generation_seen = ~0u;
};
