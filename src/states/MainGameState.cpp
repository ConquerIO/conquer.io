#include "states/MainGameState.hpp"
#include "states/MenuState.hpp"
#include "app/StateMachine.hpp"
#include "states/MenuState.hpp"
#include "ecs/components/game/Target.hpp"
#include <raylib.h>
#include "rlImGui.h"
#include "services/AudioManager.hpp"
#include "services/ResourceManager.hpp"
#include "ui/UiSprites.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{

// Segundos en la pantalla de Game Over antes de aceptar teclas para volver al menú.
constexpr float GAME_OVER_INPUT_DELAY = 1.0f;

constexpr float CAMERA_ZOOM_STEP = 1.15f;
constexpr float CAMERA_MIN_ZOOM = 0.5f;
constexpr float CAMERA_MAX_ZOOM = 10.0f;
constexpr float CAMERA_DRAG_THRESHOLD = 4.0f;

const char* const MENU_FONT_REGULAR_KEY = "menu.font.regular";
const char* const MENU_FONT_BOLD_KEY = "menu.font.bold";

// Controles que se muestran en la pantalla de pausa: tecla y descripción.
struct ControlHint { const char* key; const char* description; };
constexpr ControlHint PAUSE_CONTROLS[] = {
    {"P",     "Pausar / continuar"},
    {"Q",     "Abandonar la partida"},
    {"Rueda", "Zoom del mapa"},
    {"ESC",   "Cancelar el ataque"},
    {"F1",    "Panel de debug"},
    {"F2",    "Silenciar el audio"},
};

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

//esto lo que hace es ver el color de fondo de cada jugador y dependiendo el contraste que genere pone el nombre en blanco o negro
Color readableTextColor(Color background){
    const int luminance =(299 * static_cast<int>(background.r)+ 587 * static_cast<int>(background.g) + 114 * static_cast<int>(background.b)) / 1000;
    return luminance > 140 ? Color{20, 24, 30, 255} : RAYWHITE;
}

constexpr float LABEL_WIDTH_FILL = 0.70f;
constexpr float LABEL_HEIGHT_FILL = 0.70f;
//esta constante es para el nivel de grande
constexpr float LABEL_SIZE_FACTOR = 0.75f;
constexpr int LABEL_MIN_FONT = 8;
constexpr int LABEL_MAX_FONT = 40;
//constante para las trops, subirlo si las queremos mas pequeñas ese texto
constexpr float LABEL_TROOPS_SCALE = 0.65f;
constexpr float LABEL_LINE_GAP = 0.25f;

//icono de alianza encima del nombre
constexpr float ALLY_ICON_MIN_SIZE = 14.0f;
constexpr float ALLY_ICON_MAX_SIZE = 40.0f;
constexpr float ALLY_ICON_FONT_SCALE = 0.9f;
constexpr float ALLY_ICON_GAP = 2.0f;

//esto lo que hace es la etiqueta de la tropas y nombres para mostrarla
struct TerritoryLabel{
    entt::entity owner = entt::null;
    Color color{};
    std::string name;
    std::string troops;
    Rectangle rect{};
    Rectangle iconRect{};
    std::size_t cells = 0; 
    int nameFontSize = 0;
    int troopsFontSize = 0;
    bool visible = false;
    bool allied = false;
    bool leader = false;
};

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

void clampToBounds(Rectangle& rect, const Rectangle& bounds){
    //evita que el rectangulo salga del limite de ancho por la izquierda y por la derecha de ancho
    if (rect.width <= bounds.width){
        rect.x = std::min(std::max(rect.x, bounds.x),bounds.x + bounds.width - rect.width);
    }

    //igual para la altura
    if (rect.height <= bounds.height){
        rect.y = std::min(std::max(rect.y, bounds.y),bounds.y + bounds.height - rect.height);
    }
}

bool findOwnedCellNear(const Map& map, entt::entity owner,int startColumn, int startRow, int& outColumn, int& outRow){
    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());
    const int maxRadius = std::max(columns, rows);

    for (int radius = 0; radius <= maxRadius; ++radius)
    {
        for (int deltaRow = -radius; deltaRow <= radius; ++deltaRow)
        {
            for (int deltaColumn = -radius; deltaColumn <= radius; ++deltaColumn)
            {
                if (std::abs(deltaColumn) != radius && std::abs(deltaRow) != radius){
                    continue;
                }
                const int column = startColumn + deltaColumn;
                const int row = startRow + deltaRow;
                if (column < 0 || row < 0 || column >= columns || row >= rows) {
                    continue;
                }

                if (map.getCell(column, row).owner != owner) {
                    continue;
                }

                outColumn = column;
                outRow = row;
                return true;
            }
        }
    }
    return false;
}

std::unordered_map<entt::entity, TerritoryStats> collectTerritoryStats(
    const Map& map, const std::vector<entt::entity>& entities){
    std::unordered_map<entt::entity, TerritoryStats> stats;
    stats.reserve(entities.size());

    for (std::size_t row = 0; row < map.getHeight(); ++row){
        for (std::size_t column = 0; column < map.getWidth(); ++column){
            entt::entity owner = map.getCell(column, row).owner;
            if (owner == entt::null) {
                continue;
            }

            //saca las coordenadas para calcular el centroide
            TerritoryStats& s = stats[owner];
            s.minColumn = std::min(s.minColumn, static_cast<int>(column));
            s.maxColumn = std::max(s.maxColumn, static_cast<int>(column));
            s.minRow = std::min(s.minRow, static_cast<int>(row));
            s.maxRow = std::max(s.maxRow, static_cast<int>(row));
            s.columnSum += static_cast<double>(column);
            s.rowSum += static_cast<double>(row);
            ++s.cells;
        }
    }
    return stats;
}


constexpr double STATS_REFRESH = 0.1;

struct StatsCache{
    std::unordered_map<entt::entity, TerritoryStats> stats;
    unsigned generation = ~0u;
    unsigned version = ~0u;
    double time = 0.0;
};

//esta lo que haces es ir calculando el tamaño del territiorio para ajustar el texto cada vez que se aumenta o disminuye el territorio
TerritoryLabel buildLabel(const Match& game, const Map& map, entt::entity owner, const TerritoryStats& stats, const Camera2D& camera, bool isAlly, bool isLeader){
    TerritoryLabel label;
    label.owner = owner;
    label.color = game.info(owner).color;
    label.cells = stats.cells;
    label.allied = isAlly;
    label.leader=isLeader;

    //no se muestra si no tenemos un territorio
    if (stats.cells == 0) {
        return label;
    }

    //se calcula el centroide
    const int centroidColumn =static_cast<int>(std::lround(stats.columnSum / static_cast<double>(stats.cells)));
    const int centroidRow =static_cast<int>(std::lround(stats.rowSum / static_cast<double>(stats.cells)));
    int anchorColumn = centroidColumn;
    int anchorRow = centroidRow;

    //si no es del owner se busca la mas proxima
    if (map.getCell(static_cast<std::size_t>(anchorColumn), static_cast<std::size_t>(anchorRow)).owner != owner){
        findOwnedCellNear(map, owner, centroidColumn, centroidRow, anchorColumn, anchorRow);
    }
    const Vector2 boxTopLeft = GetWorldToScreen2D(
        Vector2{static_cast<float>(stats.minColumn), static_cast<float>(stats.minRow)}, camera);
    const Vector2 boxBottomRight = GetWorldToScreen2D(
        Vector2{static_cast<float>(stats.maxColumn + 1), static_cast<float>(stats.maxRow + 1)}, camera);

    //este es el rectangulo donde se muestran el nombre y las tropas
    const Rectangle box{
        boxTopLeft.x,
        boxTopLeft.y,
        boxBottomRight.x - boxTopLeft.x,
        boxBottomRight.y - boxTopLeft.y
    };

    label.name = game.info(owner).name;
    label.troops = TextFormat("%d", static_cast<int>(game.troops(owner)));

    //calcula el tamaño del nombre
    const int referenceSize = 100;
    const int nameWidthRef = MeasureText(label.name.c_str(), referenceSize);
    int nameFontSize = nameWidthRef <= 0 ? referenceSize : static_cast<int>(referenceSize * (box.width * LABEL_WIDTH_FILL) / static_cast<float>(nameWidthRef));
    nameFontSize = std::min(static_cast<int>(nameFontSize * LABEL_SIZE_FACTOR), LABEL_MAX_FONT);

    //lo mismo con las tropas
    float gap = nameFontSize * LABEL_LINE_GAP;
    int troopsFontSize = static_cast<int>(nameFontSize * LABEL_TROOPS_SCALE);

    const int iconCount = (isAlly ? 1 : 0) + (isLeader ? 1 : 0);
    const float iconGap = iconCount > 0 ? ALLY_ICON_GAP : 0.0f;
    float iconSize = iconCount > 0? std::clamp(static_cast<float>(nameFontSize) * ALLY_ICON_FONT_SCALE,ALLY_ICON_MIN_SIZE,ALLY_ICON_MAX_SIZE): 0.0f;
    float iconHeight = iconSize;
    float iconWidth = iconCount > 0? iconCount * iconSize + (iconCount - 1) * ALLY_ICON_GAP: 0.0f;

    float textHeight = static_cast<float>(nameFontSize + troopsFontSize) + gap;
    float blockHeight = textHeight + iconHeight + iconGap;

    //si es mas alto que el bloque donde se mete, se reduce 
    const float maxBlockHeight = box.height * LABEL_HEIGHT_FILL;
    const float maxTextHeight = std::max(0.0f, maxBlockHeight - iconHeight - iconGap);

    if (textHeight > maxTextHeight && textHeight > 0.0f){
        const float scale = maxTextHeight / textHeight;
        nameFontSize = static_cast<int>(nameFontSize * scale);
        troopsFontSize = static_cast<int>(nameFontSize * LABEL_TROOPS_SCALE);
        gap = nameFontSize * LABEL_LINE_GAP;
        textHeight = static_cast<float>(nameFontSize + troopsFontSize) + gap;
        iconSize = iconCount > 0? std::clamp(static_cast<float>(nameFontSize) * ALLY_ICON_FONT_SCALE,ALLY_ICON_MIN_SIZE,ALLY_ICON_MAX_SIZE): 0.0f;
        iconHeight = iconSize;
        iconWidth = iconCount > 0? iconCount * iconSize + (iconCount - 1) * ALLY_ICON_GAP: 0.0f;
        blockHeight = textHeight + iconHeight + iconGap;
    }

    //si es muy pequeño no se muestra
    if (nameFontSize < LABEL_MIN_FONT) {
        return label;
    }

    const int textWidth =std::max(MeasureText(label.name.c_str(), nameFontSize),MeasureText(label.troops.c_str(), troopsFontSize));
    const float labelWidth = std::max(static_cast<float>(textWidth), iconWidth);

    const Vector2 anchor = GetWorldToScreen2D(
        Vector2{static_cast<float>(anchorColumn) + 0.5f, static_cast<float>(anchorRow) + 0.5f}, camera);
    const float anchorX = anchor.x;
    const float anchorY = anchor.y;

    //lo centra y lo marca visible
    label.nameFontSize = nameFontSize;
    label.troopsFontSize = troopsFontSize;
    label.rect = Rectangle{
        anchorX - labelWidth / 2.0f,
        anchorY - blockHeight / 2.0f,
        labelWidth,
        blockHeight
    };

    if (iconCount > 0) {
        label.iconRect = Rectangle{
            label.rect.x + (label.rect.width - iconWidth) / 2.0f,
            label.rect.y,
            iconWidth,
            iconHeight
        };
    }

    label.visible = true;
    return label;
}

