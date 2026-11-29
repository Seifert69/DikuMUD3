#include "dil.h"
#include "namelist.h"
#include "old_texts.h"
#include "textutil.h"
#include "utils.h"

#include <string>

#include <boost/test/unit_test.hpp>

/**********************************************************************************
 * Old_Texts_Suite - repairing the texts of units saved before v78 (old_texts.h). The
 * examples are from Valhalla's player files.
 */
BOOST_AUTO_TEST_SUITE(Old_Texts_Suite)

const std::string boots_zone = "a pair of <div class='cpn'>snakeskin boots</div><div class='default'></div>";

BOOST_AUTO_TEST_CASE(old_codes_are_found)
{
    BOOST_TEST(has_old_codes("a pair of isnakeskin bootsOdefaultP"));
    BOOST_TEST(has_old_codes("Oobj_descrPThe herbs are bright red"));
    BOOST_TEST(has_old_codes("\x1BiRing of Stealth\x1Bh"));
    BOOST_TEST(!has_old_codes("pHoly Symbolh")); // a letter alone could be a letter
    BOOST_TEST(!has_old_codes("Odin's Medallion of Guild Transport"));
    BOOST_TEST(!has_old_codes(boots_zone));
}

// The zone's text where the unit's is that text with the codes left in it
BOOST_AUTO_TEST_CASE(path_extra_is_kept)
{
    BOOST_TEST(kept_as_saved("$path"));
    BOOST_TEST(!kept_as_saved("$guild/Udgaard Fighter"));
    BOOST_TEST(!kept_as_saved("$path2"));
    BOOST_TEST(!kept_as_saved(nullptr));
}

BOOST_AUTO_TEST_CASE(mangled_text_takes_the_zones)
{
    BOOST_TEST(repaired_text("a pair of isnakeskin bootsOdefaultP", boots_zone) == boots_zone);
    BOOST_TEST(repaired_text("pHoly Symbolh", "<div class='cpw'>Holy Symbol</div>") == "<div class='cpw'>Holy Symbol</div>");
    BOOST_TEST(repaired_text("\x1BiRing of Stealth\x1Bh", "Ring of Stealth") == "Ring of Stealth");
}

// Also where the zone has fixed a spelling since, or only changed spaces and colours
BOOST_AUTO_TEST_CASE(older_zone_text_takes_the_zones)
{
    BOOST_TEST(repaired_text("A jade is laying here.", "A jade is lying here.") == "A jade is lying here.");
    BOOST_TEST(repaired_text("an earth\nelemental", "an earth elemental") == "an earth elemental");
    BOOST_TEST(repaired_text("Anklet of Might", "<div class='cpb'>Anklet of Might</div>") == "<div class='cpb'>Anklet of Might</div>");
}

// What the game added after the zone's text stays
BOOST_AUTO_TEST_CASE(added_text_stays)
{
    BOOST_TEST(repaired_text("lAgdarwpaenh the jBloodbstainedOdefaultP (engraved: 'Supreme')", "Agarwaen the Bloodstained") ==
               "Agarwaen the Bloodstained (engraved: 'Supreme')");
    BOOST_TEST(repaired_text("an famethystOdefaultP chakra (full)", "an amethyst chakra") == "an amethyst chakra (full)");
    BOOST_TEST(repaired_text("made from pwhiteOdefaultP scales.<br/>\n&apos;&lt;fisken&gt;&apos; is engraved on it.",
                             "made from <div class='cpw'>white</div> scales.") ==
               "made from <div class='cpw'>white</div> scales.<br/>\n&apos;&lt;fisken&gt;&apos; is engraved on it.");
}

// A text changed in the game, without codes, is not the zone's
BOOST_AUTO_TEST_CASE(changed_text_stays)
{
    BOOST_TEST(repaired_text("Abyssal Plate", "an abyssal plate") == "Abyssal Plate");
    BOOST_TEST(repaired_text("10 silver pieces", "a silver piece") == "10 silver pieces");
    BOOST_TEST(repaired_text("a sword (engraved: 'Bob')", "a sword") == "a sword (engraved: 'Bob')");
}

