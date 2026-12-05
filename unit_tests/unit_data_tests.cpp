#include "FixtureBase.h"
#include "npc_data.h"
#include "unit_data.h"

#include <cstdint>
#include <limits>
#include <memory>

#include <boost/test/unit_test.hpp>

/**********************************************************************************
 * UnitData_Alignment_Suite - setAlignment() and changeAlignmentBy() keep -1000..+1000
 */
BOOST_AUTO_TEST_SUITE(UnitData_Alignment_Suite)

struct AlignmentFixture : public unit_tests::FixtureBase
{
    std::unique_ptr<unit_data> npc{new_unit_data(UNIT_ST_NPC, nullptr)};
};

BOOST_FIXTURE_TEST_CASE(keeps_a_value_in_range, AlignmentFixture)
{
    for (int64_t value : {0, 350, -350, 1000, -1000})
    {
        BOOST_TEST(npc->setAlignment(value));
        BOOST_TEST(npc->getAlignment() == value);
    }
}

BOOST_FIXTURE_TEST_CASE(clamps_a_value_out_of_range, AlignmentFixture)
{
    BOOST_TEST(!npc->setAlignment(1001));
    BOOST_TEST(npc->getAlignment() == 1000);
    BOOST_TEST(!npc->setAlignment(-1001));
    BOOST_TEST(npc->getAlignment() == -1000);
}

// Beyond 16 bits: these used to wrap first (65000 became -536, 40000 became -1000)
BOOST_FIXTURE_TEST_CASE(clamps_before_narrowing, AlignmentFixture)
{
    BOOST_TEST(!npc->setAlignment(65000));
    BOOST_TEST(npc->getAlignment() == 1000);
    BOOST_TEST(!npc->setAlignment(40000));
    BOOST_TEST(npc->getAlignment() == 1000);
    BOOST_TEST(!npc->setAlignment(-65000));
    BOOST_TEST(npc->getAlignment() == -1000);
    BOOST_TEST(!npc->setAlignment(std::numeric_limits<int64_t>::max()));
    BOOST_TEST(npc->getAlignment() == 1000);
    BOOST_TEST(!npc->setAlignment(std::numeric_limits<int64_t>::min()));
    BOOST_TEST(npc->getAlignment() == -1000);
}

BOOST_FIXTURE_TEST_CASE(change_stays_in_range, AlignmentFixture)
{
    npc->setAlignment(900);
    npc->changeAlignmentBy(300);
    BOOST_TEST(npc->getAlignment() == 1000);
    npc->changeAlignmentBy(-70000);
    BOOST_TEST(npc->getAlignment() == -1000);
}

BOOST_AUTO_TEST_SUITE_END()

/**********************************************************************************
 * UnitData_UnitId_Suite - getUnitId(): a number of each unit's own, never reused in a run
 */
BOOST_AUTO_TEST_SUITE(UnitData_UnitId_Suite)

BOOST_FIXTURE_TEST_CASE(every_unit_its_own, unit_tests::FixtureBase)
{
    std::unique_ptr<unit_data> a{new_unit_data(UNIT_ST_NPC, nullptr)};
    std::unique_ptr<unit_data> b{new_unit_data(UNIT_ST_OBJ, nullptr)};
    BOOST_TEST(a->getUnitId() >= 1000000000); // above any player id
    BOOST_TEST(b->getUnitId() > a->getUnitId());

    // A unit made where a freed one was gets a number of its own
    const sbit32 old_id = b->getUnitId();
    b.reset(new_unit_data(UNIT_ST_OBJ, nullptr));
    BOOST_TEST(b->getUnitId() != old_id);
    BOOST_TEST(b->getUnitId() > old_id);
}

BOOST_AUTO_TEST_SUITE_END()