//para cargar los sprites
bool drawSpriteInRect(const char* key, Rectangle dest, Color tint){
    Texture2D* texture = ResourceManager::getTexture(key);
    if (texture == nullptr || texture->id == 0) {
        return false;
    }

    DrawTexturePro(
        *texture,
        Rectangle{0.0f, 0.0f,
                  static_cast<float>(texture->width),
                  static_cast<float>(texture->height)},
        dest,
        Vector2{0.0f, 0.0f},
        0.0f,
        tint);

    return true;
}

//dibuja la etiqueta en pantalla
void drawTerritoryLabel(const TerritoryLabel& label){
    if (!label.visible) {
        return;
    }

    const Color color = readableTextColor(label.color);
    const float gap = label.nameFontSize * LABEL_LINE_GAP;
    const float nameWidth = MeasureText(label.name.c_str(), label.nameFontSize);
    const float troopsWidth = MeasureText(label.troops.c_str(), label.troopsFontSize);
    const float iconSize = label.iconRect.height;

    float textTop = label.rect.y;

    if (label.leader || label.allied){
        float iconX =label.rect.x +(label.rect.width - label.iconRect.width) / 2.0f;

        const float iconY = label.rect.y;

        if (label.leader){
            drawSpriteInRect(
                UiSprites::Crown,
                Rectangle{iconX, iconY, iconSize, iconSize},
                WHITE);

            iconX += iconSize + ALLY_ICON_GAP;
        }
        
        if (label.allied){
            drawSpriteInRect(
                UiSprites::HandshakeSmall,
                Rectangle{iconX, iconY, iconSize, iconSize},
                WHITE);
        }

        textTop += label.iconRect.height + ALLY_ICON_GAP;
    }
    DrawText(label.name.c_str(),static_cast<int>(label.rect.x + (label.rect.width - nameWidth) / 2.0f),static_cast<int>(textTop),label.nameFontSize, color);
    DrawText(label.troops.c_str(),static_cast<int>(label.rect.x + (label.rect.width - troopsWidth) / 2.0f),static_cast<int>(textTop + label.nameFontSize + gap),label.troopsFontSize, color);
}

//clasificacion (por pixeles conquistados)
void drawLeaderboard(const Match& game, const std::vector<entt::entity>& entities,entt::entity player,int screenWidth){
    
    (void)screenWidth;

    if (entities.empty()) {
        return;
    }

    constexpr float panelX = 24.0f;
    constexpr float panelY = 120.0f;
    constexpr float panelW = 300.0f;
    constexpr float rowH = 24.0f;
    constexpr float headerH = 24.0f;
    constexpr float padding = 8.0f;
    constexpr std::size_t maxRows = 5;
    std::vector<entt::entity> ranking = entities;

    //se ordena por esas celdas 
    std::sort(ranking.begin(), ranking.end(),[&game](entt::entity a, entt::entity b){
        if (game.cellCount(a) != game.cellCount(b))
            return game.cellCount(a) > game.cellCount(b);

        return game.info(a).name < game.info(b).name;
    });

    std::vector<entt::entity> rows;
    rows.reserve(maxRows + 1);

    for (std::size_t i = 0; i < ranking.size() && i < maxRows; ++i){
        rows.push_back(ranking[i]);
    }

    const auto playerIt = std::find(ranking.begin(), ranking.end(), player);
    const std::size_t playerRank =playerIt == ranking.end()? ranking.size() + 1: static_cast<std::size_t>(std::distance(ranking.begin(), playerIt)) + 1;

    //se muestra el jugador aunque no este en ese top 5
    if (playerIt != ranking.end() && playerRank > rows.size()){
        rows.push_back(player);
    }

    const float panelH =padding * 2.0f + headerH + rows.size() * rowH;
    DrawRectangleRounded(Rectangle{panelX + 2.0f, panelY + 2.0f, panelW, panelH},0.06f, 8, Fade(BLACK, 0.35f));
    DrawRectangleRounded(Rectangle{panelX, panelY, panelW, panelH},0.06f, 8, Color{24, 29, 36, 235});
    DrawRectangleRoundedLines(Rectangle{panelX, panelY, panelW, panelH},0.06f, 8, Color{70, 90, 105, 255});
    DrawText("CLASIFICACION",static_cast<int>(panelX + 10.0f),static_cast<int>(panelY + 6.0f),14, LIGHTGRAY);

    const char* pointsHeader = "PUNTOS";
    DrawText(pointsHeader,static_cast<int>(panelX + panelW - 10.0f- MeasureText(pointsHeader, 12)),static_cast<int>(panelY + 8.0f),12, GRAY);

    float rowY = panelY + padding + headerH;

    for (entt::entity entity : rows){
        const auto it = std::find(ranking.begin(), ranking.end(), entity);
        const int rank =static_cast<int>(std::distance(ranking.begin(), it)) + 1;
        const bool isFirst = rank == 1;
        const bool isPlayer = entity == player;

        Color rowColor = Color{30, 36, 45, 235};

        if (isFirst && isPlayer){
            rowColor = Color{32, 100, 55, 240};
        }
        else if (isFirst){
            rowColor = Color{170, 140, 45, 240};
        }
        else if (isPlayer){
            rowColor = Color{32, 100, 55, 240};
        }

        const Rectangle row{
            panelX + padding,
            rowY,
            panelW - padding * 2.0f,
            rowH - 2.0f
        };

        DrawRectangleRounded(row, 0.15f, 4, rowColor);

        if (isPlayer){
            DrawRectangleLinesEx(row, 1.0f,isFirst ? Color{255, 215, 0, 255}: Color{90, 220, 130, 255});
        }

        const Color textColor = readableTextColor(rowColor);
        DrawText(TextFormat("%d", rank),static_cast<int>(row.x + 4.0f),static_cast<int>(row.y + 4.0f),14, textColor);
        DrawRectangle(static_cast<int>(row.x + 26.0f),static_cast<int>(row.y + 7.0f),10, 10, game.info(entity).color);

        float nameX = row.x + 42.0f;

        if (isFirst){
            drawSpriteInRect(UiSprites::Crown,Rectangle{nameX, row.y + 3.0f, 18.0f, 18.0f},WHITE);
            nameX += 23.0f;
        }

        DrawText(game.info(entity).name.c_str(),static_cast<int>(nameX),static_cast<int>(row.y + 4.0f),15, textColor);
        const char* points = TextFormat("%zu", game.cellCount(entity));
        DrawText(points,static_cast<int>(row.x + row.width - 4.0f- MeasureText(points, 14)),static_cast<int>(row.y + 4.0f),14, textColor);
        rowY += rowH;
    }
}

