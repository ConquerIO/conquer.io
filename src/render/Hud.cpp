#include "render/Hud.hpp"
#include "services/Localization.hpp"
#include "services/LocalizationKeys.hpp"
#include "ui/UiSprites.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

namespace
{

std::string formatClock(int totalSeconds)
{
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "%02d:%02d", totalSeconds / 60, totalSeconds % 60);
    return buffer;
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

// Celda propia más cercana a (startColumn, startRow), buscando en espiral solo
// dentro de la caja del territorio (fuera no puede haber celdas de `owner`).
bool findOwnedCellNear(const Map& map, entt::entity owner, const TerritoryStats& box,
                       int startColumn, int startRow, int& outColumn, int& outRow){
    const int maxRadius = std::max({std::abs(startColumn - box.minColumn), std::abs(box.maxColumn - startColumn),
                                    std::abs(startRow - box.minRow), std::abs(box.maxRow - startRow)});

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
                if (column < box.minColumn || row < box.minRow || column > box.maxColumn || row > box.maxRow) {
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





//esta lo que haces es ir calculando el tamaño del territiorio para ajustar el texto cada vez que se aumenta o disminuye el territorio
TerritoryLabel buildLabel(const Match& game, const Map& map, entt::entity owner, const TerritoryStats& stats, const Camera2D& camera, bool isAlly, bool isLeader, Hud::LabelAnchor& cached){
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

    //si no es del owner se busca la mas proxima; el resultado se reutiliza
    //mientras el centroide no cambie de celda y el ancla siga siendo suya
    if (map.getCell(static_cast<std::size_t>(anchorColumn), static_cast<std::size_t>(anchorRow)).owner != owner){
        const int width = static_cast<int>(map.getWidth());
        const int centroid = centroidRow * width + centroidColumn;
        if (cached.centroid == centroid && cached.anchor >= 0
            && map.getCellFromIndex(static_cast<std::size_t>(cached.anchor)).owner == owner) {
            anchorColumn = cached.anchor % width;
            anchorRow = cached.anchor / width;
        } else {
            findOwnedCellNear(map, owner, stats, centroidColumn, centroidRow, anchorColumn, anchorRow);
            cached.centroid = centroid;
            cached.anchor = anchorRow * width + anchorColumn;
        }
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
            UiSprites::drawInRect(
                UiSprites::Crown,
                Rectangle{iconX, iconY, iconSize, iconSize},
                WHITE);

            iconX += iconSize + ALLY_ICON_GAP;
        }
        
        if (label.allied){
            UiSprites::drawInRect(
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
    const std::string leaderboardTitle = Loc::tr(LocKey::Hud::Leaderboard);
    DrawText(leaderboardTitle.c_str(),static_cast<int>(panelX + 10.0f),static_cast<int>(panelY + 6.0f),14, LIGHTGRAY);

    const std::string pointsHeader = Loc::tr(LocKey::Hud::Points);
    DrawText(pointsHeader.c_str(),static_cast<int>(panelX + panelW - 10.0f- MeasureText(pointsHeader.c_str(), 12)),static_cast<int>(panelY + 8.0f),12, GRAY);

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
            UiSprites::drawInRect(UiSprites::Crown,Rectangle{nameX, row.y + 3.0f, 18.0f, 18.0f},WHITE);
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
    const std::string statsTitle = Loc::tr(LocKey::Hud::Stats);
    DrawText(statsTitle.c_str(),static_cast<int>(panelX + 10.0f),static_cast<int>(panelY + 6.0f),14, LIGHTGRAY);

    const char* labelKeys[4] = {
        LocKey::Hud::Humans,
        LocKey::Hud::Bots,
        LocKey::Hud::Territory,
        LocKey::Hud::Interest
    };

    const std::string values[4] = {
        TextFormat("%d", static_cast<int>(humans)),
        TextFormat("%d", static_cast<int>(bots)),
        TextFormat("%.1f %%", playerTerritoryPercent),
        TextFormat("%.1f %%/s", interest)
    };

    float rowY = panelY + 34.0f;

    for (int i = 0; i < 4; ++i){
        const std::string label = Loc::tr(labelKeys[i]);
        DrawText(label.c_str(),static_cast<int>(panelX + 10.0f),static_cast<int>(rowY),14, LIGHTGRAY);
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

void Hud::drawTerritoryLabels(const Match& game, const Camera2D& camera, int screenWidth, int screenHeight)
{
    const Map& map = game.getMap();
    const entt::entity player = game.getPlayer();

    const std::vector<entt::entity> entities = game.getNations();

    // Una partida nueva reutiliza ids de entidad: las anclas guardadas no valen
    if (anchors_generation != game.getMapGeneration()) {
        anchors.clear();
        anchors_generation = game.getMapGeneration();
    }

    entt::entity leader = entt::null;
    if (!entities.empty()){
        leader = *std::max_element(
            entities.begin(),
            entities.end(),
            [&game](entt::entity a, entt::entity b)
            {
                if (game.cellCount(a) != game.cellCount(b)){
                    return game.cellCount(a) < game.cellCount(b);
                }

                return game.info(a).name > game.info(b).name;
            });
    }

    std::vector<TerritoryLabel> labels;
    labels.reserve(entities.size());
    for (entt::entity entity : entities){
        // Caja y centroide del territorio, mantenidos al cambiar cada celda
        const TerritoryShape& shape = game.registry().get<TerritoryShape>(entity);
        TerritoryStats stats;
        stats.cells = static_cast<std::size_t>(shape.cells);
        stats.columnSum = static_cast<double>(shape.columnSum);
        stats.rowSum = static_cast<double>(shape.rowSum);
        stats.minColumn = shape.minColumn;
        stats.maxColumn = shape.maxColumn;
        stats.minRow = shape.minRow;
        stats.maxRow = shape.maxRow;

        const bool isAlly = game.getAlliances().areAllied(player, entity);
        const bool isLeader =leader != entt::null && entity == leader && game.cellCount(entity) > 0;
        labels.push_back(buildLabel(game, 
            map,
            entity,
            stats,
            camera,
            isAlly,
            isLeader,
            anchors[entity]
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

void Hud::drawTopBar(const Match& game, int screenWidth) const
{
    DrawRectangle(0, 0, screenWidth, 108, Color{31, 38, 47, 255});
    if (game.getPhase() == GamePhase::SPAWN) {
        float timer = game.getSpawnTimer();

        const std::string title = Loc::tr(LocKey::Hud::SpawnTitle);
        DrawText(title.c_str(), (screenWidth - MeasureText(title.c_str(), 30)) / 2, 20, 30, RAYWHITE);
        if (timer>=11.0f){
        } else{
            int timeLeft = static_cast<int>(timer);
            const std::string clock = Loc::fmt(LocKey::Hud::SpawnStartsIn,
                                               {{"seconds", std::to_string(timeLeft)}});
            DrawText(clock.c_str(), (screenWidth - MeasureText(clock.c_str(), 24)) / 2, 60, 24, LIGHTGRAY);
        }
    } else{
        const std::string title = Loc::tr(LocKey::Hud::PlayingTitle);
        DrawText(title.c_str(), (screenWidth - MeasureText(title.c_str(), 30)) / 2, 10, 30, RAYWHITE);
        const int totalSeconds = static_cast<int>(game.getTime());
        const std::string clock = formatClock(totalSeconds);
        DrawText(clock.c_str(), (screenWidth - MeasureText(clock.c_str(), 24)) / 2, 55, 24, LIGHTGRAY);
    }
}

void Hud::drawPlayingPanels(const Match& game, int screenWidth) const
{
    const entt::entity player = game.getPlayer();
    const std::vector<entt::entity> entities = game.getNations();
    const std::size_t bots =entities.empty() ? 0 : entities.size() - 1;
    const std::size_t humans = entities.size() - bots;
    const std::size_t landCells = game.getLandCellCount();
    const float playerPercent =landCells == 0? 0.0f: 100.0f * static_cast<float>(game.cellCount(player))/ static_cast<float>(landCells);
    const float interest = game.getInterest(player) * 100.0f;
    drawLeaderboard(game, entities, player, screenWidth);
    drawMatchStats(humans, bots, playerPercent, interest, screenWidth);
}

void Hud::drawAttackSlider(const Match& game, Rectangle slider, int attackPercent) const
{
    const entt::entity player = game.getPlayer();
    const float sliderRatio = static_cast<float>(attackPercent) / 100.0f;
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
    const char* sliderLabel = TextFormat("%d%% (%d)", attackPercent,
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

    if (game.maxAttackRatio() < 1.0f) {
        const int seconds = static_cast<int>(std::ceil(std::max(0.0f, ATTACK_CAP_DURATION - game.getTime())));
        const std::string text = Loc::fmt(LocKey::Hud::AttackCap,{{"seconds", std::to_string(seconds)}});

        const int fontSize = 16;
        const int textWidth = MeasureText(text.c_str(), fontSize);
        const int padding = 10;

        const Rectangle pill{
            slider.x + (slider.width - textWidth) / 2.0f - padding,
            slider.y - 32.0f,
            static_cast<float>(textWidth + padding * 2),
            24.0f
        };

        DrawRectangleRounded(pill, 0.5f, 8, Color{24, 29, 36, 220});
        DrawRectangleRoundedLines(pill, 0.5f, 8, Color{70, 90, 105, 255});
        DrawText(text.c_str(),static_cast<int>(pill.x + padding),static_cast<int>(pill.y + (pill.height - fontSize) / 2.0f),fontSize, RAYWHITE);
    }
}

void Hud::drawEndScreen(const Match& game, float gameOverTimer, int screenWidth, int screenHeight) const
{
    const bool gameOver = game.isOver();
    const entt::entity winner = game.getWinner();

    if (gameOver)
    {
        DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.75f));

        const std::string title = Loc::tr(LocKey::Hud::GameOver);
        const int titleSize = 96;
        DrawText(title.c_str(), (screenWidth - MeasureText(title.c_str(), titleSize)) / 2,
                 screenHeight / 2 - 120, titleSize, Color{235, 65, 75, 255});

        const int seconds = static_cast<int>(game.getTime());
        const std::string survived = Loc::fmt(LocKey::Hud::Survived,
                                              {{"time", formatClock(seconds)}});
        DrawText(survived.c_str(), (screenWidth - MeasureText(survived.c_str(), 30)) / 2,
                 screenHeight / 2 - 4, 30, LIGHTGRAY);

        if (gameOverTimer >= GAME_OVER_INPUT_DELAY
            && std::fmod(gameOverTimer, 1.0f) < 0.5f)
        {
            const std::string hint = Loc::tr(LocKey::Hud::ReturnHint);
            DrawText(hint.c_str(), (screenWidth - MeasureText(hint.c_str(), 26)) / 2,
                     screenHeight / 2 + 70, 26, RAYWHITE);
        }
    }
    else if(winner != entt::null){
        DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.68f));
        const std::string result = Loc::fmt(LocKey::Hud::Winner,
                                            {{"name", game.info(winner).name}});
        DrawText(result.c_str(), (screenWidth - MeasureText(result.c_str(), 54)) / 2, screenHeight / 2 - 60, 54, GOLD);
    }
}
