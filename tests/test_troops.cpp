#include <boost/test/unit_test.hpp>

#include <entt/entt.hpp>

#include "ecs/components/game/Nation.hpp"
#include "ecs/components/game/Target.hpp"
#include "ecs/queries/NationQueries.hpp"

BOOST_AUTO_TEST_SUITE(troops)

BOOST_AUTO_TEST_CASE(limit)
{
    BOOST_TEST(nation::calculateTroopLimit(10.0f) == 1500.0f);
}

BOOST_AUTO_TEST_CASE(interest_normal)
{
    const float result = nation::calculateInterest(600.0f, 100.0f);
    const float expected = 0.07f * ((15000.0f - 600.0f) / (15000.0f - 500.0f));

    BOOST_TEST(result > 0.0f);
    BOOST_TEST(result == expected, boost::test_tools::tolerance(1e-6f));
}

BOOST_AUTO_TEST_CASE(interest_zero)
{
    BOOST_TEST(nation::calculateInterest(15000.0f, 100.0f) == 0.0f);
    BOOST_TEST(nation::calculateInterest(20000.0f, 100.0f) == 0.0f);
    BOOST_TEST(nation::calculateInterest(500.0f, 3.0f) == 0.0f);
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE(combat)

BOOST_AUTO_TEST_CASE(resistance_neutral)
{
    entt::registry registry;

    BOOST_TEST(nation::attackResistance(registry, Target::none()) == 1u);
    BOOST_TEST(nation::attackResistance(registry, Target::land()) == 1u);
}

BOOST_AUTO_TEST_CASE(resistance_enemy)
{
    entt::registry registry;

    const entt::entity enemy = registry.create();
    registry.emplace<NationIndex>(enemy, NationIndex{1});
    registry.emplace<Territory>(enemy, Territory{10});
    registry.emplace<Troops>(enemy, Troops{100});

    BOOST_TEST(nation::attackResistance(registry, Target::enemy(enemy)) == 15u);
}

BOOST_AUTO_TEST_SUITE_END()
