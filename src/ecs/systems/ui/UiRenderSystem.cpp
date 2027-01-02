#include "ecs/systems/ui/UiRenderSystem.hpp"
#include "ecs/components/ui/Interaction.hpp"
#include "ecs/components/ui/Tags.hpp"
#include "ecs/components/ui/Widget.hpp"
#include "services/ResourceManager.hpp"
#include "ui/UiDraw.hpp"
#include "ui/UiSprites.hpp"
#include "ui/UiText.hpp"
#include <algorithm>
#include <string>
#include <vector>

namespace ui_render_system {

namespace {

constexpr Color MENU_ITEM_NORMAL{40, 46, 56, 255};
constexpr Color FLOATING_FILL{30, 34, 42, 245};

// Icono de una opción de menú; false si el sprite no está cargado.
bool drawMenuIcon(const char* textureKey, Rectangle item, Color tint)
{
    Texture2D* texture = ResourceManager::getTexture(textureKey);
    if (texture == nullptr || texture->id == 0) return false;

    constexpr float iconSize = 22.0f;
    DrawTexturePro(
        *texture,
        Rectangle{0.0f, 0.0f, static_cast<float>(texture->width), static_cast<float>(texture->height)},
        Rectangle{item.x + 8.0f, item.y + (item.height - iconSize) * 0.5f, iconSize, iconSize},
        Vector2{0.0f, 0.0f},
        0.0f,
        tint);
    return true;
}

void drawPanel(const UiPanel& panel, Rectangle r, const UiTheme& theme, float scale, float alpha)
{
    switch (panel.style) {
        case PanelStyle::Themed:
            DrawRectangleRec(r, theme.panel);
            DrawRectangleLinesEx(r, std::max(1.0f, scale), theme.border);
            break;

        case PanelStyle::Floating:
        case PanelStyle::ContextMenu:
            DrawRectangleRounded(Rectangle{r.x + 2.0f, r.y + 2.0f, r.width, r.height}, 0.08f, 8, Fade(BLACK, 0.35f));
            DrawRectangleRounded(r, 0.08f, 8, FLOATING_FILL);
            DrawRectangleRoundedLines(r, 0.08f, 8, GRAY);
            if (panel.style == PanelStyle::ContextMenu) {
                // Línea que separa las opciones de la cabecera
                const float separatorY = r.y + 25.0f;
                DrawLine(static_cast<int>(r.x + 6.0f), static_cast<int>(separatorY),
                         static_cast<int>(r.x + r.width - 6.0f), static_cast<int>(separatorY),
                         Color{70, 76, 86, 255});
            }
            break;

        case PanelStyle::Toast:
            DrawRectangleRounded(r, 0.25f, 8, Fade(BLACK, 0.65f * alpha));
            DrawRectangleRoundedLines(r, 0.25f, 8, Fade(GRAY, alpha));
            break;
    }
}

void drawLabel(const UiLabel& label, Rectangle r, bool insidePanel, float scale, float alpha)
{
    const Color color = Fade(label.color, alpha * (label.color.a / 255.0f));
    const std::string text = ui::resolveText(label.text, label.locKey);

    if (label.fontKey == nullptr) {
        // Fuente por defecto de raylib en tamaños enteros (como el HUD)
        const int size = static_cast<int>(label.scaled ? label.fontSize * scale : label.fontSize);
        const int width = MeasureText(text.c_str(), size);
        float x = r.x;
        float y = r.y;
        if (label.align == TextAlign::Center || insidePanel) x = r.x + (r.width - width) / 2.0f;
        if (label.align == TextAlign::Right) x = r.x + r.width - width;
        if (insidePanel || label.centerVertically) y = r.y + (r.height - size) / 2.0f;
        DrawText(text.c_str(), static_cast<int>(x), static_cast<int>(y), size, color);
        return;
    }

    const Font& font = UiDraw::fontOrDefault(label.fontKey);
    const float size = label.scaled ? label.fontSize * scale : label.fontSize;
    const Vector2 measure = MeasureTextEx(font, text.c_str(), size, 1.0f);
    Vector2 pos{r.x, r.y};
    if (label.align == TextAlign::Center || insidePanel) pos.x = r.x + (r.width - measure.x) * 0.5f;
    if (label.align == TextAlign::Right) pos.x = r.x + r.width - measure.x;
    if (insidePanel || label.centerVertically) pos.y = r.y + (r.height - measure.y) * 0.5f;
    DrawTextEx(font, text.c_str(), pos, size, 1.0f, color);
}

void drawWidget(const entt::registry& registry, entt::entity entity, const UiTheme& theme, float scale)
{
    const Rectangle r = registry.get<UiRect>(entity).bounds;
    const bool hovered = registry.all_of<Hovered>(entity);
    const bool enabled = !registry.all_of<Disabled>(entity);

    // El último segundo de vida el widget se desvanece
    float alpha = 1.0f;
    if (const Lifetime* life = registry.try_get<Lifetime>(entity)) {
        alpha = std::max(0.0f, std::min(1.0f, life->remaining));
    }

    if (const Backdrop* backdrop = registry.try_get<Backdrop>(entity)) {
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), backdrop->color);
    }

    const UiPanel* panel = registry.try_get<UiPanel>(entity);
    if (panel) drawPanel(*panel, r, theme, scale, alpha);

    if (const ThemedButton* button = registry.try_get<ThemedButton>(entity)) {
        const Font& font = UiDraw::fontOrDefault(button->fontKey);
        const std::string label = ui::resolveText(button->label, button->locKey);
        UiDraw::themedButton(r, label.c_str(), button->style, button->fontSize,
                             enabled, hovered, theme, scale, &font);
    }