//para las estadisticas de arriba derecha
void drawMatchStats(std::size_t humans,std::size_t bots,float playerTerritoryPercent,float interest,int screenWidth){
    constexpr float panelW = 270.0f;
    constexpr float panelH = 128.0f;
    constexpr float margin = 24.0f;
    const float panelX =static_cast<float>(screenWidth) - panelW - margin;
    constexpr float panelY = 120.0f;

    DrawRectangleRounded(Rectangle{panelX + 2.0f, panelY + 2.0f, panelW, panelH},0.06f, 8, Fade(BLACK, 0.35f));
    DrawRectangleRounded(Rectangle{panelX, panelY, panelW, panelH},0.06f, 8, Color{24, 29, 36, 235});
    DrawRectangleRoundedLines(Rectangle{panelX, panelY, panelW, panelH},0.06f, 8, Color{70, 90, 105, 255});
    DrawText("ESTADISTICAS",static_cast<int>(panelX + 10.0f),static_cast<int>(panelY + 6.0f),14, LIGHTGRAY);

    const char* labels[4] = {
        "Humanos",
        "Bots",
        "Territorio",
        "Interes"
    };

    const std::string values[4] = {
        TextFormat("%d", static_cast<int>(humans)),
        TextFormat("%d", static_cast<int>(bots)),
        TextFormat("%.1f %%", playerTerritoryPercent),
        TextFormat("%.1f %%/s", interest)
    };

    float rowY = panelY + 34.0f;

    for (int i = 0; i < 4; ++i){
        DrawText(labels[i],static_cast<int>(panelX + 10.0f),static_cast<int>(rowY),14, LIGHTGRAY);
        DrawText(values[i].c_str(),static_cast<int>(panelX + panelW - 10.0f- MeasureText(values[i].c_str(), 14)),static_cast<int>(rowY),14, RAYWHITE);
        rowY += 22.0f;
    }
}

//esta resuelve el solape entre varios territorios
void separateLabels(std::vector<TerritoryLabel>& labels, const Rectangle& mapBounds){
    for (std::size_t i = 0; i < labels.size(); ++i){
        if (!labels[i].visible) {
            continue;
        }
        for (std::size_t j = i + 1; j < labels.size(); ++j){
            if (!labels[j].visible) {
                continue;
            }

            TerritoryLabel& a = labels[i];
            TerritoryLabel& b = labels[j];
            if (!CheckCollisionRecs(a.rect, b.rect)) {
                continue;
            }

            const Rectangle& ra = a.rect;
            const Rectangle& rb = b.rect;
            const float overlapX =std::min(ra.x + ra.width, rb.x + rb.width) - std::max(ra.x, rb.x);
            const float overlapY =std::min(ra.y + ra.height, rb.y + rb.height) - std::max(ra.y, rb.y);

            //si el solape horizaontal el menor lo mueve a la dir opuesta 1 pixel 
            if (overlapX < overlapY){
                const float shift = overlapX / 2.0f + 1.0f;
                const float direction =(ra.x + ra.width / 2.0f <= rb.x + rb.width / 2.0f) ? -1.0f : 1.0f;
                a.rect.x += direction * shift;
                b.rect.x -= direction * shift;
            }
            //si el vertical es menor lo hace con este 
            else{
                const float shift = overlapY / 2.0f + 1.0f;
                const float direction =(ra.y + ra.height / 2.0f <= rb.y + rb.height / 2.0f) ? -1.0f : 1.0f;
                a.rect.y += direction * shift;
                b.rect.y -= direction * shift;
            }

            clampToBounds(a.rect, mapBounds);
            clampToBounds(b.rect, mapBounds);
        }
    }

    //si sigue con solapes se oculta la de menor tamaño
    for (std::size_t i = 0; i < labels.size(); ++i){
        if (!labels[i].visible) {
            continue;
        }
        for (std::size_t j = i + 1; j < labels.size(); ++j){
            if (!labels[j].visible) {
                continue;
            }
            if (!CheckCollisionRecs(labels[i].rect, labels[j].rect)) {
                continue;
            }
            if (labels[i].cells >= labels[j].cells) {
                labels[j].visible = false;
            }
            else {
                labels[i].visible = false;
                break;
            }
        }
    }
}
}

MainGameState::MainGameState(std::string playerName, Color playerColor, const GameConfig &config)
    : game(std::move(playerName), playerColor, config), config(config)
{
}

MainGameState::~MainGameState()
{
    if (map_texture_ready && IsWindowReady())
    {
        UnloadRenderTexture(map_texture);
    }
}

void MainGameState::init()
{
    game.reset();
    UiSprites::load();
    if (map_texture_ready && IsWindowReady())
    {
        UnloadRenderTexture(map_texture);
    }
    map_texture_ready = false;
    changed_cells_buffer.clear();
    camera_zoom = 1.0f;
    camera_pan = Vector2{0.0f, 0.0f};
    dragging_camera = false;
    camera_drag_distance = 0.0f;
    context_menu.close();
    end_sound_played = false;
    AudioManager::play(Sfx::GameStart);
}

//helper del zoom de la camara
void MainGameState::applyZoomStep(float steps){
    camera_zoom *= std::pow(CAMERA_ZOOM_STEP, steps);
    camera_zoom = std::clamp(camera_zoom, CAMERA_MIN_ZOOM, CAMERA_MAX_ZOOM);
}

void MainGameState::updateQuitConfirmLayout()
{
    ui_layout.update(GetScreenWidth(), GetScreenHeight());

    quit_panel_rect = ui_layout.rect(660.0f, 400.0f, 600.0f, 280.0f);
    quit_yes_button.bounds = ui_layout.rect(700.0f, 590.0f, 240.0f, 56.0f);
    quit_no_button.bounds = ui_layout.rect(980.0f, 590.0f, 240.0f, 56.0f);

    quit_yes_button.label = "Abandonar";
    quit_yes_button.style = ButtonStyle::Primary;
    quit_yes_button.fontSize = ui_theme.smallButtonFontSize;
    quit_no_button.label = "Cancelar";
    quit_no_button.style = ButtonStyle::Secondary;
    quit_no_button.fontSize = ui_theme.smallButtonFontSize;
}

void MainGameState::handleQuitConfirmInput()
{
    updateQuitConfirmLayout();

    const Vector2 mouse = GetMousePosition();
    quit_yes_button.update(mouse);
    quit_no_button.update(mouse);

    // Selección con teclado: Tab/arriba/abajo alternan, izquierda/derecha eligen directamente.
    if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_DOWN))
    {
        quit_selected = 1 - quit_selected;
    }
    if (IsKeyPressed(KEY_LEFT))  quit_selected = 0;
    if (IsKeyPressed(KEY_RIGHT)) quit_selected = 1;

    // El ratón también mueve la selección para que ambos métodos convivan.
    if (quit_yes_button.hovered) quit_selected = 0;
    if (quit_no_button.hovered)  quit_selected = 1;

    const bool enterPressed = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    const bool confirm = quit_yes_button.clicked || (enterPressed && quit_selected == 0);
    const bool cancel = quit_no_button.clicked || (enterPressed && quit_selected == 1)
                        || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_Q);

    if (confirm)
    {
        // Vuelve al menú inicial; la partida actual se destruye al reemplazar el estado.
        state_machine->add_state(std::make_unique<MenuState>(), true);
        return;
    }

    if (cancel)
    {
        show_quit_confirm = false;
        quit_selected = 1;
    }
}

void MainGameState::renderQuitConfirm()
{
    updateQuitConfirmLayout();

    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.65f));
    DrawRectangleRec(quit_panel_rect, ui_theme.panel);
    DrawRectangleLinesEx(quit_panel_rect, std::max(1.0f, ui_layout.scale), ui_theme.border);

    Font* bold = ResourceManager::getFont(MENU_FONT_BOLD_KEY);
    Font* regular = ResourceManager::getFont(MENU_FONT_REGULAR_KEY);
    const Font& titleFont = bold ? *bold : GetFontDefault();
    const Font& textFont = regular ? *regular : GetFontDefault();

    const float titleSize = 32.0f * ui_layout.scale;
    const char* title = "¿Abandonar la partida?";
    const Vector2 titleMeasure = MeasureTextEx(titleFont, title, titleSize, 1.0f);
    DrawTextEx(titleFont, title,
        Vector2{quit_panel_rect.x + (quit_panel_rect.width - titleMeasure.x) * 0.5f,
                quit_panel_rect.y + 40.0f * ui_layout.scale},
        titleSize, 1.0f, ui_theme.text);

    const float textSize = 20.0f * ui_layout.scale;
    const char* text = "Se perderá el progreso actual";
    const Vector2 textMeasure = MeasureTextEx(textFont, text, textSize, 1.0f);
    DrawTextEx(textFont, text,
        Vector2{quit_panel_rect.x + (quit_panel_rect.width - textMeasure.x) * 0.5f,
                quit_panel_rect.y + 110.0f * ui_layout.scale},
        textSize, 1.0f, ui_theme.textMuted);

    quit_yes_button.draw(ui_theme, ui_layout.scale, &titleFont);
    quit_no_button.draw(ui_theme, ui_layout.scale, &titleFont);

    // Marco de la opción seleccionada con el teclado.
    const Rectangle& sel = quit_selected == 0 ? quit_yes_button.bounds : quit_no_button.bounds;
    const float pad = 4.0f * ui_layout.scale;
    DrawRectangleLinesEx(Rectangle{sel.x - pad, sel.y - pad, sel.width + 2 * pad, sel.height + 2 * pad},
                         std::max(2.0f, 2.0f * ui_layout.scale), ui_theme.text);
}

