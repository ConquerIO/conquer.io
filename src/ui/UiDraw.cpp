#include "ui/UiDraw.hpp"
#include "services/ResourceManager.hpp"
#include <algorithm>
#include <cmath>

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

void textField(Rectangle bounds, const char* text, const char* placeholder, bool focused,
               float cursorTimer, const UiTheme& theme, float scale, const Font* font)
{
    const Font& f = font ? *font : GetFontDefault();
    const float fontSize = theme.fieldFontSize * scale;

    DrawRectangleRec(bounds, theme.panel);
    DrawRectangleLinesEx(bounds, focused ? std::max(2.0f, scale) : std::max(1.0f, scale), focused ? theme.borderFocus : theme.border);

    const bool empty = text[0] == '\0';
    const char* shown = empty ? placeholder : text;
    const Color color = empty ? theme.textMuted : theme.text;
    const Vector2 size = MeasureTextEx(f, shown, fontSize, 1.0f);
    const Vector2 pos{
        bounds.x + 15.0f * scale,
        bounds.y + (bounds.height - size.y) * 0.5f
    };

    DrawTextEx(f, shown, pos, fontSize, 1.0f, color);

    if (focused && std::fmod(cursorTimer, 1.0f) < 0.5f) { //para el cursor parpadenate en la caja de texto
        const float cursorX = pos.x + (empty ? 0.0f : size.x) + 2.0f * scale;
        DrawRectangle(static_cast<int>(cursorX), static_cast<int>(pos.y), std::max(1, static_cast<int>(scale)), static_cast<int>(fontSize), theme.text);
    }
}

void checkbox(Rectangle bounds, const char* label, bool checked, bool enabled,
              const UiTheme& theme, float scale, const Font* font)
{
    Color boxFill = checked ? theme.primary : theme.secondary;
    Color boxBorder = checked ? theme.primary : theme.border;
    Color textColor = theme.text;

    if (!enabled) {
        boxFill = Fade(boxFill, 0.45f);
        boxBorder = Fade(boxBorder, 0.45f);
        textColor = Fade(textColor, 0.45f);
    }

    const int boxSize = std::max(1, static_cast<int>(std::lround(18.0f * scale)));
    const int boxX = static_cast<int>(std::lround(bounds.x));
    const int boxY = static_cast<int>(std::lround(bounds.y + (bounds.height - boxSize) * 0.5f));

    Rectangle boxRect{static_cast<float>(boxX), static_cast<float>(boxY), static_cast<float>(boxSize), static_cast<float>(boxSize)};

    const float borderThickness = std::max(1.0f, static_cast<float>(std::round(scale)));

    DrawRectangleRec(boxRect, boxFill);
    DrawRectangleLinesEx(boxRect, borderThickness, boxBorder);

    const Font& f = font ? *font : GetFontDefault();
    const float fs = theme.checkboxFontSize * scale;
    const Vector2 ts = MeasureTextEx(f, label, fs, 1.0f);

    DrawTextEx(
        f, label, {boxRect.x + boxRect.width + 10.0f * scale, bounds.y + (bounds.height - ts.y) * 0.5f}, fs, 1.0f, textColor);
}

void slider(Rectangle bounds, float value, const UiTheme& theme, float scale)
{
    const float trackHeight = std::max(4.0f, 8.0f * scale);

    const Rectangle track{
        bounds.x,
        bounds.y + (bounds.height - trackHeight) * 0.5f,
        bounds.width,
        trackHeight
    };

    DrawRectangleRec(track, theme.secondary);
    DrawRectangleLinesEx(track, std::max(1.0f, scale), theme.border);

    Rectangle fill = track;
    fill.width *= std::clamp(value, 0.0f, 1.0f);
    DrawRectangleRec(fill, theme.primary);

    const float knobX = bounds.x + bounds.width * std::clamp(value, 0.0f, 1.0f);
    const float knobY = bounds.y + bounds.height * 0.5f;
    const float knobRadius = std::max(8.0f, 10.0f * scale);

    DrawCircleV(Vector2{knobX, knobY}, knobRadius, theme.primaryHover);
    DrawCircleV(Vector2{knobX, knobY}, knobRadius * 0.55f, theme.text);
}

Rectangle stepperMinus(Rectangle b)
{
    const float s = b.width / 210.0f;
    return { b.x, b.y, 45.0f * s, b.height };
}

Rectangle stepperField(Rectangle b)
{
    const float s = b.width / 210.0f;
    return { b.x + 55.0f * s, b.y, 100.0f * s, b.height };
}

Rectangle stepperPlus(Rectangle b)
{
    const float s = b.width / 210.0f;
    return { b.x + 165.0f * s, b.y, 45.0f * s, b.height };
}

