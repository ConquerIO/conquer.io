#pragma once
#include <entt/entt.hpp>
#include <string>

// Estado de la IA de un bot (la configuración está en BotTuning, en el contexto).
struct BotBrain {
    float attack_decision_timer = 0.0f; // tiempo acumulado desde el último ataque
    float next_attack_delay = 0.0f;     // espera aleatoria hasta el próximo ataque
    float attack_ratio = 0.0f;          // fracción de tropas del ataque actual
    float alliance_timer = 0.0f;
    float donation_timer = 0.0f;
    int attacks_until_naval = 5;
    entt::entity recommended_target = entt::null;
    std::string recommended_target_name;
};
