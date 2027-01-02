#include "ecs/systems/ui/UiLayoutSystem.hpp"
#include "ecs/components/ui/Widget.hpp"
#include "ui/UiText.hpp"
#include <algorithm>
#include <string>

namespace ui_layout_system {

namespace {
Rectangle resolve(const entt::registry& registry, const UiPlacement& placement, const UiLayout& layout,
                  int screenWidth, int screenHeight, entt::entity entity)
{
    const Rectangle& r = placement.rect;
    switch (placement.anchor) {
        case UiAnchor::Absolute:
            return r;

        case UiAnchor::Design:
            return layout.rect(r.x, r.y, r.width, r.height);

        case UiAnchor::TopRight:
            return Rectangle{std::max(8.0f, static_cast<float>(screenWidth) - r.x), r.y, r.width, r.height};

        case UiAnchor::BottomCenter: {
            float width = r.width;
            if (width <= 0.0f) {
                const UiLabel* label = registry.try_get<UiLabel>(entity);
                const std::string text = label ? ui::resolveText(label->text, label->locKey) : std::string();
                const int textWidth = label ? MeasureText(text.c_str(), static_cast<int>(label->fontSize)) : 0;
                width = static_cast<float>(textWidth) + placement.autoWidthPadding;
            }
            return Rectangle{(static_cast<float>(screenWidth) - width) / 2.0f,
                             static_cast<float>(screenHeight) - r.y, width, r.height};
        }

        case UiAnchor::Relative: {
            const Rectangle parent = registry.get<UiRect>(placement.parent).bounds;
            return Rectangle{parent.x + r.x, parent.y + r.y, r.width, r.height};
        }
    }
    return r;
}
}

void update(entt::registry& registry, const UiLayout& layout, int screenWidth, int screenHeight)
{
    // Primero los widgets sin padre y después los relativos a ellos.
    for (int pass = 0; pass < 2; ++pass) {
        for (auto [entity, placement, rect] : registry.view<const UiPlacement, UiRect>().each()) {
            const bool relative = placement.anchor == UiAnchor::Relative;
            if (relative != (pass == 1)) continue;
            rect.bounds = resolve(registry, placement, layout, screenWidth, screenHeight, entity);
        }
    }
}

} // namespace ui_layout_system