void MainGameState::renderKeyHints()
{
    ui_layout.update(GetScreenWidth(), GetScreenHeight());

    Font* regular = ResourceManager::getFont(MENU_FONT_REGULAR_KEY);
    const Font& font = regular ? *regular : GetFontDefault();

    const char* text = "P Pausa  -  Q Salir  -  Rueda Zoom  -  F1 Debug  -  F2 Silencio";
    const float size = 16.0f * ui_layout.scale;
    const Vector2 measure = MeasureTextEx(font, text, size, 1.0f);

    const float margin = 24.0f * ui_layout.scale;
    const Rectangle slider = getAttackSliderBounds();
    const float x = static_cast<float>(GetScreenWidth()) - margin - measure.x;

    // Si no cabe a la derecha del slider de ataque, no se dibuja para no solaparlo.
    if (x < slider.x + slider.width + margin) return;

    const float y = slider.y + (slider.height - measure.y) * 0.5f;
    DrawTextEx(font, text, Vector2{x, y}, size, 1.0f, ui_theme.textMuted);
}

void MainGameState::updatePauseLayout()
{
    ui_layout.update(GetScreenWidth(), GetScreenHeight());

    pause_panel_rect = ui_layout.rect(660.0f, 300.0f, 600.0f, 480.0f);
    pause_resume_button.bounds = ui_layout.rect(700.0f, 690.0f, 240.0f, 56.0f);
    pause_exit_button.bounds = ui_layout.rect(980.0f, 690.0f, 240.0f, 56.0f);
    pause_resume_button.label = "Continuar";
    pause_resume_button.style = ButtonStyle::Primary;
    pause_resume_button.fontSize = ui_theme.smallButtonFontSize;
    pause_exit_button.label = "Salir del juego";
    pause_exit_button.style = ButtonStyle::Secondary;
    pause_exit_button.fontSize = ui_theme.smallButtonFontSize;
}

void MainGameState::handlePauseInput()
{
    updatePauseLayout();

    const Vector2 mouse = GetMousePosition();
    pause_resume_button.update(mouse);
    pause_exit_button.update(mouse);

    // Selección con teclado: Tab/arriba/abajo alternan, izquierda/derecha eligen directamente.
    if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_DOWN))
    {
        pause_selected = 1 - pause_selected;
    }
    if (IsKeyPressed(KEY_LEFT))  pause_selected = 0;
    if (IsKeyPressed(KEY_RIGHT)) pause_selected = 1;

    if (pause_resume_button.hovered) pause_selected = 0;
    if (pause_exit_button.hovered)   pause_selected = 1;

    const bool enterPressed = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    const bool resume = pause_resume_button.clicked
                        || (enterPressed && pause_selected == 0)
                        || IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE);
    const bool exitGame = pause_exit_button.clicked || (enterPressed && pause_selected == 1);

    if (exitGame)
    {
        // Vuelve al menú inicial; la partida actual se destruye al reemplazar el estado.
        state_machine->add_state(std::make_unique<MenuState>(), true);
        return;
    }

    if (resume)
    {
        show_pause = false;
        pause_selected = 0;
    }
}

void MainGameState::renderPause()
{
    updatePauseLayout();

    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.65f));
    DrawRectangleRec(pause_panel_rect, ui_theme.panel);
    DrawRectangleLinesEx(pause_panel_rect, std::max(1.0f, ui_layout.scale), ui_theme.border);

    Font* bold = ResourceManager::getFont(MENU_FONT_BOLD_KEY);
    Font* regular = ResourceManager::getFont(MENU_FONT_REGULAR_KEY);
    const Font& titleFont = bold ? *bold : GetFontDefault();
    const Font& textFont = regular ? *regular : GetFontDefault();

    const float titleSize = 32.0f * ui_layout.scale;
    const char* title = "PAUSA";
    const Vector2 titleMeasure = MeasureTextEx(titleFont, title, titleSize, 1.0f);
    DrawTextEx(titleFont, title,
        Vector2{pause_panel_rect.x + (pause_panel_rect.width - titleMeasure.x) * 0.5f,
                pause_panel_rect.y + 40.0f * ui_layout.scale},
        titleSize, 1.0f, ui_theme.text);

    const float textSize = 20.0f * ui_layout.scale;
    const char* text = "La partida está detenida";
    const Vector2 textMeasure = MeasureTextEx(textFont, text, textSize, 1.0f);
    DrawTextEx(textFont, text,
        Vector2{pause_panel_rect.x + (pause_panel_rect.width - textMeasure.x) * 0.5f,
                pause_panel_rect.y + 110.0f * ui_layout.scale},
        textSize, 1.0f, ui_theme.textMuted);

    // Listado de controles: tecla (en negrita) y su descripción.
    const float sectionSize = 22.0f * ui_layout.scale;
    const char* section = "CONTROLES";
    const Vector2 sectionMeasure = MeasureTextEx(titleFont, section, sectionSize, 1.0f);
    DrawTextEx(titleFont, section,
        Vector2{pause_panel_rect.x + (pause_panel_rect.width - sectionMeasure.x) * 0.5f,
                pause_panel_rect.y + 150.0f * ui_layout.scale},
        sectionSize, 1.0f, ui_theme.text);

    const float rowSize = 20.0f * ui_layout.scale;
    const float rowStep = 32.0f * ui_layout.scale;
    const float keyX = pause_panel_rect.x + 140.0f * ui_layout.scale;
    const float descX = pause_panel_rect.x + 270.0f * ui_layout.scale;
    float rowY = pause_panel_rect.y + 195.0f * ui_layout.scale;
    for (const ControlHint& hint : PAUSE_CONTROLS)
    {
        DrawTextEx(titleFont, hint.key, Vector2{keyX, rowY}, rowSize, 1.0f, ui_theme.text);
        DrawTextEx(textFont, hint.description, Vector2{descX, rowY}, rowSize, 1.0f, ui_theme.textMuted);
        rowY += rowStep;
    }

    pause_resume_button.draw(ui_theme, ui_layout.scale, &titleFont);
    pause_exit_button.draw(ui_theme, ui_layout.scale, &titleFont);

    // Marco de la opción seleccionada con el teclado.
    const Rectangle& sel = pause_selected == 0 ? pause_resume_button.bounds : pause_exit_button.bounds;
    const float pad = 4.0f * ui_layout.scale;
    DrawRectangleLinesEx(Rectangle{sel.x - pad, sel.y - pad, sel.width + 2 * pad, sel.height + 2 * pad},
                         std::max(2.0f, 2.0f * ui_layout.scale), ui_theme.text);
}