void stepper(Rectangle bounds, const char* value, bool focused, const UiTheme& theme, float scale, const Font* font)
{
    const Font& f = font ? *font : GetFontDefault();
    const float fs = theme.valueFontSize * scale;

    const Rectangle minus = stepperMinus(bounds); //boton menos
    const Rectangle field = stepperField(bounds); //campo del numero
    const Rectangle plus = stepperPlus(bounds); //boton mas

    DrawRectangleRec(minus, theme.secondary);
    DrawRectangleLinesEx(minus, std::max(1.0f, scale), theme.border);

    DrawRectangleRec(field, focused ? theme.background : theme.secondary);
    DrawRectangleLinesEx(field, focused ? std::max(2.0f, scale) : std::max(1.0f, scale), focused ? theme.primary : theme.border);

    DrawRectangleRec(plus, theme.secondary);
    DrawRectangleLinesEx(plus, std::max(1.0f, scale), theme.border);

    const Vector2 minusSize = MeasureTextEx(f, "-", fs, 1.0f);
    const Vector2 plusSize = MeasureTextEx(f, "+", fs, 1.0f);
    const Vector2 valueSize = MeasureTextEx(f, value, fs, 1.0f);

    DrawTextEx(f, "-", { minus.x + (minus.width - minusSize.x) * 0.5f, minus.y + (minus.height - minusSize.y) * 0.5f }, fs, 1.0f, theme.text);

    DrawTextEx(f, value, { field.x + (field.width - valueSize.x) * 0.5f, field.y + (field.height - valueSize.y) * 0.5f }, fs, 1.0f, theme.text);

    DrawTextEx(f, "+", { plus.x + (plus.width - plusSize.x) * 0.5f, plus.y + (plus.height - plusSize.y) * 0.5f }, fs, 1.0f, theme.text);
}

Rectangle dropdownOptionRect(Rectangle bounds, int index)
{
    return Rectangle{bounds.x, bounds.y + bounds.height * (index + 1), bounds.width, bounds.height};
}

void dropdownBox(Rectangle bounds, const char* value, bool open, bool hovered,
                 const UiTheme& theme, float scale, const Font* font)
{
    const Font& f = font ? *font : GetFontDefault();
    const float fontSize = theme.checkboxFontSize * scale;

    DrawRectangleRec(bounds, (open || hovered) ? theme.secondaryHover : theme.secondary);
    DrawRectangleLinesEx(bounds, open ? std::max(2.0f, scale) : std::max(1.0f, scale),
                         open ? theme.borderFocus : theme.border);

    const Vector2 size = MeasureTextEx(f, value, fontSize, 1.0f);
    DrawTextEx(f, value,
               {bounds.x + 12.0f * scale, bounds.y + (bounds.height - size.y) * 0.5f},
               fontSize, 1.0f, theme.text);

    // Flecha hacia abajo (cerrado) o hacia arriba (abierto).
    const float cx = bounds.x + bounds.width - 16.0f * scale;
    const float cy = bounds.y + bounds.height * 0.5f;
    const float halfW = 5.0f * scale;
    const float halfH = 3.0f * scale;
    const float thickness = std::max(1.5f, 2.0f * scale);
    const Vector2 left = open ? Vector2{cx - halfW, cy + halfH} : Vector2{cx - halfW, cy - halfH};
    const Vector2 tip = open ? Vector2{cx, cy - halfH} : Vector2{cx, cy + halfH};
    const Vector2 right = open ? Vector2{cx + halfW, cy + halfH} : Vector2{cx + halfW, cy - halfH};
    DrawLineEx(left, tip, thickness, theme.text);
    DrawLineEx(tip, right, thickness, theme.text);
}

void dropdownOption(Rectangle bounds, const char* option, bool selected, bool highlighted,
                    const UiTheme& theme, float scale, const Font* font)
{
    const Font& f = font ? *font : GetFontDefault();
    const float fontSize = theme.checkboxFontSize * scale;

    Color fill = theme.secondary;
    if (selected) fill = highlighted ? theme.primaryHover : theme.primary;
    else if (highlighted) fill = theme.secondaryHover;

    DrawRectangleRec(bounds, fill);
    DrawRectangleLinesEx(bounds, std::max(1.0f, scale),
                         (selected || highlighted) ? theme.borderFocus : theme.border);

    const Vector2 size = MeasureTextEx(f, option, fontSize, 1.0f);
    DrawTextEx(f, option,
               {bounds.x + 12.0f * scale, bounds.y + (bounds.height - size.y) * 0.5f},
               fontSize, 1.0f, (selected || highlighted) ? theme.textHover : theme.text);
}

} // namespace UiDraw
