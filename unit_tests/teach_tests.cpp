#include "teach.h"

#include <boost/test/unit_test.hpp>

/**********************************************************************************
 * The price of a practice: actual_cost() in teach.cpp
 */
BOOST_AUTO_TEST_SUITE(Practice_Cost_Suite)

BOOST_AUTO_TEST_CASE(price_grows_by_half_with_each_practice)
{
    BOOST_TEST(actual_cost(0, 0, 0, 50) == 10);
    BOOST_TEST(actual_cost(0, 0, 1, 50) == 0); // no second practice without a bonus
    BOOST_TEST(actual_cost(5, 0, 0, 50) == 5);
    BOOST_TEST(actual_cost(5, 0, 1, 50) == 8);
    BOOST_TEST(actual_cost(5, 0, 5, 50) == 38);
    BOOST_TEST(actual_cost(5, 0, 6, 50) == 0); // more than 50 points: not this level
}

// A character from 2007 had 40 practices of scroll use saved: the price was -8498018, and
// practice() stopped the game on it (Valhalla, 2026-12-30).
BOOST_AUTO_TEST_CASE(old_characters_high_counts_are_never_a_price)
{
    for (int mod = -14; mod <= 14; mod++)
    {
        for (int level = 6; level <= 255; level++)
        {
            BOOST_TEST(actual_cost(mod, 0, level, 50) == 0, "mod " << mod << " level " << level);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()