// With codes, and changed in the zone since: the zone's
BOOST_AUTO_TEST_CASE(mangled_and_changed_text_takes_the_zones)
{
    BOOST_TEST(repaired_text("Whomever holds the iVampiric ringOdefaultP heals.", "Whoever holds the Vampiric ring heals.") ==
               "Whoever holds the Vampiric ring heals.");
}

BOOST_AUTO_TEST_CASE(esc_codes_become_colours)
{
    BOOST_TEST(old_codes_to_html("\x1BpHoly Symbol\x1Bh") == "<div class='cpw'>Holy Symbol</div>");
    BOOST_TEST(old_codes_to_html("a \x1B"
                                 "bred\x1Bh and \x1Bkgreen") == "a <div class='cr'>red</div> and <div class='cpg'>green</div>");
    BOOST_TEST(old_codes_to_html("\x1Bivampiric ring\x1BOdefault\x1BP") == "<div class='cpn'>vampiric ring</div>");
    BOOST_TEST(old_codes_to_html("\x1BOobj_descr\x1BPThe herbs") == "<div class='obj_descr'>The herbs</div>");
    BOOST_TEST(old_codes_to_html("x\x1BIhidden\x1BJy\x1B[1;31mz") == "xyz");
}

// Without the ESC, only where a named colour shows the text is mangled
BOOST_AUTO_TEST_CASE(clan_tag_becomes_colours)
{
    BOOST_TEST(old_codes_to_html("the Strong OdefaultPb~mDrasnian Spiesb~hOdefaultP") ==
               "the Strong <div class='cr'>~</div><div class='cpb'>Drasnian Spies</div><div class='cr'>~</div>");
    // without a named colour left in the text, the letters stay letters
    BOOST_TEST(old_codes_to_html("a~bCd") == "a~bCd");
    // a '~' between other letters stays
    BOOST_TEST(old_codes_to_html("&apos;~Angel~&apos;OdefaultP") == "&apos;~Angel~&apos;");
}

BOOST_AUTO_TEST_CASE(letters_become_colours_where_sure)
{
    BOOST_TEST(old_codes_to_html("jxBanished from Drasnian Spies clanOdefaultP") ==
               "<div class='cpr'>Banished from Drasnian Spies clan</div>");
    BOOST_TEST(old_codes_to_html("jFh / dAh / lThOdefaultP") ==
               "<div class='cpr'>F</div> / <div class='cy'>A</div> / <div class='cpy'>T</div>");
    BOOST_TEST(old_codes_to_html("Jack B. Nimble OdefaultP") == "Jack B. Nimble ");
    BOOST_TEST(old_codes_to_html(" OdefaultPi[bKindred]hOdefaultP") == " <div class='cpn'>[</div><div class='cr'>Kindred]</div>");
    BOOST_TEST(old_codes_to_html("jxBannished from Warriors of Myth clanOdefaultP") ==
               "<div class='cpr'>Bannished from Warriors of Myth clan</div>");
    BOOST_TEST(old_codes_to_html("the iInvisible bDaemon ODEFAULTP") == "the <div class='cpn'>Invisible </div><div class='cr'>Daemon </div>");
    BOOST_TEST(old_codes_to_html("pHoly Symbolh") == "pHoly Symbolh");
    BOOST_TEST(old_codes_to_html("a bath with fish") == "a bath with fish");
}