void MainGameState::handleInput()
{
    if (IsKeyPressed(KEY_F1)) {
        debug_overlay.toggle();
    }

    if (game.isOver())
    {
        // Margen inicial para que una tecla o clic ya pulsado al perder no salte la pantalla.
        if (game_over_timer < GAME_OVER_INPUT_DELAY) return;

        if (GetKeyPressed() != 0
            || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)
            || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        {
            // Vuelve al menú inicial; la partida actual se destruye al reemplazar el estado.
            state_machine->add_state(std::make_unique<MenuState>(), true);
        }
        return;
    }

    if(game.getWinner() != entt::null) {
        if (GetCharPressed() != 0) {
            this->state_machine->add_state(std::make_unique<MenuState>(), true);
        }
    }

    if (show_pause) {
        handlePauseInput();
        return;
    }

    if (show_quit_confirm) {
        handleQuitConfirmInput();
        return;
    }

    if (IsKeyPressed(KEY_P) && !context_menu.isOpen() && game.getWinner() == entt::null)
    {
        show_pause = true;
        pause_selected = 0;
        dragging_camera = false;
        dragging_attack_slider = false;
        return;
    }

    if (IsKeyPressed(KEY_Q) && !context_menu.isOpen() && game.getWinner() == entt::null)
    {
        show_quit_confirm = true;
        quit_selected = 1;
        dragging_camera = false;
        dragging_attack_slider = false;
        return;
    }

    if (handleAlliancePanelInput()) {
        return;
    }

    if (handleZoomButtonsInput()) {
        return;
    }

    const float wheel = GetMouseWheelMove();
    if (wheel != 0.0f)
    {
        applyZoomStep(wheel);
    }

    if (!context_menu.isOpen() && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
    {
        dragging_camera = true;
        camera_drag_distance = 0.0f;
    }

    if (dragging_camera && IsMouseButtonDown(MOUSE_BUTTON_RIGHT))
    {
        const Vector2 delta = GetMouseDelta();
        const float zoom = buildMapCamera().zoom;
        if (zoom > 0.0f)
        {
            camera_pan.x -= delta.x / zoom;
            camera_pan.y -= delta.y / zoom;
        }
        camera_drag_distance += std::sqrt(delta.x * delta.x + delta.y * delta.y);
    }

    if (dragging_camera && IsMouseButtonReleased(MOUSE_BUTTON_RIGHT))
    {
        dragging_camera = false;
        if (camera_drag_distance < CAMERA_DRAG_THRESHOLD)
        {
            game.cancelPlayerAttack();
        }
    }

    if (game.getPhase() == GamePhase::SPAWN) {                                                                                      
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {                                                                                       
            const std::pair<int, int> targetCoordinates = getCellCoordinates(GetMousePosition());                                            
            const int column = targetCoordinates.first;                                                                                      
            const int row = targetCoordinates.second;                                                                                        
                                                                                                                                                
            if (column >= 0 && row >= 0) {                                                           
                game.setSpawnPreview(column + row * game.getMap().getWidth());                                                               
            }                                                                                                                                
        }                                                                                                                                    
        return;                                   
    }     

    const Vector2 mousePosition = GetMousePosition();
    const Rectangle slider = getAttackSliderBounds();

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)
        && CheckCollisionPointRec(mousePosition, slider))
    {
        dragging_attack_slider = true;
    }

    if (dragging_attack_slider && IsMouseButtonDown(MOUSE_BUTTON_LEFT))
    {
        float ratio = (mousePosition.x - slider.x) / slider.width;
        if (ratio < 0.0f) ratio = 0.0f;
        if (ratio > 1.0f) ratio = 1.0f;
        attack_percent = static_cast<int>(ratio * 100.0f + 0.5f);
        return;
    }

    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
    {
        dragging_attack_slider = false;
    }

    if (context_menu.isOpen()){
        const int index = context_menu.getCellIndex();
        const int width = static_cast<int>(game.getMap().getWidth());

        const int column = index % width;
        const int row = index / width;

        const TerritoryCell& cell = game.getMap().getCell(column, row);
        entt::entity targetEntity = cell.owner;
        entt::entity player = game.getPlayer();
        const AllianceManager& alliances = game.getAlliances();

        const bool alreadyAllied =targetEntity != entt::null && alliances.areAllied(player, targetEntity);
        const bool pending =targetEntity != entt::null && alliances.hasPendingFrom(player, targetEntity);
        const float cooldown =targetEntity != entt::null? alliances.cooldownRemaining(player, targetEntity, game.getTime()): 0.0f;
        const bool canAlly =targetEntity != entt::null&& targetEntity != player&& !alreadyAllied&& !pending&& cooldown <= 0.0f;

        //la donacion es lo mismo destinado al ataque
        const std::size_t donadorTroops = game.troops(player);
        const std::size_t donation = static_cast<std::size_t>(static_cast<float>(donadorTroops)* attack_percent / 100.0f);

        const bool canAttack =(attack_percent > 0) && isCellAttackable(column, row);
        const bool canDonate =cell.owner != entt::null && cell.owner != player&& donadorTroops > 1 && donation > 0;
        const bool canAttackByBoat = context_boat_available;

        const ContextMenu::Action action =context_menu.handleInput(canAttack, canAttackByBoat, canDonate, canAlly);

        if (action == ContextMenu::Action::Attack){
            executeContextAttack();
        }
        else if(action == ContextMenu::Action::Boat){
            executeContextBoat();
        }
        else if(action==ContextMenu::Action::Donate){
            executeContextDonation();
        }
        else if (action == ContextMenu::Action::Alliance){
            executeContextAlliance();
        }

        return;
    }

    if (IsKeyPressed(KEY_ESCAPE))
    {
        game.cancelPlayerAttack();
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        const std::pair<int, int> targetCoordinates = getCellCoordinates(GetMousePosition());
        const int column = targetCoordinates.first;
        const int row = targetCoordinates.second;
        if (column < 0 || row < 0) return;

        const TerritoryCell& cell = game.getMap().getCell(
            static_cast<std::size_t>(column), static_cast<std::size_t>(row));

        if (cell.isWater) return;
        //para que no se abra si se le da a él mismo
        if(cell.owner==game.getPlayer()){
            return;
        }

        //para la tierra normal nos expandimos solo con el click
        if (cell.owner == entt::null){
            entt::entity player = game.getPlayer();

            const bool sameLandmass =
                game.isNeutralLandReachableByLand(player, column, row);

            if (!sameLandmass) {
                if (game.canBoatToNeutral(player, column, row)) {
                    const int index = column
                        + row * static_cast<int>(game.getMap().getWidth());

                    context_boat_available = true;
                    context_menu.open(index, GetMousePosition(),
                                      GetScreenWidth(), GetScreenHeight());
                    AudioManager::play(Sfx::ContextMenu);
                }
                return;
            }

            if (!playerHasNeutralFrontier()){
                return;
            }
            const float ratio =static_cast<float>(attack_percent) / 100.0f;
            game.setPlayerTarget(Target::land(), ratio);
            AudioManager::play(Sfx::Attack);
            return;
        }

        const int index =column + row * static_cast<int>(game.getMap().getWidth());
        context_boat_available = game.canTravelByWater(game.getPlayer(), cell.owner);
        context_menu.open(index, GetMousePosition(),GetScreenWidth(), GetScreenHeight());
        AudioManager::play(Sfx::ContextMenu);
        
        return;
    }
}

bool MainGameState::playerHasNeutralFrontier() const
{
    const Map& map = game.getMap();
    entt::entity player = game.getPlayer();

    const int width = static_cast<int>(map.getWidth());
    const int height = static_cast<int>(map.getHeight());

    const int dx[4] = { 0, 0, -1, 1 };
    const int dy[4] = { -1, 1, 0, 0 };

    for (const auto& cell : game.frontier(player)){
        for (int i = 0; i < 4; ++i){
            const int nx = cell.first + dx[i];
            const int ny = cell.second + dy[i];

            if (nx < 0 || ny < 0 || nx >= width || ny >= height){
                continue;
            }

            const TerritoryCell& neighbor = map.getCell(nx, ny);

            if (!neighbor.isWater && neighbor.owner == entt::null){
                return true;
            }
        }
    }

    return false;
}

bool MainGameState::playerIsAdjacentTo(entt::entity enemy) const
{
    if (enemy == entt::null) {
        return false;
    }

    const Map& map = game.getMap();
    entt::entity player = game.getPlayer();

    const int width = static_cast<int>(map.getWidth());
    const int height = static_cast<int>(map.getHeight());

    const int dx[4] = { 0, 0, -1, 1 };
    const int dy[4] = { -1, 1, 0, 0 };

    for (const auto& cell : game.frontier(player)){
        for (int i = 0; i < 4; ++i){
            const int nx = cell.first + dx[i];
            const int ny = cell.second + dy[i];

            if (nx < 0 || ny < 0 || nx >= width || ny >= height){
                continue;
            }

            if (map.getCell(nx, ny).owner == enemy){
                return true;
            }
        }
    }

    return false;
}

bool MainGameState::isCellAttackable(int column, int row) const
{
    const Map& map = game.getMap();
    const int width = static_cast<int>(map.getWidth());
    const int height = static_cast<int>(map.getHeight());

    if (column < 0 || row < 0 || column >= width || row >= height){
        return false;
    }

    const TerritoryCell& cell = map.getCell(column, row);
    entt::entity player = game.getPlayer();

    if (cell.isWater || cell.owner == player){
        return false;
    }

    //tierra
    if (cell.owner == entt::null){
        return playerHasNeutralFrontier();
    }

    //enemigo
    return playerIsAdjacentTo(cell.owner);
}

void MainGameState::executeContextDonation(){
    const int index = context_menu.getCellIndex();
    if (index < 0) {
        context_menu.close();
        return;
    }

    const int width = static_cast<int>(game.getMap().getWidth());
    const int column = index % width;
    const int row = index / width;

    const TerritoryCell& cell = game.getMap().getCell(column, row);

    entt::entity donador = game.getPlayer();
    entt::entity receiver = cell.owner;

    if (receiver == entt::null || receiver == donador) {
        context_menu.close();
        return;
    }

    //la cantidad donada es la misma destinada al ataque
    const std::size_t donadorTroops = game.troops(donador);
    const std::size_t amount = static_cast<std::size_t>(static_cast<float>(donadorTroops)* attack_percent / 100.0f);

    //con una tropa no se puede donar para no morir
    if (donadorTroops <= 1 || amount == 0 || amount > donadorTroops) {
        context_menu.close();
        return;
    }

    game.setTroops(donador, game.troops(donador) - amount);
    //no se limita al máximo ni se redondea
    game.setTroops(receiver, game.troops(receiver) + amount);
    context_menu.close();
}

void MainGameState::executeContextAlliance(){
    const int index = context_menu.getCellIndex();
    if (index < 0) {
        context_menu.close();
        return;
    }

    const int width = static_cast<int>(game.getMap().getWidth());
    const int column = index % width;
    const int row = index / width;

    const TerritoryCell& cell = game.getMap().getCell(column, row);

    entt::entity player = game.getPlayer();
    entt::entity target = cell.owner;

    if (target == entt::null || target == player) {
        context_menu.close();
        return;
    }

    //un bot tarda aprox 1 seg en responder
    const bool sent = game.getAlliances().sendRequest(
        player,
        target,
        game.getTime(),
        game.getTime() + 1.0f);

    if (sent) {
        showAllianceToast("Solicitud enviada a " + game.info(target).name);
    }

    context_menu.close();
}

