#pragma once
#include <entt/entt.hpp>

// Objetivo de un ataque: nada, tierra neutral o una nación enemiga.
class Target {
public:
    enum class Kind : unsigned char { None, Land, Enemy };

    Target() = default;

    static Target none() { return Target(); }
    static Target land() { return Target(Kind::Land, entt::null); }
    static Target enemy(entt::entity entity) { return Target(Kind::Enemy, entity); }

    Kind getKind() const { return kind; }

    bool isNone() const { return kind == Kind::None; }
    bool isLand() const { return kind == Kind::Land; }
    bool isEnemy() const { return kind == Kind::Enemy; }
    entt::entity getEntity() const { return kind == Kind::Enemy ? entity : entt::entity{entt::null}; }

private:
    Target(Kind kind, entt::entity entity) : kind(kind), entity(entity) {}

    Kind kind = Kind::None;
    entt::entity entity = entt::null;
};