// A saved DIL program's strings lose their old codes the way names do: quest_restrict@function's
// quest must still match the player's quest once the repair has cleaned its name
BOOST_AUTO_TEST_CASE(dil_variables_lose_their_codes)
{
    cNamelist quests;
    quests.AppendName("King Reward \x1b" "dQuest \x1b" "jComplete\x1b" "Odefault\x1b" "P");
    dilvar vars[4] = {};
    vars[0].type = DilVarType_e::DILV_SP;
    vars[0].val.string = str_dup("King Reward \x1b" "dQuest \x1b" "jComplete\x1b" "Odefault\x1b" "P");
    vars[1].type = DilVarType_e::DILV_SP;
    vars[1].val.string = str_dup("Doing the right quest might help."); // no codes: untouched
    vars[2].type = DilVarType_e::DILV_SLP;
    vars[2].val.namelist = &quests;
    vars[3].type = DilVarType_e::DILV_SP;
    vars[3].itype = DilIType_e::Global; // shared: left alone
    vars[3].val.string = str_dup("a \x1b" "dglobal\x1b" "h");

    repair_old_dil_vars(vars, 4);

    BOOST_TEST(vars[0].val.string == std::string("King Reward Quest Complete"));
    BOOST_TEST(vars[1].val.string == std::string("Doing the right quest might help."));
    BOOST_TEST(quests.Name(0) == std::string("King Reward Quest Complete"));
    BOOST_TEST(vars[3].val.string == std::string("a \x1b" "dglobal\x1b" "h"));
    for (int i : {0, 1, 3})
    {
        FREE(vars[i].val.string);
    }
}

BOOST_AUTO_TEST_CASE(dilcopy_arguments_lose_their_codes)
{
    char *list[] = {str_dup("pRescueOdefaultP"), str_dup("plain"), nullptr};
    dilargstype args = {};
    args.no = 3;
    args.dilarg[0].type = DilVarType_e::DILV_SP;
    args.dilarg[0].data.string = str_dup("Depose Emperor \x1b" "dQuest \x1b" "kOngoing\x1b" "Odefault\x1b" "P");
    args.dilarg[1].type = DilVarType_e::DILV_SLP;
    args.dilarg[1].data.stringlist = list;
    args.dilarg[2].type = DilVarType_e::DILV_INT;
    args.dilarg[2].data.num = 10;

    repair_old_dilcopy_args(args);

    BOOST_TEST(args.dilarg[0].data.string == std::string("Depose Emperor Quest Ongoing"));
    BOOST_TEST(list[0] == std::string("Rescue"));
    BOOST_TEST(list[1] == std::string("plain"));
    BOOST_TEST(args.dilarg[2].data.num == 10u);
    FREE(args.dilarg[0].data.string);
    FREE(list[0]);
    FREE(list[1]);
}

// A mangled title that lacks the zone's leading article is still the zone's, with what the game added
BOOST_AUTO_TEST_CASE(title_without_its_article_keeps_its_engraving)
{
    const std::string crown = "the <div class='cpw'>Khepresh </div><div class='cpb'>Crown</div>";
    BOOST_TEST(repaired_text("pKhepresh mCrownOdefaultP (engraved: 'Bock')", crown, true) == crown + " (engraved: 'Bock')");
    BOOST_TEST(repaired_text("iSleeves of the MindOdefaultP (broken)", "the Sleeves of the Mind", true) ==
               "the Sleeves of the Mind (broken)");
    // without codes the article rule doesn't apply: the text is the unit's own
    BOOST_TEST(repaired_text("anklet of speed", "an anklet of speed", true) == "anklet of speed");
}

// A coded title that is not the zone's is the unit's own (a renamed item); other texts take the zone's
BOOST_AUTO_TEST_CASE(renamed_title_stays_its_own)
{
    BOOST_TEST(repaired_text("mA dark blue bathrobeOdefaultP", "a dazzling robe", true) == "<div class='cpb'>A dark blue bathrobe</div>");
    BOOST_TEST(repaired_text("mA dark blue bathrobeOdefaultP", "a dazzling robe") == "a dazzling robe");
}

BOOST_AUTO_TEST_SUITE_END()
