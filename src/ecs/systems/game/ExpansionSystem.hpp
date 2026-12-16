#pragma once
#include <entt/entt.hpp>

namespace expansion_system {

/*
    Algoritmo de expansión

    Obtiene la frontera del territorio y la va expandiendo mientras decrementa
    el combustible del ataque (tropas destinadas al ataque). Por último,
    recalcula la frontera para futuras expansiones. Los píxeles interiores no
    se tienen en cuenta, lo que reduce drásticamente el coste.

    Devuelve false si el ataque no ha podido avanzar.
*/
bool expand(entt::registry& registry, entt::entity owner);

} // namespace expansion_system
