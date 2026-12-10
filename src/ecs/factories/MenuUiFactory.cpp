#include "ecs/factories/MenuUiFactory.hpp"
#include "ecs/components/ui/Interaction.hpp"
#include "ecs/components/ui/Tags.hpp"
#include "ecs/components/ui/Widget.hpp"
#include "ui/UiFonts.hpp"
#include <algorithm>
#include <utility>

namespace menu_ui {

namespace {

entt::entity widget(entt::registry& registry, int screen, int z, Rectangle design)
{
    const entt::entity entity = registry.create();
    registry.emplace<UiPlacement>(entity, UiPlacement{UiAnchor::Design, design});
    registry.emplace<UiRect>(entity);
    registry.emplace<UiScreen>(entity, screen);
    registry.emplace<UiOrder>(entity, z);
    return entity;
}

entt::entity label(entt::registry& registry, int screen, Rectangle design, UiLabel text, int z = 2)
{
    const entt::entity entity = widget(registry, screen, z, design);
    registry.emplace<UiLabel>(entity, std::move(text));
    return entity;
}

entt::entity button(entt::registry& registry, int screen, Rectangle design, const char* text,
                    ButtonStyle style, int fontSize, int action)
{
    const entt::entity entity = widget(registry, screen, 3, design);
    registry.emplace<ThemedButton>(entity, text, style, fontSize, UiFonts::Bold);
    registry.emplace<Clickable>(entity);
    registry.emplace<OnClick>(entity, action);
    registry.emplace<UiSound>(entity);
    return entity;
}

entt::entity checkbox(entt::registry& registry, int screen, Rectangle design, const std::string& text, int action)
{
    const entt::entity entity = widget(registry, screen, 3, design);
    registry.emplace<UiCheckbox>(entity, text, false, UiFonts::Regular);
    registry.emplace<Clickable>(entity);
    registry.emplace<OnClick>(entity, action);
    registry.emplace<UiSound>(entity, Sfx::UiChange, false);
    return entity;
}

entt::entity stepper(entt::registry& registry, int screen, Rectangle design, std::size_t initial,
                     std::size_t minValue, std::size_t maxValue, std::size_t step, std::size_t digits)
{
    const entt::entity entity = widget(registry, screen, 3, design);
    registry.emplace<UiStepper>(entity, std::to_string(initial), initial, minValue, maxValue, step, digits, UiFonts::Regular);
    registry.emplace<Focusable>(entity);
    return entity;
}

// Pantalla superpuesta al menú: fondo oscurecido, panel y título.
void overlayFrame(entt::registry& registry, int screen, const UiTheme& theme, Rectangle panel,
                  float titleOffset, const char* title)
{
    const entt::entity backdrop = registry.create();
    registry.emplace<UiPlacement>(backdrop);
    registry.emplace<UiRect>(backdrop);
    registry.emplace<UiScreen>(backdrop, screen);
    registry.emplace<UiOrder>(backdrop, 0);
    registry.emplace<Backdrop>(backdrop, Fade(BLACK, 0.65f));

    const entt::entity frame = widget(registry, screen, 1, panel);
    registry.emplace<UiPanel>(frame, PanelStyle::Themed);

    UiLabel heading{title, 32.0f, theme.text, UiFonts::Bold, TextAlign::Center, true};
    heading.centerVertically = true;
    label(registry, screen, {panel.x, panel.y + titleOffset, panel.width, 40.0f}, heading);
}

void createMain(entt::registry& registry, const UiTheme& theme, const std::string& playerName, Handles& handles)
{
    constexpr float offsetY = 80.0f;

    handles.nameField = widget(registry, Main, 1, {690.0f, 436.0f + offsetY, 460.0f, 64.0f});
    UiTextField field;
    field.text = playerName;
    field.placeholder = "Introduce un nombre";
    field.maxLength = 15;
    field.fontKey = UiFonts::PressStartRegular;
    registry.emplace<UiTextField>(handles.nameField, std::move(field));
    registry.emplace<Focusable>(handles.nameField);

    handles.colorSwatch = widget(registry, Main, 1, {1166.0f, 436.0f + offsetY, 64.0f, 64.0f});
    registry.emplace<ColorSwatch>(handles.colorSwatch);

    UiLabel hint{"↑/↓ cambiar color", static_cast<float>(theme.smallFontSize), theme.textMuted,
                 UiFonts::PressStartRegular, TextAlign::Left, true};
    hint.centerVertically = true;
    handles.colorHint = label(registry, Main, {1246.0f, 456.0f + offsetY, 260.0f, 24.0f}, hint);

    handles.createButton = button(registry, Main, {700.0f, 510.0f + offsetY, 520.0f, 76.0f},
                                  "CREAR PARTIDA", ButtonStyle::Primary, 0, CreateGame);
    button(registry, Main, {860.0f, 630.0f + offsetY, 200.0f, 56.0f}, "AJUSTES", ButtonStyle::Text, 0, OpenSettings);
    const entt::entity exit = button(registry, Main, {860.0f, 710.0f + offsetY, 200.0f, 56.0f},
                                     "SALIR", ButtonStyle::Text, 0, ExitGame);
#ifdef __EMSCRIPTEN__
    // En web no hay SALIR: se cierra la pestaña del navegador
    registry.emplace<Hidden>(exit);
#else
    (void)exit;
#endif

    const float small = static_cast<float>(theme.smallFontSize);
    label(registry, Main, {24.0f, 1046.0f, 500.0f, 30.0f},
          UiLabel{"Desarrollado por WarGames ©", small, theme.textMuted, UiFonts::PressStartRegular, TextAlign::Left, true});
    label(registry, Main, {1396.0f, 1046.0f, 500.0f, 30.0f},
          UiLabel{"v1.0.1", small, theme.textMuted, UiFonts::PressStartRegular, TextAlign::Right, true});
}

void createCustomization(entt::registry& registry, const UiTheme& theme, const std::vector<std::string>& mapNames,
                         const Limits& limits, Handles& handles)
{
    const Rectangle panel{400.0f, 190.0f, 1120.0f, 700.0f};
    overlayFrame(registry, Customization, theme, panel, 20.0f, "PERSONALIZAR PARTIDA");

    const float startY = panel.y + 80.0f;
    const float col1X = panel.x + 120.0f;
    const float col2X = col1X + 270.0f + 40.0f;
    const float col3X = col2X + 270.0f + 40.0f;
    const float section = static_cast<float>(theme.sectionFontSize);
    const float small = static_cast<float>(theme.checkboxFontSize);

    auto heading = [&](float x, const char* text) {
        label(registry, Customization, {x, startY, 270.0f, 24.0f},
              UiLabel{text, section, theme.text, UiFonts::Regular, TextAlign::Left, true});
    };
    auto caption = [&](float x, float y, const char* text) {
        label(registry, Customization, {x, y, 260.0f, 20.0f},
              UiLabel{text, small, theme.textMuted, UiFonts::Regular, TextAlign::Left, true});
    };

    // Columna 1: mapa
    heading(col1X, "Mapa");
    handles.mapProcedural = checkbox(registry, Customization, {col1X, startY + 35.0f, 250.0f, 24.0f}, "Procedural", MapProcedural);
    handles.mapFromFile = checkbox(registry, Customization, {col1X, startY + 65.0f, 250.0f, 24.0f}, "Desde archivo", MapFromFile);
    if (mapNames.empty()) {
        caption(col1X + 10.0f, startY + 135.0f, "No hay mapas en maps/");
    } else {
        caption(col1X, startY + 110.0f, "Archivos disponibles:");
        const int count = std::min<int>(MAX_MAP_FILES, static_cast<int>(mapNames.size()));
        for (int i = 0; i < count; ++i) {
            handles.mapFiles.push_back(checkbox(registry, Customization,
                {col1X + 10.0f, startY + 135.0f + i * 30.0f, 250.0f, 24.0f}, mapNames[i], MapFileFirst + i));
        }
    }

    // Columna 2: dificultad
    heading(col2X, "Dificultad");
    const char* difficultyNames[DIFFICULTY_COUNT] = {"Muy facil", "Facil", "Medio", "Dificil", "Extremo"};
    for (int i = 0; i < DIFFICULTY_COUNT; ++i) {
        handles.difficulties[i] = checkbox(registry, Customization,
            {col2X, startY + 35.0f + i * 35.0f, 250.0f, 24.0f}, difficultyNames[i], DifficultyFirst + i);
    }

    // Columna 3: tropas
    heading(col3X, "Tropas");
    caption(col3X, startY + 35.0f, "Jugador (100 - 2000):");
    handles.playerTroops = stepper(registry, Customization, {col3X, startY + 60.0f, 260.0f, 40.0f},
                                   500, limits.minPlayerTroops, limits.maxPlayerTroops, 50, 4);
    caption(col3X, startY + 125.0f, "Bots (50 - 1000):");
    handles.botTroops = stepper(registry, Customization, {col3X, startY + 150.0f, 260.0f, 40.0f},
                                450, limits.minBotTroops, limits.maxBotTroops, 25, 4);
    caption(col3X, startY + 215.0f, "Nº Bots (1 - 40):");
    handles.botCount = stepper(registry, Customization, {col3X, startY + 240.0f, 260.0f, 40.0f},
                               40, limits.minBots, limits.maxBots, 1, 2);

    // Botones inferiores
    const float buttonsY = panel.y + panel.height - 75.0f;
    const float backX = panel.x + (panel.width - (180.0f * 2.0f + 30.0f)) * 0.5f;
    button(registry, Customization, {backX, buttonsY, 180.0f, 50.0f}, "VOLVER",
           ButtonStyle::Secondary, theme.smallButtonFontSize, CustomizationBack);
    button(registry, Customization, {backX + 210.0f, buttonsY, 180.0f, 50.0f}, "JUGAR",
           ButtonStyle::Primary, theme.smallButtonFontSize, Play);
}

void createSettings(entt::registry& registry, const UiTheme& theme, Handles& handles)
{
    const Rectangle panel{460.0f, 170.0f, 1000.0f, 740.0f};
    overlayFrame(registry, Settings, theme, panel, 24.0f, "AJUSTES");

    const float x = panel.x + 70.0f;
    label(registry, Settings, {x, panel.y + 110.0f, 300.0f, 28.0f},
          UiLabel{"PANTALLA", 24.0f, theme.text, UiFonts::Bold, TextAlign::Left, true});
    handles.applyingLabel = label(registry, Settings, {x + 320.0f, panel.y + 114.0f, 300.0f, 20.0f},
          UiLabel{"Aplicando cambio...", 16.0f, theme.textMuted, UiFonts::Regular, TextAlign::Left, true});

    const char* modeNames[DISPLAY_MODE_COUNT] = {"Ventana", "Ventana a pantalla completa", "Pantalla completa"};
    for (int i = 0; i < DISPLAY_MODE_COUNT; ++i) {
        handles.displayModes[i] = checkbox(registry, Settings,
            {panel.x + 90.0f, panel.y + 155.0f + i * 45.0f, 500.0f, 28.0f}, modeNames[i], DisplayModeFirst + i);
    }

    label(registry, Settings, {x, panel.y + 320.0f, 300.0f, 28.0f},
          UiLabel{"AUDIO", 24.0f, theme.text, UiFonts::Bold, TextAlign::Left, true});
    label(registry, Settings, {panel.x + 90.0f, panel.y + 365.0f, 400.0f, 24.0f},
          UiLabel{"Volumen del sonido", 20.0f, theme.textMuted, UiFonts::Regular, TextAlign::Left, true});

    handles.soundSlider = widget(registry, Settings, 3, {panel.x + 90.0f, panel.y + 405.0f, 650.0f, 24.0f});
    registry.emplace<UiSlider>(handles.soundSlider);

    UiLabel value{"", 22.0f, theme.text, UiFonts::Regular, TextAlign::Left, true};
    value.centerVertically = true;
    handles.soundValue = label(registry, Settings, {panel.x + 770.0f, panel.y + 400.0f, 120.0f, 30.0f}, value);

    button(registry, Settings, {panel.x + (panel.width - 200.0f) / 2.0f, panel.y + panel.height - 80.0f, 200.0f, 56.0f},
           "VOLVER", ButtonStyle::Secondary, 0, SettingsBack);
}

}

Handles create(entt::registry& registry, const UiTheme& theme, const std::string& playerName,
               const std::vector<std::string>& mapNames, const Limits& limits)
{
    Handles handles;
    createMain(registry, theme, playerName, handles);
    createCustomization(registry, theme, mapNames, limits, handles);
    createSettings(registry, theme, handles);
    return handles;
}

} // namespace menu_ui
