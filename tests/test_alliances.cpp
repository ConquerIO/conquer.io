#include <boost/test/unit_test.hpp>

#include <entt/entt.hpp>

#include "ecs/components/game/Nation.hpp"
#include "ecs/resources/AllianceManager.hpp"

struct AllianceFixture {
    entt::registry reg;
    entt::entity a = reg.create();
    entt::entity b = reg.create();
    AllianceManager manager;

    AllianceFixture()
    {
        reg.emplace<NationIndex>(a, NationIndex{0});
        reg.emplace<NationIndex>(b, NationIndex{1});
        manager.reset(reg, 2);
    }
};

BOOST_FIXTURE_TEST_SUITE(alliances, AllianceFixture)

BOOST_AUTO_TEST_CASE(request_accept)
{
    BOOST_REQUIRE(manager.sendRequest(a, b, 0.0f));
    BOOST_TEST(manager.hasPendingFrom(a, b));

    BOOST_REQUIRE(manager.accept(b, a, 0.0f));
    BOOST_TEST(manager.areAllied(a, b));
    BOOST_TEST(!manager.hasPendingFrom(a, b));
}

BOOST_AUTO_TEST_CASE(reject_cooldown)
{
    BOOST_REQUIRE(manager.sendRequest(a, b, 0.0f));
    manager.reject(b, a, 0.0f);

    BOOST_TEST(manager.cooldownRemaining(a, b, 1.0f) > 0.0f);
    BOOST_TEST(!manager.canRequest(a, b, 1.0f));
    BOOST_TEST(manager.canRequest(a, b, 31.0f));
}

BOOST_AUTO_TEST_CASE(break_and_remove)
{
    BOOST_REQUIRE(manager.sendRequest(a, b, 0.0f));
    BOOST_REQUIRE(manager.accept(b, a, 0.0f));
    BOOST_TEST(manager.areAllied(a, b));

    manager.breakAlliance(a, b);
    BOOST_TEST(!manager.areAllied(a, b));

    BOOST_REQUIRE(manager.sendRequest(a, b, 1.0f));
    BOOST_REQUIRE(manager.accept(b, a, 1.0f));

    manager.removeEntity(a);
    BOOST_TEST(!manager.areAllied(b, a));
    BOOST_TEST(manager.countAllies(b) == 0u);
}

BOOST_AUTO_TEST_SUITE_END()
