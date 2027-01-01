#include <boost/test/unit_test.hpp>

#include <entt/entt.hpp>

#include "ecs/components/game/Nation.hpp"
#include "ecs/queries/NationQueries.hpp"
#include "ecs/resources/MatchState.hpp"
#include "ecs/resources/Random.hpp"
#include "ecs/systems/game/Ownership.hpp"
#include <cstdint>

#include "world/Map.hpp"
#include "world/MapTopology.hpp"

namespace {

std::uint32_t id(entt::entity entity)
{
    return static_cast<std::uint32_t>(entity);
}

Map makeLandMap(std::size_t rows, std::size_t columns)
{
    Map map(rows, columns);
    for (TerritoryCell& cell : map.getCells()) {
        cell.isWater = false;
        cell.owner = entt::null;
    }
    return map;
}

} // namespace

BOOST_AUTO_TEST_SUITE(map)

BOOST_AUTO_TEST_CASE(generate_land_water)
{
    Random random(12345);
    Map map = Map::generateMap(100, 100, random);

    BOOST_TEST(map.getWidth() == 100u);
    BOOST_TEST(map.getHeight() == 100u);

    std::size_t water = 0;
    std::size_t land = 0;
    for (const TerritoryCell& cell : map.getCells()) {
        if (cell.isWater) {
            ++water;
        } else {
            ++land;
        }
    }

    BOOST_TEST(water > 0u);
    BOOST_TEST(land > 0u);
    BOOST_TEST(water + land == map.getCells().size());
}

BOOST_AUTO_TEST_CASE(land_count)
{
    Map map = makeLandMap(3, 3);
    map.getCell(0, 0).isWater = true;
    map.getCell(1, 0).isWater = true;
    map.getCell(2, 0).isWater = true;
    map.getCell(0, 1).isWater = true;

    BOOST_TEST(nation::landCellCount(map) == 5u);
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE(ownership)

BOOST_AUTO_TEST_CASE(transfer_cell)
{
    Map map = makeLandMap(3, 3);

    MapTopology topology;
    topology.build(map);

    entt::registry reg;
    reg.ctx().emplace<MapTopology>(topology);
    reg.ctx().emplace<MapChanges>();

    auto makeNation = [&](std::size_t index) {
        const entt::entity entity = reg.create();
        reg.emplace<NationIndex>(entity, NationIndex{index});
        reg.emplace<Territory>(entity);
        reg.emplace<Coast>(entity);
        reg.emplace<RegionPresence>(entity);

        TerritoryShape shape;
        shape.rowCells.assign(map.getHeight(), 0);
        shape.columnCells.assign(map.getWidth(), 0);
        reg.emplace<TerritoryShape>(entity, shape);

        return entity;
    };

    const entt::entity a = makeNation(0);
    const entt::entity b = makeNation(1);

    const entt::entity previous = ownership::transferCell(reg, map, 1, 1, a);
    BOOST_TEST(id(previous) == id(entt::null));
    BOOST_TEST(id(map.getCell(1, 1).owner) == id(a));
    BOOST_TEST(reg.get<Territory>(a).cells == 1u);
    BOOST_REQUIRE_EQUAL(reg.ctx().get<MapChanges>().cells.size(), 1u);
    BOOST_TEST(reg.ctx().get<MapChanges>().cells[0] == 4u);

    const entt::entity previous2 = ownership::transferCell(reg, map, 1, 1, b);
    BOOST_TEST(id(previous2) == id(a));
    BOOST_TEST(id(map.getCell(1, 1).owner) == id(b));
    BOOST_TEST(reg.get<Territory>(a).cells == 0u);
    BOOST_TEST(reg.get<Territory>(b).cells == 1u);
    BOOST_TEST(reg.ctx().get<MapChanges>().cells.size() == 2u);
}

BOOST_AUTO_TEST_SUITE_END()
