#include "render/MapRenderer.hpp"
#include "ecs/components/game/Boat.hpp"
#include "services/ResourceManager.hpp"
#include "ui/UiSprites.hpp"
#include <algorithm>
#include <cmath>

namespace
{

Color cellColor(const Match& game, const TerritoryCell& cell)
{
    if (cell.owner != entt::null) return game.info(cell.owner).color;
    if (cell.owner == entt::null && cell.isWater) return Color{0,0,0,255};
    return Color{55, 63, 73, 255};
}

void drawBoat(const Match& game, const Boat& boat, const Position& boatPosition)
{
    const Color tint = game.registry().valid(boat.owner) ? game.info(boat.owner).color : WHITE;
    const Vector2 position = boatPosition.value;
    constexpr float size = 1.4f;

    Texture2D* texture = ResourceManager::getTexture(UiSprites::Ship);
    if (texture != nullptr && texture->id != 0) {
        DrawTexturePro(
            *texture,
            Rectangle{0.0f, 0.0f,
                      static_cast<float>(texture->width),
                      static_cast<float>(texture->height)},
            Rectangle{position.x - size * 0.5f, position.y - size * 0.5f, size, size},
            Vector2{0.0f, 0.0f},
            0.0f,
            tint);
    }

}

void drawBoatTroops(const Boat& boat, const Position& boatPosition, const Camera2D& camera)
{
    constexpr float boatWorldSize = 1.4f;
    const float boatScreenSize = boatWorldSize * camera.zoom;
    const int fontSize = std::max(1, static_cast<int>(std::lround(boatScreenSize)));

    const Vector2 screenPos = GetWorldToScreen2D(boatPosition.value, camera);
    const int textX = static_cast<int>(screenPos.x + boatScreenSize * 0.5f);
    const int textY = static_cast<int>(screenPos.y - boatScreenSize * 0.5f);

    const char* label = TextFormat("%lu", boat.troops);
    DrawText(label, textX + 1, textY + 1, fontSize, Fade(BLACK, 0.8f));
    DrawText(label, textX, textY, fontSize, RAYWHITE);
}

}

MapRenderer::~MapRenderer()
{
    reset();
}

void MapRenderer::reset()
{
    if (ready && IsWindowReady())
    {
        UnloadRenderTexture(texture);
    }
    ready = false;
    changed_cells.clear();
    generation_seen = ~0u;
}

void MapRenderer::draw(Match& game, const Camera2D& camera)
{
    const Map& map = game.getMap();
    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());
    const std::vector<TerritoryCell>& cells = map.getCells();

    const bool requires_rebuild = !ready
        || texture.texture.width != columns
        || texture.texture.height != rows
        || generation_seen != game.getMapGeneration();

    if (requires_rebuild)
    {
        if (ready)
        {
            UnloadRenderTexture(texture);
        }

        texture = LoadRenderTexture(columns, rows);
        SetTextureFilter(texture.texture, TEXTURE_FILTER_POINT);
        ready = true;
        generation_seen = game.getMapGeneration();
        game.takeChangedCells(changed_cells);
        changed_cells.clear();

        BeginTextureMode(texture);
        ClearBackground(Color{38, 45, 54, 255});
        for (int row = 0; row < rows; ++row)
        {
            for (int column = 0; column < columns; ++column)
            {
                const std::size_t index =
                    static_cast<std::size_t>(row) * map.getWidth()
                    + static_cast<std::size_t>(column);

                DrawRectangle(column, row, 1, 1, cellColor(game, cells[index]));
            }
        }
        EndTextureMode();
    }
    else
    {
        // Solo se repintan las celdas que Match ha marcado como cambiadas
        game.takeChangedCells(changed_cells);
        if (!changed_cells.empty())
        {
            BeginTextureMode(texture);
            for (const std::size_t index : changed_cells)
            {
                const int column = static_cast<int>(index % map.getWidth());
                const int row = static_cast<int>(index / map.getWidth());
                DrawRectangle(column, row, 1, 1, cellColor(game, cells[index]));
            }
            EndTextureMode();
            changed_cells.clear();
        }
    }

    BeginMode2D(camera);
    DrawTexturePro(
        texture.texture,
        Rectangle{0.0f, 0.0f,
                  static_cast<float>(columns),
                  static_cast<float>(-rows)},
        Rectangle{0.0f, 0.0f,
                  static_cast<float>(columns),
                  static_cast<float>(rows)},
        Vector2{0.0f, 0.0f},
        0.0f,
        WHITE);

    for (entt::entity entity : game.getNations()){
        const Color base = game.info(entity).color;
        const Color border{static_cast<unsigned char>(base.r * 0.75f), static_cast<unsigned char>(base.g * 0.75f), static_cast<unsigned char>(base.b * 0.75f), 255};

        for (const auto& cell : game.frontier(entity)){
            if (map.getCell(cell.first, cell.second).owner != entity) {
                continue;
            }
            DrawRectangle(cell.first, cell.second, 1, 1, border);
        }
    }

    const auto boats = game.registry().view<const Boat, const Position>();
    for (auto [entity, boat, position] : boats.each()) {
        drawBoat(game, boat, position);
    }
    EndMode2D();

    // El texto se dibuja en espacio de pantalla para que su tamaño coincida
    // con el del sprite después del zoom de la cámara.
    for (auto [entity, boat, position] : boats.each()) {
        drawBoatTroops(boat, position, camera);
    }
}

void MapRenderer::drawSpawnPreview(const Match& game, const Camera2D& camera) const
{
    const Map& map = game.getMap();
    const entt::entity player = game.getPlayer();

    int previewIdx = game.getSpawnPreview();
    if (previewIdx >= 0) {
        int cx = previewIdx % map.getWidth();
        int cy = previewIdx / map.getWidth();

        Color previewColor = game.info(player).color;
        previewColor.a = 150;

        BeginMode2D(camera);
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                const int px = cx + dx;
                const int py = cy + dy;
                if (px >= 0 && px < static_cast<int>(map.getWidth())
                    && py >= 0 && py < static_cast<int>(map.getHeight())) {
                    const TerritoryCell& cell = map.getCell(px, py);

                    if (!cell.isWater && cell.owner == entt::null) {
                        const Rectangle cellBounds{
                            static_cast<float>(px),
                            static_cast<float>(py),
                            1.0f,
                            1.0f
                        };
                        DrawRectangleRec(cellBounds, previewColor);
                    }
                }
            }
        }
        EndMode2D();
    }
}
