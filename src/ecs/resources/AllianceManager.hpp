#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include <entt/entt.hpp>

class AllianceManager{
    public:
        struct RequestSlot{
            bool active = false;
            entt::entity from = entt::null;
            entt::entity to = entt::null;
            float createdAt = 0.0f; //esta tiene un tiempo para aceptarse
            float expiresAt = 0.0f;
            float respondAt = 0.0f; //este es el que mide la respuesta del bot para si acepta esta la alianza
        };

        // Las naciones se identifican por su componente NationIndex (0..entityCount-1).
        void reset(const entt::registry& registry, std::size_t entityCount);

        bool areAllied(entt::entity a, entt::entity b) const;
        bool hasPendingFrom(entt::entity from, entt::entity to) const;
        bool hasPendingTo(entt::entity to, entt::entity from) const;
        float cooldownRemaining(entt::entity a, entt::entity b, float now) const;

        bool canRequest(entt::entity from, entt::entity to, float now) const;
        //si es destino es un bot hay que pasar el retardo
        bool sendRequest(entt::entity from, entt::entity to, float now, float respondAt = 0.0f);

        bool accept(entt::entity receiver, entt::entity requester, float now);
        void reject(entt::entity receiver, entt::entity requester, float now);
        void breakAlliance(entt::entity a, entt::entity b);

        void update(float now);
        void removeEntity(entt::entity entity);

        std::size_t countAllies(entt::entity entity) const;
        std::size_t countPendingTo(entt::entity target) const;
        std::size_t countPendingFrom(entt::entity from) const;
        bool firstPendingTo(entt::entity target, entt::entity& outFrom,  float& outExpiresAt) const;

        template <typename Func>
        void forEachPending(Func&& func) const
        {
            for (const RequestSlot& slot : requests)
            {
                if (slot.active) {
                    func(slot);
                }
            }
        }

        std::size_t capacity() const { 
            return n; 
        }

    private:
        const entt::registry* registry = nullptr;
        std::size_t n = 0;
        std::vector<std::uint8_t> allied;  
        std::vector<float> cooldownUntil;   
        std::vector<RequestSlot> requests; 

        std::size_t index(entt::entity a, entt::entity b) const;
        bool valid(entt::entity entity) const;
        std::size_t idOf(entt::entity entity) const;
        void clearRequest(std::size_t i);
        void setCooldown(entt::entity a, entt::entity b, float until);
};