    if (const ColorButton* button = registry.try_get<ColorButton>(entity)) {
        DrawRectangleRec(r, hovered ? button->hover : button->normal);
        DrawRectangleLinesEx(r, 1.0f, GRAY);
        const std::string label = ui::resolveText(button->label, button->locKey);
        const int width = MeasureText(label.c_str(), button->fontSize);
        DrawText(label.c_str(), static_cast<int>(r.x + (r.width - width) / 2.0f),
                 static_cast<int>(r.y + 6.0f), button->fontSize, RAYWHITE);
    }

    if (const IconButton* button = registry.try_get<IconButton>(entity)) {
        DrawRectangleRounded(r, 0.20f, 8, hovered ? Color{55, 70, 85, 245} : Color{40, 46, 56, 245});
        DrawRectangleRoundedLines(r, 0.20f, 8, GRAY);
        const float iconSize = r.width * 0.62f;
        UiSprites::drawInRect(button->sprite,
            Rectangle{r.x + (r.width - iconSize) / 2.0f, r.y + (r.height - iconSize) / 2.0f, iconSize, iconSize},
            WHITE);
    }

    if (const MenuItem* item = registry.try_get<MenuItem>(entity)) {
        DrawRectangleRec(r, hovered ? item->hover : MENU_ITEM_NORMAL);
        const bool hasIcon = drawMenuIcon(item->sprite, r, enabled ? WHITE : Fade(WHITE, 0.35f));
        const std::string label = ui::resolveText(item->label, item->locKey);
        DrawText(label.c_str(), static_cast<int>(r.x + 8.0f + (hasIcon ? 28.0f : 0.0f)),
                 static_cast<int>(r.y + item->textOffsetY), 16,
                 enabled ? RAYWHITE : Fade(RAYWHITE, 0.35f));
    }

    if (const UiProgress* progress = registry.try_get<UiProgress>(entity)) {
        DrawRectangleRec(r, progress->background);
        Rectangle fill = r;
        fill.width *= std::max(0.0f, std::min(1.0f, progress->value));
        DrawRectangleRec(fill, progress->fill);
    }

    if (const ColorSwatch* swatch = registry.try_get<ColorSwatch>(entity)) {
        DrawRectangleRec(r, swatch->color);
        DrawRectangleLinesEx(r, std::max(1.0f, scale), theme.border);
    }

    if (const UiTextField* field = registry.try_get<UiTextField>(entity)) {
        const Font& font = UiDraw::fontOrDefault(field->fontKey);
        const std::string placeholder = ui::resolveText(field->placeholder, field->placeholderKey);
        UiDraw::textField(r, field->text.c_str(), placeholder.c_str(), registry.all_of<Focused>(entity),
                          field->cursorTimer, theme, scale, &font);
    }

    if (const UiCheckbox* checkbox = registry.try_get<UiCheckbox>(entity)) {
        const Font& font = UiDraw::fontOrDefault(checkbox->fontKey);
        const std::string label = ui::resolveText(checkbox->label, checkbox->locKey);
        UiDraw::checkbox(r, label.c_str(), checkbox->checked, enabled, theme, scale, &font);
    }

    if (const UiSlider* slider = registry.try_get<UiSlider>(entity)) {
        UiDraw::slider(r, slider->value, theme, scale);
    }

    if (const UiDropdown* dropdown = registry.try_get<UiDropdown>(entity)) {
        if (!dropdown->options.empty()) {
            const Font& font = UiDraw::fontOrDefault(dropdown->fontKey);
            const int selected = std::clamp(dropdown->selected, 0, static_cast<int>(dropdown->options.size()) - 1);
            UiDraw::dropdownBox(r, dropdown->options[selected].c_str(), dropdown->open, hovered,
                                theme, scale, &font);
            if (dropdown->open) {
                for (int i = 0; i < static_cast<int>(dropdown->options.size()); ++i) {
                    UiDraw::dropdownOption(UiDraw::dropdownOptionRect(r, i), dropdown->options[i].c_str(),
                                           i == selected, i == dropdown->highlighted,
                                           theme, scale, &font);
                }
            }
        }
    }

    if (const UiStepper* stepper = registry.try_get<UiStepper>(entity)) {
        const Font& font = UiDraw::fontOrDefault(stepper->fontKey);
        UiDraw::stepper(r, stepper->value.c_str(), registry.all_of<Focused>(entity), theme, scale, &font);
    }

    if (const UiLabel* label = registry.try_get<UiLabel>(entity)) {
        drawLabel(*label, r, panel != nullptr, scale, alpha);
    }

    // Marco de la opción seleccionada con el teclado
    if (registry.all_of<Selected>(entity)) {
        UiDraw::selectionFrame(r, theme, scale);
    }
}

}

void drawScreen(const entt::registry& registry, int screen, const UiTheme& theme, float scale)
{
    std::vector<entt::entity> widgets;
    for (auto [entity, widgetScreen, rect] : registry.view<const UiScreen, const UiRect, const Visible>(entt::exclude<Hidden>).each()) {
        if (widgetScreen.id == screen) widgets.push_back(entity);
    }

    // Por capa y, dentro de la capa, en orden de creación
    std::sort(widgets.begin(), widgets.end(), [&registry](entt::entity a, entt::entity b) {
        const int za = registry.all_of<UiOrder>(a) ? registry.get<UiOrder>(a).z : 0;
        const int zb = registry.all_of<UiOrder>(b) ? registry.get<UiOrder>(b).z : 0;
        if (za != zb) return za < zb;
        return entt::to_integral(a) < entt::to_integral(b);
    });

    for (entt::entity entity : widgets) {
        drawWidget(registry, entity, theme, scale);
    }
}

} // namespace ui_render_system
