#pragma once

#include <string>

class file_index_type;
class unit_data;

/**
 * Repairs the texts of units saved before version 78 (UNIT_VERSION_TEXTS_REPAIRED).
 *
 * Units saved before version 70 had colours as ESC + letter (ESC p bright white, ESC h back to
 * normal, see mplex/translate.h) and ESC O name ESC P (a named colour such as "default"). Until
 * October 2026 the converter to HTML removed only the ESC, the units were saved again at the new
 * version, and the letters stayed: "pHoly Symbolh", "a pair of isnakeskin bootsOdefaultP".
 * Names were never converted and can still hold the ESC codes.
 *
 * A unit with a zone copy takes the zone's text where its own is the zone's text with codes or
 * single letters added (or the same words with other markup): that undoes the codes, brings the
 * zone's colours and spelling fixes, and leaves texts that were changed in the game alone. A text
 * with no zone copy (a player's title, a letter) has its codes turned into the HTML colours.
 */

/// The first unit version whose texts never need this repair
#define UNIT_VERSION_TEXTS_REPAIRED 78

/// Loading repairs old units (vme -T turns it off, to list the texts as saved)
extern bool g_repair_old_texts;

/// An extra the repair leaves as saved, by its first name: $path, the old record of a player's
/// three guilds. Its text was only their initials, nothing reads it, and login_clean@guilds
/// converts it to guild entries and deletes it at the player's next login.
bool kept_as_saved(const char *first_name);

/// The text holds an old code: an ESC, or a named colour left without its ESC ("OdefaultP")
bool has_old_codes(const std::string &text);

/// The old codes in text as HTML colours. Without the ESC a letter is only a code where it is sure
/// to be one: a text with a named colour left in it, at the start of a word before a capital, and
/// an 'h' that ends a coloured run.
std::string old_codes_to_html(const std::string &text);

/// The text of a unit with a zone copy: the zone's text when the unit's is that text mangled
/// (see above), the unit's own text otherwise
std::string repaired_text(const std::string &saved, const std::string &zone);

/// Repairs a unit read from a file older than UNIT_VERSION_TEXTS_REPAIRED, against a fresh copy of
/// fi from its zone (a unit that has no zone file only gets its codes turned into HTML)
void repair_old_unit_texts(unit_data *u, file_index_type *fi);

/// A fresh copy of fi from its zone file, its programs not started and not in the unit list, or
/// nullptr when fi has none. Free it with free_zone_copy.
unit_data *read_zone_copy(file_index_type *fi);
void free_zone_copy(unit_data *zone);

/// Repairs a player's own texts: title, descriptions, extras and quests
void repair_old_player_texts(unit_data *pc);