//calcula la posicion para los botones de + y -
void MainGameState::updateZoomButtonsLayout(){
    constexpr float size = 56.0f;
    constexpr float gap = 10.0f;
    constexpr float margin = 24.0f;
    constexpr float y = 384.0f;

    const float right =static_cast<float>(GetScreenWidth()) - margin;
    const float x = right - size;

    zoom_plus_rect  = Rectangle{x, y, size, size};
    zoom_minus_rect = Rectangle{x, y + size + gap, size, size};
}

//input de + y -
bool MainGameState::handleZoomButtonsInput(){
    updateZoomButtonsLayout();

    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        return false;
    }

    const Vector2 mouse = GetMousePosition();

    if (CheckCollisionPointRec(mouse, zoom_plus_rect)) {
        applyZoomStep(1.0f);
        return true;
    }

    if (CheckCollisionPointRec(mouse, zoom_minus_rect)) {
        applyZoomStep(-1.0f);
        return true;
    }

    return false;
}

void MainGameState::updateAlliancePanelLayout(){
    constexpr float panelW = 330.0f;
    constexpr float panelH = 112.0f;
    constexpr float margin = 24.0f;

    const float x = std::max(8.0f,static_cast<float>(GetScreenWidth()) - panelW - margin);
    const float y = 260.0f;

    alliance_panel_rect = Rectangle{ x, y, panelW, panelH };

    constexpr float buttonW = 138.0f;
    constexpr float buttonH = 28.0f;
    const float buttonY = y + 48.0f;

    alliance_accept_rect =Rectangle{ x + 14.0f, buttonY, buttonW, buttonH };
    alliance_reject_rect =Rectangle{ x + panelW - 14.0f - buttonW, buttonY, buttonW, buttonH };
}

bool MainGameState::handleAlliancePanelInput(){
    entt::entity player = game.getPlayer();
    entt::entity requester = entt::null;
    float expiresAt = 0.0f;

    if (!game.getAlliances().firstPendingTo(player, requester, expiresAt)){
        return false;
    }

    updateAlliancePanelLayout();

    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){
        return false;
    }

    const Vector2 mouse = GetMousePosition();

    if (CheckCollisionPointRec(mouse, alliance_accept_rect)){
        game.getAlliances().accept(player, requester, game.getTime());
        showAllianceToast("Alianza aceptada con " + game.info(requester).name);
        return true;
    }

    if (CheckCollisionPointRec(mouse, alliance_reject_rect)){
        game.getAlliances().reject(player, requester, game.getTime());
        showAllianceToast("Alianza rechazada con " + game.info(requester).name);
        return true;
    }

    //ell click dentro del panel no afecta a la jugabilidad
    if (CheckCollisionPointRec(mouse, alliance_panel_rect)){
        return true;
    }

    return false;
}

//dibuja los botones
void MainGameState::renderZoomButtons(){
    updateZoomButtonsLayout();

    const Vector2 mouse = GetMousePosition();

    auto drawButton = [&](Rectangle rect, const char* sprite){
        const bool hover = CheckCollisionPointRec(mouse, rect);

        DrawRectangleRounded(
            rect,
            0.20f,
            8,
            hover ? Color{55, 70, 85, 245} : Color{40, 46, 56, 245});

        DrawRectangleRoundedLines(rect, 0.20f, 8, GRAY);

        const float iconSize = rect.width * 0.62f;

        const Rectangle icon{
            rect.x + (rect.width - iconSize) / 2.0f,
            rect.y + (rect.height - iconSize) / 2.0f,
            iconSize,
            iconSize
        };

        drawSpriteInRect(sprite, icon, WHITE);
    };

    drawButton(zoom_minus_rect, UiSprites::ZoomOut);
    drawButton(zoom_plus_rect,  UiSprites::ZoomIn);
}

void MainGameState::renderAlliancePanel()
{
    entt::entity player = game.getPlayer();
    entt::entity requester = entt::null;
    float expiresAt = 0.0f;

    if (!game.getAlliances().firstPendingTo(player, requester, expiresAt)){
        return;
    }

    updateAlliancePanelLayout();

    const Vector2 mouse = GetMousePosition();
    const float remaining = std::max(0.0f, expiresAt - game.getTime());
    const float ratio = std::max(0.0f, std::min(1.0f, remaining / 15.0f));
    const std::size_t pending = game.getAlliances().countPendingTo(player);

    //panel
    DrawRectangleRounded(Rectangle{ alliance_panel_rect.x + 2.0f,alliance_panel_rect.y + 2.0f,alliance_panel_rect.width,alliance_panel_rect.height },0.08f, 8, Fade(BLACK, 0.35f));
    DrawRectangleRounded(alliance_panel_rect, 0.08f, 8, Color{30, 34, 42, 245});
    DrawRectangleRoundedLines(alliance_panel_rect, 0.08f, 8, GRAY);

    //texto del panel
    DrawText(game.info(requester).name.c_str(),static_cast<int>(alliance_panel_rect.x + 14.0f),static_cast<int>(alliance_panel_rect.y + 10.0f),18, RAYWHITE);
    DrawText("quiere aliarse contigo",static_cast<int>(alliance_panel_rect.x + 14.0f),static_cast<int>(alliance_panel_rect.y + 30.0f),14, LIGHTGRAY);
    DrawText(TextFormat("%.0f s", remaining),static_cast<int>(alliance_panel_rect.x + alliance_panel_rect.width - 52.0f),static_cast<int>(alliance_panel_rect.y + 30.0f),14, LIGHTGRAY);

    //botones
    const bool hoverAccept =CheckCollisionPointRec(mouse, alliance_accept_rect);
    const bool hoverReject =CheckCollisionPointRec(mouse, alliance_reject_rect);
    DrawRectangleRec(alliance_accept_rect,hoverAccept ? Color{45, 120, 60, 255} : Color{40, 70, 50, 255});
    DrawRectangleLinesEx(alliance_accept_rect, 1.0f, GRAY);
    const char* acceptText = "Aceptar";
    DrawText(acceptText,static_cast<int>(alliance_accept_rect.x+ (alliance_accept_rect.width- MeasureText(acceptText, 16)) / 2.0f),static_cast<int>(alliance_accept_rect.y + 6.0f),16, RAYWHITE);
    DrawRectangleRec(alliance_reject_rect,hoverReject ? Color{150, 55, 55, 255} : Color{80, 42, 42, 255});
    DrawRectangleLinesEx(alliance_reject_rect, 1.0f, GRAY);
    const char* rejectText = "Rechazar";
    DrawText(rejectText,static_cast<int>(alliance_reject_rect.x+ (alliance_reject_rect.width- MeasureText(rejectText, 16)) / 2.0f),static_cast<int>(alliance_reject_rect.y + 6.0f),16, RAYWHITE);

    //tiempo
    const Rectangle bar{
        alliance_panel_rect.x + 14.0f,
        alliance_panel_rect.y + 86.0f,
        alliance_panel_rect.width - 28.0f,
        6.0f
    };

    DrawRectangleRec(bar, Color{20, 24, 30, 255});

    Rectangle fill = bar;
    fill.width *= ratio;
    DrawRectangleRec(fill, Color{220, 180, 60, 255});

    //cola de solicitudes
    if (pending > 1){
        DrawText(TextFormat("Pendientes: %d", static_cast<int>(pending)),static_cast<int>(alliance_panel_rect.x + 14.0f),static_cast<int>(alliance_panel_rect.y + 96.0f),12, GRAY);
    }
}

void MainGameState::showAllianceToast(const std::string& message){
    alliance_toast = message;
    alliance_toast_timer = 3.0f;
}

//para dibujar el mensaje de aviso
void MainGameState::renderAllianceToast()
{
    if (alliance_toast_timer <= 0.0f || alliance_toast.empty()) {
        return;
    }

    const int screenWidth = GetScreenWidth();
    const int screenHeight = GetScreenHeight();

    const int fontSize = 18;
    const int textWidth = MeasureText(alliance_toast.c_str(), fontSize);

    const float width = static_cast<float>(textWidth + 28);
    const float height = 34.0f;

    const Rectangle rect{
        (static_cast<float>(screenWidth) - width) / 2.0f,
        static_cast<float>(screenHeight) - 110.0f,
        width,
        height
    };

    const float alpha = std::max(0.0f, std::min(1.0f, alliance_toast_timer));

    DrawRectangleRounded(rect, 0.25f, 8, Fade(BLACK, 0.65f * alpha));
    DrawRectangleRoundedLines(rect, 0.25f, 8, Fade(GRAY, alpha));
    DrawText(alliance_toast.c_str(),static_cast<int>(rect.x + (rect.width - textWidth) / 2.0f),static_cast<int>(rect.y + (rect.height - fontSize) / 2.0f),fontSize,Fade(RAYWHITE, alpha));
}

