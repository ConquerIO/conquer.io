#include "ecs/factories/GameUiFactory.hpp"
#include "ecs/components/ui/Interaction.hpp"
#include "ecs/components/ui/Tags.hpp"
#include "ecs/components/ui/Widget.hpp"
#include "services/LocalizationKeys.hpp"
#include "ui/UiFonts.hpp"
#include "ui/UiSprites.hpp"
#include "ui/UiText.hpp"
#include <algorithm>
#include <string>
#include <utility>

namespace game_ui {

namespace {

// Medidas del menú contextual
constexpr float MENU_WIDTH = 190.0f;
constexpr float MENU_ITEM_HEIGHT = 34.0f;
constexpr int MENU_ITEM_COUNT = 5;
constexpr float MENU_PADDING = 6.0f;
constexpr float MENU_OFFSET = 4.0f;   // distancia del clic a la esquina
constexpr float MENU_HEADER = 22.0f;
constexpr float MENU_HEIGHT = MENU_PADDING * 2.0f + MENU_HEADER + MENU_ITEM_HEIGHT * MENU_ITEM_COUNT;

// Medidas del panel de solicitud de alianza
constexpr float ALLIANCE_WIDTH = 330.0f;
constexpr float ALLIANCE_HEIGHT = 112.0f;
constexpr float ALLIANCE_MARGIN = 24.0f;

// Crea un widget vacío de una pantalla.
entt::entity widget(entt::registry& registry, int screen, int z, UiPlacement placement)
{
    const entt::entity entity = registry.create();
    registry.emplace<UiPlacement>(entity, placement);
    registry.emplace<UiRect>(entity);
    registry.emplace<UiScreen>(entity, screen);
    registry.emplace<UiOrder>(entity, z);
    return entity;
}

UiPlacement design(float x, float y, float w, float h) { return {UiAnchor::Design, {x, y, w, h}}; }
UiPlacement relative(entt::entity parent, float x, float y, float w = 0.0f, float h = 0.0f)
{
    return {UiAnchor::Relative, {x, y, w, h}, parent};
}

entt::entity label(entt::registry& registry, int screen, int z, UiPlacement placement, UiLabel text)
{
    const entt::entity entity = widget(registry, screen, z, placement);
    registry.emplace<UiLabel>(entity, std::move(text));
    return entity;
}

entt::entity button(entt::registry& registry, int screen, int z, UiPlacement placement, int action)
{
    const entt::entity entity = widget(registry, screen, z, placement);
    registry.emplace<Clickable>(entity);
    registry.emplace<OnClick>(entity, action);
    return entity;
}

// Pantalla modal con fondo oscurecido, panel del tema, título y subtítulo.
void modalFrame(entt::registry& registry, int screen, const UiTheme& theme, Rectangle panel,
                const char* titleKey, const char* subtitleKey)
{
    const entt::entity backdrop = widget(registry, screen, 0, {});
    registry.emplace<Backdrop>(backdrop, Fade(BLACK, 0.65f));

    const entt::entity frame = widget(registry, screen, 1, design(panel.x, panel.y, panel.width, panel.height));
    registry.emplace<UiPanel>(frame, PanelStyle::Themed);

    label(registry, screen, 2, design(panel.x, panel.y + 40.0f, panel.width, 0.0f),
          ui::localizedLabel(titleKey, 32.0f, theme.text, UiFonts::Bold, TextAlign::Center, true));
    label(registry, screen, 2, design(panel.x, panel.y + 110.0f, panel.width, 0.0f),
          ui::localizedLabel(subtitleKey, 20.0f, theme.textMuted, UiFonts::Regular, TextAlign::Center, true));
}

// Botón del tema con sonido y navegación con teclado.
entt::entity modalButton(entt::registry& registry, int screen, const UiTheme& theme, Rectangle rect,
                         const char* textKey, ButtonStyle style, int order, int action)
{
    const entt::entity entity = button(registry, screen, 3, design(rect.x, rect.y, rect.width, rect.height), action);
    registry.emplace<ThemedButton>(entity, std::string{}, style, theme.smallButtonFontSize, UiFonts::Bold, textKey);
    registry.emplace<Selectable>(entity, order);
    registry.emplace<UiSound>(entity);
    return entity;
}

void createPause(entt::registry& registry, const UiTheme& theme, Handles& handles)
{
    const Rectangle panel{660.0f, 300.0f, 600.0f, 480.0f};
    modalFrame(registry, Pause, theme, panel, LocKey::Pause::Title, LocKey::Pause::Subtitle);

    label(registry, Pause, 2, design(panel.x, panel.y + 150.0f, panel.width, 0.0f),
          ui::localizedLabel(LocKey::Pause::Controls, 22.0f, theme.text, UiFonts::Bold, TextAlign::Center, true));

    // Controles que se muestran en la pausa: tecla y descripción.
    struct ControlRow {
        const char* keyText; // texto literal de la tecla (p. ej. "P", "ESC")
        const char* keyLoc;  // clave de localización de la tecla (nullptr si es literal)
        const char* descKey; // clave de localización de la descripción
    };
    const ControlRow controls[] = {
        {"P",   nullptr,                 LocKey::Pause::ControlPause},
        {"Q",   nullptr,                 LocKey::Pause::ControlQuit},
        {"",    LocKey::Keys::MouseWheel, LocKey::Pause::ControlZoom},
        {"ESC", nullptr,                 LocKey::Pause::ControlCancelAttack},
        {"F1",  nullptr,                 LocKey::Pause::ControlDebug},
        {"F2",  nullptr,                 LocKey::Pause::ControlMute},
    };
    float rowY = panel.y + 195.0f;
    for (const ControlRow& row : controls) {
        UiLabel keyLabel = ui::localizedLabel(row.keyLoc, 20.0f, theme.text, UiFonts::Bold, TextAlign::Left, true);
        if (row.keyLoc == nullptr) keyLabel.text = row.keyText;
        label(registry, Pause, 2, design(panel.x + 140.0f, rowY, 0.0f, 0.0f), keyLabel);
        label(registry, Pause, 2, design(panel.x + 270.0f, rowY, 0.0f, 0.0f),
              ui::localizedLabel(row.descKey, 20.0f, theme.textMuted, UiFonts::Regular, TextAlign::Left, true));
        rowY += 32.0f;
    }

    handles.pauseResume = modalButton(registry, Pause, theme, {700.0f, 690.0f, 240.0f, 56.0f},
                                      LocKey::Pause::Resume, ButtonStyle::Primary, 0, PauseResume);
    modalButton(registry, Pause, theme, {980.0f, 690.0f, 240.0f, 56.0f},
                LocKey::Pause::Exit, ButtonStyle::Secondary, 1, PauseExit);
}

void createQuitConfirm(entt::registry& registry, const UiTheme& theme, Handles& handles)
{
    modalFrame(registry, QuitConfirm, theme, {660.0f, 400.0f, 600.0f, 280.0f},
               LocKey::Quit::Title, LocKey::Quit::Subtitle);

    modalButton(registry, QuitConfirm, theme, {700.0f, 590.0f, 240.0f, 56.0f},
                LocKey::Quit::Confirm, ButtonStyle::Primary, 0, QuitConfirmYes);
    handles.quitNo = modalButton(registry, QuitConfirm, theme, {980.0f, 590.0f, 240.0f, 56.0f},
                                 LocKey::Common::Cancel, ButtonStyle::Secondary, 1, QuitCancel);
}

void createZoomButtons(entt::registry& registry)
{
    constexpr float size = 56.0f;
    constexpr float gap = 10.0f;
    constexpr float margin = 24.0f;
    constexpr float y = 384.0f;

    const entt::entity zoomIn = button(registry, ZoomButtons, 0,
        {UiAnchor::TopRight, {margin + size, y, size, size}}, ZoomIn);
    registry.emplace<IconButton>(zoomIn, UiSprites::ZoomIn);

    const entt::entity zoomOut = button(registry, ZoomButtons, 0,
        {UiAnchor::TopRight, {margin + size, y + size + gap, size, size}}, ZoomOut);
    registry.emplace<IconButton>(zoomOut, UiSprites::ZoomOut);
}

void createAlliancePanel(entt::registry& registry, Handles& handles)
{
    const entt::entity panel = widget(registry, AlliancePanel, 0,
        {UiAnchor::TopRight, {ALLIANCE_WIDTH + ALLIANCE_MARGIN, 260.0f, ALLIANCE_WIDTH, ALLIANCE_HEIGHT}});
    registry.emplace<UiPanel>(panel, PanelStyle::Floating);
    registry.emplace<BlocksInput>(panel); // los clics en el panel no afectan a la partida

    handles.allianceName = label(registry, AlliancePanel, 1, relative(panel, 14.0f, 10.0f),
                                 UiLabel{"", 18.0f, RAYWHITE});
    label(registry, AlliancePanel, 1, relative(panel, 14.0f, 30.0f),
          ui::localizedLabel(LocKey::Alliance::Request, 14.0f, LIGHTGRAY, nullptr));
    handles.allianceTime = label(registry, AlliancePanel, 1, relative(panel, ALLIANCE_WIDTH - 52.0f, 30.0f),
                                 UiLabel{"", 14.0f, LIGHTGRAY});

    constexpr float buttonW = 138.0f;
    constexpr float buttonH = 28.0f;
    const entt::entity accept = button(registry, AlliancePanel, 1, relative(panel, 14.0f, 48.0f, buttonW, buttonH), AllianceAccept);
    registry.emplace<ColorButton>(accept, std::string{}, Color{40, 70, 50, 255}, Color{45, 120, 60, 255}, 16,
                                  LocKey::Alliance::Accept);
    const entt::entity reject = button(registry, AlliancePanel, 1,
        relative(panel, ALLIANCE_WIDTH - 14.0f - buttonW, 48.0f, buttonW, buttonH), AllianceReject);
    registry.emplace<ColorButton>(reject, std::string{}, Color{80, 42, 42, 255}, Color{150, 55, 55, 255}, 16,
                                  LocKey::Alliance::Reject);

    // Tiempo restante para responder
    handles.allianceProgress = widget(registry, AlliancePanel, 1, relative(panel, 14.0f, 86.0f, ALLIANCE_WIDTH - 28.0f, 6.0f));
    registry.emplace<UiProgress>(handles.allianceProgress, 1.0f, Color{20, 24, 30, 255}, Color{220, 180, 60, 255});

    // Cola de solicitudes
    handles.alliancePending = label(registry, AlliancePanel, 1, relative(panel, 14.0f, 96.0f),
                                    UiLabel{"", 12.0f, GRAY});
}

void createToast(entt::registry& registry, Handles& handles)
{
    UiPlacement placement{UiAnchor::BottomCenter, {0.0f, 110.0f, 0.0f, 34.0f}};
    placement.autoWidthPadding = 28.0f;
    handles.toast = widget(registry, Toast, 0, placement);
    registry.emplace<UiPanel>(handles.toast, PanelStyle::Toast);
    registry.emplace<UiLabel>(handles.toast, UiLabel{"", 18.0f, RAYWHITE});
    registry.emplace<Hidden>(handles.toast);
}

void createContextMenu(entt::registry& registry, Handles& handles)
{
    handles.menuPanel = widget(registry, ContextMenu, 0, {UiAnchor::Absolute, {0.0f, 0.0f, MENU_WIDTH, MENU_HEIGHT}});
    registry.emplace<UiPanel>(handles.menuPanel, PanelStyle::ContextMenu);
    registry.emplace<BlocksInput>(handles.menuPanel);

    handles.menuTitle = label(registry, ContextMenu, 1, relative(handles.menuPanel, 8.0f, 5.0f),
                              UiLabel{"", 14.0f, LIGHTGRAY});

    struct ItemSpec { entt::entity* handle; const char* locKey; const char* sprite; Color hover; float textY; int action; };
    const ItemSpec items[MENU_ITEM_COUNT] = {
        {&handles.menuAttack,   LocKey::Context::Attack,   UiSprites::Sword,     Color{45, 120, 60, 255}, 7.0f, MenuAttack},
        {&handles.menuBoat,     LocKey::Context::Boat,     UiSprites::Ship,      Color{45, 120, 60, 255}, 8.0f, MenuBoat},
        {&handles.menuObjective, LocKey::Context::Objective, UiSprites::Target,  Color{45, 90, 140, 255}, 8.0f, MenuObjective},
        {&handles.menuDonate,   LocKey::Context::Donate,   UiSprites::Money,     Color{45, 90, 140, 255}, 8.0f, MenuDonate},
        {&handles.menuAlliance, LocKey::Context::Alliance, UiSprites::Handshake, Color{90, 70, 140, 255}, 8.0f, MenuAlliance},
    };

    const float itemW = MENU_WIDTH - MENU_PADDING * 2.0f;
    const float firstY = MENU_PADDING + MENU_HEADER;
    for (int i = 0; i < MENU_ITEM_COUNT; ++i) {
        const ItemSpec& spec = items[i];
        *spec.handle = button(registry, ContextMenu, 1,
            relative(handles.menuPanel, MENU_PADDING, firstY + MENU_ITEM_HEIGHT * i, itemW, MENU_ITEM_HEIGHT), spec.action);
        registry.emplace<MenuItem>(*spec.handle, std::string{}, spec.sprite, spec.hover, spec.textY, spec.locKey);
    }
}

}

Handles create(entt::registry& registry, const UiTheme& theme)
{
    Handles handles;
    createContextMenu(registry, handles);
    createAlliancePanel(registry, handles);
    createZoomButtons(registry);
    createToast(registry, handles);
    createPause(registry, theme, handles);
    createQuitConfirm(registry, theme, handles);
    return handles;
}

void placeContextMenu(entt::registry& registry, const Handles& handles, Vector2 mouse,
                      int screenWidth, int screenHeight)
{
    float x = mouse.x + MENU_OFFSET;
    float y = mouse.y + MENU_OFFSET;

    // Si no cabe se coloca a la izquierda/arriba
    if (x + MENU_WIDTH > static_cast<float>(screenWidth) - 8.0f) x = mouse.x - MENU_WIDTH - MENU_OFFSET;
    if (y + MENU_HEIGHT > static_cast<float>(screenHeight) - 8.0f) y = mouse.y - MENU_HEIGHT - MENU_OFFSET;

    x = std::max(8.0f, std::min(x, static_cast<float>(screenWidth) - MENU_WIDTH - 8.0f));
    y = std::max(8.0f, std::min(y, static_cast<float>(screenHeight) - MENU_HEIGHT - 8.0f));

    registry.get<UiPlacement>(handles.menuPanel).rect = Rectangle{x, y, MENU_WIDTH, MENU_HEIGHT};
}

} // namespace game_ui
