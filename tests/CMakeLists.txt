if(POLICY CMP0167)
    cmake_policy(SET CMP0167 NEW)
endif()

find_package(Boost REQUIRED COMPONENTS unit_test_framework)

add_executable(conquer_tests
    test_main.cpp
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