void MainGameState::executeContextBoat(){
    const int index = context_menu.getCellIndex();
    if (index < 0) {
        context_menu.close();
        return;
    }

    const int width = static_cast<int>(game.getMap().getWidth());
    const int column = index % width;
    const int row = index / width;

    if (column < 0 || row < 0
        || column >= width
        || row >= static_cast<int>(game.getMap().getHeight())) {
        context_menu.close();
        return;
    }

    const TerritoryCell& cell = game.getMap().getCell(column, row);
    entt::entity player = game.getPlayer();
    const unsigned long boatTroops = static_cast<unsigned long>(
        static_cast<float>(game.troops(player))
        * static_cast<float>(attack_percent) / 100.0f);

    const bool launched = cell.owner != entt::null
        ? game.spawnBoat(player, cell.owner, boatTroops)
        : game.spawnBoatToNeutral(player, column, row, boatTroops);

    if (launched) {
        AudioManager::play(Sfx::ContextMenu);
        // Se mantiene el menú abierto para poder lanzar varios barcos
        // contra el mismo enemigo o isla sin volver a abrirlo.
        return;
    }

    context_menu.close();
}

void MainGameState::executeContextAttack()
{
    const int index = context_menu.getCellIndex();
    if (index < 0) {
        context_menu.close();
        return;
    }

    const int width = static_cast<int>(game.getMap().getWidth());
    const int column = index % width;
    const int row = index / width;

    if (attack_percent <= 0 || !isCellAttackable(column, row)){
        context_menu.close();
        return;
    }

    const TerritoryCell& cell = game.getMap().getCell(column, row);
    const float ratio = static_cast<float>(attack_percent) / 100.0f;

    //si ya hay un ataque en curso se cancela
    if (!game.attack(game.getPlayer()).target.isNone()){
        game.cancelPlayerAttack();
    }

    if (cell.owner == entt::null){
        game.setPlayerTarget(Target::land(), ratio);
        AudioManager::play(Sfx::Attack);
    }
    else if (cell.owner != game.getPlayer()){
        game.setPlayerTarget(Target::enemy(cell.owner), ratio);
        AudioManager::play(Sfx::Attack);
    }

    context_menu.close();
}

void MainGameState::update(float deltaTime)
{
    if (show_quit_confirm || show_pause) return;

    game.update(deltaTime);
    if (game.isOver()) game_over_timer += deltaTime;

    //avisosde alianza que se generan en el main
    std::vector<Match::AllianceEvent> events;
    game.takeAllianceEvents(events);

    for (const Match::AllianceEvent& event : events){
        switch (event.type){
            case Match::AllianceEvent::Type::Accepted:
                showAllianceToast(event.otherName + " ha aceptado la alianza");
                break;
            case Match::AllianceEvent::Type::Rejected:
                showAllianceToast(event.otherName + " ha rechazado la alianza");
                break;
            case Match::AllianceEvent::Type::Broken:
                showAllianceToast("Alianza rota con " + event.otherName);
                break;
        }
    }

    if (alliance_toast_timer > 0.0f)
    {
        alliance_toast_timer = std::max(0.0f, alliance_toast_timer - deltaTime);
    }

    //el sonido de fin de partida suena una sola vez al aparecer la pantalla
    if (!end_sound_played) {
        if (game.isOver()) {
            AudioManager::play(Sfx::GameOver);
            end_sound_played = true;
        } else if (game.getWinner() != entt::null) {
            AudioManager::play(Sfx::Winner);
            end_sound_played = true;
        }
    }
}

void MainGameState::render()
{
    BeginDrawing();
    ClearBackground(Color{24, 29, 36, 255});

    const int screenWidth = GetScreenWidth();
    const int screenHeight = GetScreenHeight();
    const Map& map = game.getMap();
    entt::entity player = game.getPlayer();
    //entt::entity bot = (entt::entity )game.getNations()[1];
    const bool gameOver = game.isOver();
    const auto winner = game.getWinner();
    renderMap();

    {
        const std::vector<entt::entity> entities = game.getNations();
        // Las estadísticas (centroide/tamaño de etiqueta) solo se recalculan si el
        // mapa ha cambiado y como mucho cada STATS_REFRESH segundos.
        static StatsCache cache;
        const double now = GetTime();
        if (cache.generation != game.getMapGeneration()
            || (cache.version != game.getMapVersion() && now - cache.time >= STATS_REFRESH))
        {
            cache.stats = collectTerritoryStats(map, entities);
            cache.generation = game.getMapGeneration();
            cache.version = game.getMapVersion();
            cache.time = now;
        }
        const std::unordered_map<entt::entity, TerritoryStats>& stats = cache.stats;

        entt::entity leader = entt::null;
        if (!entities.empty()){
            leader = *std::max_element(
                entities.begin(),
                entities.end(),
                [this](entt::entity a, entt::entity b)
                {
                    if (game.cellCount(a) != game.cellCount(b)){
                        return game.cellCount(a) < game.cellCount(b);
                    }

                    return game.info(a).name > game.info(b).name;
                });
        }

        std::vector<TerritoryLabel> labels;
        labels.reserve(entities.size());
        const TerritoryStats empty;
        for (entt::entity entity : entities){
            const auto it = stats.find(entity);
            const bool isAlly = game.getAlliances().areAllied(player, entity);
            const bool isLeader =leader != entt::null && entity == leader && game.cellCount(entity) > 0;
            labels.push_back(buildLabel(game, 
                map,
                entity,
                it != stats.end() ? it->second : empty,
                map_camera,
                isAlly,
                isLeader
            ));
        }

        // Solo se muestran las etiquetas que caen dentro de la pantalla.
        const Rectangle screenBounds{
            0.0f, 0.0f,
            static_cast<float>(screenWidth),
            static_cast<float>(screenHeight)
        };
        for (TerritoryLabel& label : labels)
        {
            if (label.visible && !CheckCollisionRecs(label.rect, screenBounds))
            {
                label.visible = false;
            }
        }

        separateLabels(labels, screenBounds);
        for (const TerritoryLabel& label : labels)
        {
            drawTerritoryLabel(label);
        }
    }

    if (game.getPhase() == GamePhase::SPAWN) {
        int previewIdx = game.getSpawnPreview();
        if (previewIdx >= 0) {
            int cx = previewIdx % map.getWidth();
            int cy = previewIdx / map.getWidth();

            Color previewColor = game.info(player).color;
            previewColor.a = 150;

            BeginMode2D(map_camera);
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    unsigned long px = cx + dx;
                    unsigned long py = cy + dy;
                    if (px >= 0 && px < map.getWidth() && py >= 0 && py < map.getHeight()) {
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

    // El HUD se dibuja después del mapa para quedar siempre por encima de la cámara.
    DrawRectangle(0, 0, screenWidth, 108, Color{31, 38, 47, 255});
    if (game.getPhase() == GamePhase::SPAWN) {
        float timer = game.getSpawnTimer();

        const char* title = "ELIGE TU PUNTO DE PARTIDA";
        DrawText(title, (screenWidth - MeasureText(title, 30)) / 2, 20, 30, RAYWHITE);
        if (timer>=11.0f){
        } else{
            int timeLeft = static_cast<int>(timer);
            std::string clock = TextFormat("El juego comienza en: %d s", timeLeft);
            DrawText(clock.c_str(), (screenWidth - MeasureText(clock.c_str(), 24)) / 2, 60, 24, LIGHTGRAY);
        }
    } else{
        const char* title = "CONQUISTA EL MAPA";
        DrawText(title, (screenWidth - MeasureText(title, 30)) / 2, 10, 30, RAYWHITE);
        const int totalSeconds = static_cast<int>(game.getTime());
        const std::string clock = TextFormat("%02d:%02d", totalSeconds / 60, totalSeconds % 60);
        DrawText(clock.c_str(), (screenWidth - MeasureText(clock.c_str(), 24)) / 2, 55, 24, LIGHTGRAY);
    }

    if (game.getPhase() == GamePhase::PLAYING) {
        const std::vector<entt::entity> entities = game.getNations();
        const std::size_t bots =entities.empty() ? 0 : entities.size() - 1;
        const std::size_t humans = entities.size() - bots;
        const std::size_t landCells = game.getLandCellCount();
        const float playerPercent =landCells == 0? 0.0f: 100.0f * static_cast<float>(game.cellCount(player))/ static_cast<float>(landCells);
        const float interest = game.getInterest(player) * 100.0f;
        drawLeaderboard(game, entities, player, screenWidth);
        drawMatchStats(humans, bots, playerPercent, interest, screenWidth);

        const Rectangle slider = getAttackSliderBounds();
        const float sliderRatio = static_cast<float>(attack_percent) / 100.0f;
        const Color playerColor = game.info(player).color;

        DrawRectangleRounded(slider, 0.5f, 8, Color{24, 29, 36, 255});
        if (sliderRatio > 0.0f)
        {
            Rectangle fill = slider;
            fill.width = slider.width * sliderRatio;
            DrawRectangleRounded(fill, 0.5f, 8, playerColor);
        }

        const float knobX = slider.x + slider.width * sliderRatio;
        DrawCircle(static_cast<int>(knobX),
                static_cast<int>(slider.y + slider.height / 2.0f),
                slider.height * 0.62f, RAYWHITE);

        const std::size_t attackTroops = static_cast<std::size_t>(
            static_cast<float>(game.troops(player)) * sliderRatio);
        const char* sliderLabel = TextFormat("%d%% (%d)", attack_percent,
                                            static_cast<int>(attackTroops));

        const int labelFontSize = 20;
        const int labelWidth = MeasureText(sliderLabel, labelFontSize);
        const int playerLuminance =
            (299 * static_cast<int>(playerColor.r)
            + 587 * static_cast<int>(playerColor.g)
            + 114 * static_cast<int>(playerColor.b)) / 1000;
        const Color labelColor =
            (sliderRatio >= 0.5f && playerLuminance > 140) ? Color{20, 24, 30, 255}
                                                        : RAYWHITE;
        DrawText(sliderLabel,
                static_cast<int>(slider.x + (slider.width - labelWidth) / 2.0f),
                static_cast<int>(slider.y + (slider.height - labelFontSize) / 2.0f),
                labelFontSize, labelColor);
    }

   
    if (game.getPhase() == GamePhase::PLAYING && !gameOver && winner == entt::null && context_menu.isOpen()){
        const int index = context_menu.getCellIndex();
        const int width = static_cast<int>(map.getWidth());
        const int column = index % width;
        const int row = index / width;

        if (column >= 0 && row >= 0 && column < static_cast<int>(map.getWidth()) && row < static_cast<int>(map.getHeight())){
            const TerritoryCell& cell = map.getCell(column, row);
            entt::entity targetEntity = cell.owner;
            std::string title =(targetEntity == entt::null) ? "Tierra": game.info(targetEntity).name;

            const AllianceManager& alliances = game.getAlliances();
            const bool alreadyAllied =targetEntity != entt::null && alliances.areAllied(player, targetEntity);
            const bool pending =targetEntity != entt::null && alliances.hasPendingFrom(player, targetEntity);
            const float cooldown =targetEntity != entt::null? alliances.cooldownRemaining(player, targetEntity, game.getTime()): 0.0f;

            const bool canAlly =targetEntity != entt::null&& targetEntity != player&& !alreadyAllied&& !pending&& cooldown <= 0.0f;

            std::string allyLabel = "Alianza";
            if (alreadyAllied) {
                allyLabel = "Ya aliados";
            }
            else if (pending) {
                allyLabel = "Solicitud enviada";
            }
            else if (cooldown > 0.0f){
                allyLabel = TextFormat("Espera %d s", static_cast<int>(std::ceil(cooldown)));
            }

            const std::size_t donadorTroops = game.troops(player);
            const std::size_t donation = static_cast<std::size_t>(static_cast<float>(donadorTroops)* attack_percent / 100.0f);
            //con una tropa no se puede donar para no morir
            const bool canDonate =cell.owner != entt::null && cell.owner != player&& donadorTroops > 1 && donation > 0;
            const bool canAttack =(attack_percent > 0) && isCellAttackable(column, row);
            const int attackTroops = static_cast<int>(static_cast<float>(game.troops(player)) * attack_percent / 100.0f);
            const bool canAttackByBoat = context_boat_available;
            context_menu.render(title.c_str(),attack_percent,attackTroops,canAttack,canAttackByBoat,canDonate ? static_cast<int>(donation) : 0,canAlly, allyLabel.c_str());
        }
    }

    renderAlliancePanel();
    if (!gameOver && winner == entt::null) {
        renderZoomButtons();
        renderKeyHints();
    }
    renderAllianceToast();

    if (gameOver)
    {
        DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.75f));

        const char* title = "GAME OVER";
        const int titleSize = 96;
        DrawText(title, (screenWidth - MeasureText(title, titleSize)) / 2,
                 screenHeight / 2 - 120, titleSize, Color{235, 65, 75, 255});

        const int seconds = static_cast<int>(game.getTime());
        const char* survived = TextFormat("Has sobrevivido %02d:%02d",
                                          seconds / 60, seconds % 60);
        DrawText(survived, (screenWidth - MeasureText(survived, 30)) / 2,
                 screenHeight / 2 - 4, 30, LIGHTGRAY);

        if (game_over_timer >= GAME_OVER_INPUT_DELAY
            && std::fmod(game_over_timer, 1.0f) < 0.5f)
        {
            const char* hint = "Pulsa cualquier tecla para volver al menu";
            DrawText(hint, (screenWidth - MeasureText(hint, 26)) / 2,
                     screenHeight / 2 + 70, 26, RAYWHITE);
        }
    }
    else if(winner != entt::null){
        DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.68f));
        const auto result = TextFormat("GANADOR: %s", game.info(winner).name.c_str());
        DrawText(result, (screenWidth - MeasureText(result, 54)) / 2, screenHeight / 2 - 60, 54, GOLD);
        DrawText(result, (screenWidth - MeasureText(result, 54)) / 2,
                 screenHeight / 2 - 60, 54, GOLD);
    }

    if (show_pause) {
        renderPause();
    }

    if (show_quit_confirm) {
        renderQuitConfirm();
    }

    //se dibuja la interfaz de debug
    if (debug_overlay.isVisible()) {
        rlImGuiBegin();
        debug_overlay.draw(game, config, GetFrameTime());
        rlImGuiEnd();
    }

    EndDrawing();
}

