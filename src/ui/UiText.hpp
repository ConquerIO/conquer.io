#pragma once
#include "ecs/components/ui/Widget.hpp"
#include "services/Localization.hpp"
#include <string>

namespace ui {

inline std::string resolveText(const std::string& literal, const char* locKey)
{
    return locKey != nullptr ? Loc::tr(locKey) : literal;
}

inline UiLabel localizedLabel(const char* locKey, float fontSize, Color color, const char* fontKey,
                              TextAlign align = TextAlign::Left, bool scaled = false)
{
    UiLabel label;
    label.fontSize = fontSize;
    label.color = color;
    label.fontKey = fontKey;
    label.align = align;
    label.scaled = scaled;
    label.locKey = locKey;
    return label;
}

}
