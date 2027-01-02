#define BOOST_TEST_MODULE ConquerTests
#include <boost/test/unit_test.hpp>

BOOST_AUTO_TEST_SUITE(smoke)

BOOST_AUTO_TEST_CASE(basic)
{
    BOOST_TEST(1 + 1 == 2);
}

BOOST_AUTO_TEST_SUITE_END()