void MainGameState::renderMap()
{
    const Map& map = game.getMap();
    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());
    const std::vector<TerritoryCell>& cells = map.getCells();

    const bool requires_rebuild = !map_texture_ready
        || map_texture.texture.width != columns
        || map_texture.texture.height != rows
        || map_generation_seen != game.getMapGeneration();

    if (requires_rebuild)
    {
        if (map_texture_ready)
        {
            UnloadRenderTexture(map_texture);
        }

        map_texture = LoadRenderTexture(columns, rows);
        SetTextureFilter(map_texture.texture, TEXTURE_FILTER_POINT);
        map_texture_ready = true;
        map_generation_seen = game.getMapGeneration();
        game.takeChangedCells(changed_cells_buffer);
        changed_cells_buffer.clear();

        BeginTextureMode(map_texture);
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
        // Solo se repintan las celdas que Game ha marcado como cambiadas
        game.takeChangedCells(changed_cells_buffer);
        if (!changed_cells_buffer.empty())
        {
            BeginTextureMode(map_texture);
            for (const std::size_t index : changed_cells_buffer)
            {
                const int column = static_cast<int>(index % map.getWidth());
                const int row = static_cast<int>(index / map.getWidth());
                DrawRectangle(column, row, 1, 1, cellColor(game, cells[index]));
            }
            EndTextureMode();
            changed_cells_buffer.clear();
        }
    }

    map_camera = buildMapCamera();
    BeginMode2D(map_camera);
    DrawTexturePro(
        map_texture.texture,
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
        drawBoatTroops(boat, position, map_camera);
    }
}

Rectangle MainGameState::getMapBounds() const
{
    const float availableWidth = static_cast<float>(std::max(1, GetScreenWidth() - 48));
    const float availableHeight = static_cast<float>(std::max(1, GetScreenHeight() - 212));
    const Map& map = game.getMap();
    const float mapColumns = static_cast<float>(map.getWidth());
    const float mapRows = static_cast<float>(map.getHeight());
    const float cellSize = std::min(availableWidth / mapColumns,
                                   availableHeight / mapRows);
    const float mapWidth = cellSize * mapColumns;
    const float mapHeight = cellSize * mapRows;

    return Rectangle{
        24.0f + (availableWidth - mapWidth) / 2.0f,
        124.0f + (availableHeight - mapHeight) / 2.0f,
        mapWidth,
        mapHeight
    };
}

Camera2D MainGameState::buildMapCamera() const
{
    const Rectangle bounds = getMapBounds();
    const Map& map = game.getMap();

    Camera2D camera{};
    camera.offset = Vector2{
        bounds.x + bounds.width / 2.0f,
        bounds.y + bounds.height / 2.0f
    };
    camera.target = Vector2{
        static_cast<float>(map.getWidth()) / 2.0f + camera_pan.x,
        static_cast<float>(map.getHeight()) / 2.0f + camera_pan.y
    };
    camera.rotation = 0.0f;
    const float fitZoom = std::min(
        bounds.width / static_cast<float>(map.getWidth()),
        bounds.height / static_cast<float>(map.getHeight()));
    camera.zoom = fitZoom * camera_zoom;
    return camera;
}

Rectangle MainGameState::getAttackSliderBounds() const
{
    const float width = std::min(460.0f, static_cast<float>(GetScreenWidth()) - 96.0f);
    const float height = 34.0f;
    return Rectangle{
        (static_cast<float>(GetScreenWidth()) - width) / 2.0f,
        static_cast<float>(GetScreenHeight()) - 52.0f,
        width,
        height
    };
}

std::pair<int, int> MainGameState::getCellCoordinates(Vector2 position) const
{
    // La cámara del mapa define la conversión de pantalla a celdas.
    const Vector2 world = GetScreenToWorld2D(position, buildMapCamera());
    const Map& map = game.getMap();

    if (world.x < 0.0f || world.y < 0.0f
        || world.x >= static_cast<float>(map.getWidth())
        || world.y >= static_cast<float>(map.getHeight()))
    {
        return {-1, -1};
    }

    return {static_cast<int>(world.x), static_cast<int>(world.y)};
}