if(POLICY CMP0167)
    cmake_policy(SET CMP0167 NEW)
endif()

find_package(Boost REQUIRED COMPONENTS unit_test_framework)

add_executable(conquer_tests
    test_main.cpp
    test_troops.cpp
    test_alliances.cpp
    test_map.cpp
)

target_link_libraries(conquer_tests PRIVATE
    conquer_core
    Boost::unit_test_framework
)

if(Boost_USE_STATIC_LIBS)
    target_compile_definitions(conquer_tests PRIVATE BOOST_TEST_STATIC_LINK)
else()
    target_compile_definitions(conquer_tests PRIVATE BOOST_TEST_DYN_LINK)
endif()

set_target_properties(conquer_tests PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

add_test(NAME smoke.basic COMMAND conquer_tests --run_test=smoke/basic)

add_test(NAME troops.limit COMMAND conquer_tests --run_test=troops/limit)
add_test(NAME troops.interest_normal COMMAND conquer_tests --run_test=troops/interest_normal)
add_test(NAME troops.interest_zero COMMAND conquer_tests --run_test=troops/interest_zero)
add_test(NAME combat.resistance_neutral COMMAND conquer_tests --run_test=combat/resistance_neutral)
add_test(NAME combat.resistance_enemy COMMAND conquer_tests --run_test=combat/resistance_enemy)

add_test(NAME alliances.request_accept COMMAND conquer_tests --run_test=alliances/request_accept)
add_test(NAME alliances.reject_cooldown COMMAND conquer_tests --run_test=alliances/reject_cooldown)
add_test(NAME alliances.break_and_remove COMMAND conquer_tests --run_test=alliances/break_and_remove)

add_test(NAME map.generate_land_water COMMAND conquer_tests --run_test=map/generate_land_water)
add_test(NAME map.land_count COMMAND conquer_tests --run_test=map/land_count)
add_test(NAME ownership.transfer_cell COMMAND conquer_tests --run_test=ownership/transfer_cell)
