#include "ui/UiDraw.hpp"
#include "services/ResourceManager.hpp"
#include <algorithm>

namespace UiDraw {

const Font& fontOrDefault(const char* key)
{
    if (key != nullptr) {
        if (Font* font = ResourceManager::getFont(key)) {
            return *font;
        }
    }
    static Font fallback;
    fallback = GetFontDefault();
    return fallback;
}

void themedButton(Rectangle bounds, const char* label, ButtonStyle style, int fontSize,
                  bool enabled, bool hovered, const UiTheme& theme, float scale, const Font* font)
{
    const Font& f = font ? *font : GetFontDefault();
    const float textSize = (fontSize > 0 ? static_cast<float>(fontSize) : static_cast<float>(theme.buttonFontSize)) * scale;
    const Vector2 size = MeasureTextEx(f, label, textSize, 1.0f);
    const Vector2 pos{
        bounds.x + (bounds.width  - size.x) * 0.5f,
        bounds.y + (bounds.height - size.y) * 0.5f
    };

    switch (style) { //estilo del boton
        case ButtonStyle::Primary:
            DrawRectangleRec(bounds, enabled ? (hovered ? theme.primaryHover : theme.primary) : theme.disabled);
            DrawRectangleLinesEx(bounds, std::max(1.0f, scale), theme.border);
            DrawTextEx(f, label, pos, textSize, 1.0f, theme.text);
            break;

        case ButtonStyle::Secondary:
            DrawRectangleRec(bounds, hovered ? theme.secondaryHover : theme.secondary);
            DrawRectangleLinesEx(bounds, std::max(1.0f, scale), theme.border);
            DrawTextEx(f, label, pos, textSize, 1.0f, hovered ? theme.textHover : theme.text);
            break;

        case ButtonStyle::Text:
            DrawTextEx(f, label, pos, textSize, 1.0f, hovered ? theme.textHover : theme.textMuted);
            break;
    }
}

void selectionFrame(Rectangle bounds, const UiTheme& theme, float scale)
{
    const float pad = 4.0f * scale;
    DrawRectangleLinesEx(Rectangle{bounds.x - pad, bounds.y - pad, bounds.width + 2 * pad, bounds.height + 2 * pad},
                         std::max(2.0f, 2.0f * scale), theme.text);
}

} // namespace UiDraw
