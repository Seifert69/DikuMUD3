#include "old_texts.h"

#include "bytestring.h"
#include "db.h"
#include "db_file.h"
#include "dil.h"
#include "extra.h"
#include "file_index_type.h"
#include "handler.h"
#include "reception.h"
#include "textutil.h"
#include "unit_data.h"
#include "utils.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <vector>

namespace
{
const char ESC = '\x1B';

// The colour class of an old colour letter, a .. p (mplex/translate.h): a .. h are the colours,
// i .. p the bright ones, in the order black, red, green, yellow, blue, magenta, cyan, white
std::string colour_class(char letter)
{
    const char *colours = "nrgybmcw";
    const int i = letter - 'a';
    return std::string(i < 8 ? "c" : "cp") + colours[i % 8];
}

bool is_colour_letter(char c)
{
    return c >= 'a' && c <= 'p';
}

bool is_background_letter(char c)
{
    return c >= 'q' && c <= 'x';
}

// The named colours found without their ESC in the player files, and the class each one is
struct NamedColour
{
    const char *name;
    const char *colour; // nullptr: back to the normal colour
};
const NamedColour named_colours[] = {
    {"default", nullptr},
    {"DEFAULT", nullptr},
    {"Default", nullptr},
    {"obj_descr", "obj_descr"},
    {"obj_desc", "obj_descr"},
    {"object_descr", "obj_descr"},
    {"obj_title", "obj_title"},
    {"hit_me", "hit_me"},
    {"shout_other", "shout_other"},
};

// The named colour that "O<name>P" at pos is, or nullptr
const NamedColour *named_colour_at(const std::string &s, size_t pos)
{
    if (s[pos] != 'O')
    {
        return nullptr;
    }
    for (const NamedColour &nc : named_colours)
    {
        const size_t len = strlen(nc.name);
        if (s.compare(pos + 1, len, nc.name) == 0 && pos + 1 + len < s.size() && s[pos + 1 + len] == 'P')
        {
            return &nc;
        }
    }
    return nullptr;
}

bool has_named_colour(const std::string &s)
{
    for (size_t i = 0; i < s.size(); i++)
    {
        if (named_colour_at(s, i))
        {
            return true;
        }
    }
    return false;
}

// The words of a text: without HTML tags and with its entities decoded (decodeHTMLEntity), with
// every run of spaces and line breaks as one space
// after[k] is where in s the character k of the words ends.
std::string words(const std::string &s, std::vector<size_t> *after = nullptr)
{
    std::string out;
    for (size_t i = 0; i < s.size();)
    {
        if (s[i] == '<')
        {
            const size_t end = s.find('>', i);
            if (end != std::string::npos)
            {
                i = end + 1;
                continue;
            }
        }
        char c = s[i];
        size_t len = 1;
        if (c == '&')
        {
            const char *p = s.c_str() + i;
            char decoded[8];
            if (decodeHTMLEntity(p, decoded) == 1) // one character; a longer UTF-8 one stays as written
            {
                c = decoded[0];
                len = p - (s.c_str() + i);
            }
        }
        i += len;
        if (isspace((unsigned char)c))
        {
            if (!out.empty() && out.back() != ' ')
            {
                out += ' ';
                if (after)
                {
                    after->push_back(i);
                }
            }
            continue;
        }
        out += c;
        if (after)
        {
            after->push_back(i);
        }
    }
    if (!out.empty() && out.back() == ' ')
    {
        out.pop_back();
        if (after)
        {
            after->pop_back();
        }
    }
    return out;
}

// How much of saved is zone with nothing but lower case letters added (codes that lost their ESC,
// or a spelling the zone has fixed since, "laying" for "lying"), with the letters right after it;
// npos when saved doesn't start that way
size_t zone_with_letters(const std::string &saved, const std::string &zone)
{
    size_t z = 0;
    size_t i = 0;
    for (; i < saved.size() && z < zone.size(); i++)
    {
        if (saved[i] == zone[z])
        {
            z++;
        }
        else if (!islower((unsigned char)saved[i]))
        {
            return std::string::npos;
        }
    }
    if (z < zone.size())
    {
        return std::string::npos;
    }
    while (i < saved.size() && islower((unsigned char)saved[i]))
    {
        i++;
    }
    return i;
}

// The text without the old codes that are certain (ESC codes, named colours), its letters kept
std::string without_sure_codes(const std::string &s)
{
    std::string out;
    for (size_t i = 0; i < s.size();)
    {
        if (s[i] == ESC)
        {
            const char code = i + 1 < s.size() ? s[i + 1] : 0;
            const char end[] = {ESC, code == 'O' ? 'P' : 'J', 0};
            const size_t e = (code == 'O' || code == 'I') ? s.find(end, i + 2) : std::string::npos;
            i = e != std::string::npos ? e + 2 : i + (isalpha((unsigned char)code) ? 2 : 1);
        }
        else if (const NamedColour *nc = named_colour_at(s, i))
        {
            i += strlen(nc->name) + 2;
        }
        else
        {
            out += s[i++];
        }
    }
    return out;
}

// The HTML for old codes, one colour open at a time
class Html
{
public:
    void open(const std::string &cls)
    {
        close();
        out += "<div class='" + cls + "'>";
        is_open = true;
    }
    void close()
    {
        if (is_open)
        {
            out += "</div>";
            is_open = false;
        }
    }
    std::string out;
    bool is_open = false;
};

// An 'h' at pos ends a coloured run, "Symbolh", rather than a word, "Myth": at the end of the
// text, before a code or punctuation, or before a space after initials ("jFh / dAh")
bool closing_h(const std::string &s, size_t pos)
{
    const size_t next = pos + 1;
    if (next >= s.size() || s[next] == ESC || named_colour_at(s, next) || strchr(".,;:!?)]'\"", s[next]))
    {
        return true;
    }
    if (s[next] != ' ')
    {
        return false;
    }
    size_t start = pos;
    while (start > 0 && isupper((unsigned char)s[start - 1]))
    {
        start--;
    }
    return start < pos;
}

void without_old_codes(cNamelist &names)
{
    for (ubit32 i = 0; i < names.Length(); i++)
    {
        if (has_old_codes(names.Name(i)))
        {
            names.Substitute(i, words(old_codes_to_html(names.Name(i))).c_str());
        }
    }
}

std::string joined(cNamelist &names)
{
    std::string s;
    for (ubit32 i = 0; i < names.Length(); i++)
    {
        s += std::string(i ? "|" : "") + names.Name(i);
    }
    return s;
}

extra_descr_data *same_names(extra_list &list, cNamelist &names)
{
    for (extra_descr_data *e = list.m_pList; e; e = e->next)
    {
        if (e->names.Length() == names.Length())
        {
            ubit32 i = 0;
            while (i < names.Length() && strcmp(e->names.Name(i), names.Name(i)) == 0)
            {
                i++;
            }
            if (i == names.Length())
            {
                return e;
            }
        }
    }
    return nullptr;
}

// Extras with no zone copy to compare with
void extras_to_html(extra_list &list)
{
    for (extra_descr_data *e = list.m_pList; e; e = e->next)
    {
        if (kept_as_saved(e->names.Name(0)))
        {
            continue;
        }
        if (has_old_codes(e->descr))
        {
            e->descr = old_codes_to_html(e->descr);
        }
        without_old_codes(e->names);
    }
}

// A unit's own texts, where there is no zone copy
void own_texts_to_html(unit_data *u)
{
    for (std::string *s : {u->getTitlePtr(), u->getDescriptionOfOutsidePtr(), u->getDescriptionOfInsidePtr()})
    {
        if (has_old_codes(*s))
        {
            *s = old_codes_to_html(*s);
        }
    }
    extras_to_html(u->getExtraList());
}
} // namespace

bool g_repair_old_texts = true;

bool kept_as_saved(const char *first_name)
{
    return first_name && strcmp(first_name, "$path") == 0;
}

bool has_old_codes(const std::string &text)
{
    return text.find(ESC) != std::string::npos || has_named_colour(text);
}

std::string old_codes_to_html(const std::string &s)
{
    Html html;
    // Without a named colour left in the text, a letter could just as well be a letter
    const bool stray = has_named_colour(s);
    bool after_code = false; // a word starts after a code, too

    for (size_t i = 0; i < s.size();)
    {
        const bool word_start = i == 0 || after_code || strchr(" ([\"'", s[i - 1]);
        after_code = true;
        if (s[i] == ESC)
        {
            const char code = i + 1 < s.size() ? s[i + 1] : 0;
            if (code == 'h')
            {
                html.close();
                i += 2;
            }
            else if (is_colour_letter(code))
            {
                html.open(colour_class(code));
                i += 2;
            }
            else if (code == 'O' || code == 'I')
            {
                // ESC O name ESC P picks a named colour; ESC I .. ESC J was never shown
                const char end[] = {ESC, code == 'O' ? 'P' : 'J', 0};
                const size_t e = s.find(end, i + 2);
                if (e == std::string::npos)
                {
                    i += 2;
                    continue;
                }
                const std::string name = s.substr(i + 2, e - i - 2);
                if (code == 'O' && strcasecmp(name.c_str(), "default") == 0)
                {
                    html.close();
                }
                else if (code == 'O' && !name.empty() &&
                         std::all_of(name.begin(), name.end(), [](char ch) { return isalnum((unsigned char)ch) || ch == '_'; }))
                {
                    html.open(name);
                }
                i = e + 2;
            }
            else if (code == '[')
            {
                // ANSI: up to and including its final letter
                i += 2;
                while (i < s.size() && !isalpha((unsigned char)s[i]))
                {
                    i++;
                }
                i++;
            }
            else
            {
                i += isalpha((unsigned char)code) ? 2 : 1; // background and the other codes go
            }
            continue;
        }

        if (const NamedColour *nc = named_colour_at(s, i))
        {
            if (nc->colour)
            {
                html.open(nc->colour);
            }
            else
            {
                html.close();
            }
            i += strlen(nc->name) + 2;
            continue;
        }

        if (stray && is_colour_letter(s[i]) && i + 2 < s.size() && s[i + 1] == '~' &&
            ((word_start && is_colour_letter(s[i + 2]) && i + 3 < s.size() && isupper((unsigned char)s[i + 3])) ||
             (!word_start && s[i + 2] == 'h')))
        {
            // A clan tag, a coloured '~' on each side of the name: "b~mDrasnian Spiesb~h"
            html.open(colour_class(s[i]));
            html.out += '~';
            if (s[i + 2] == 'h')
            {
                html.close();
            }
            else
            {
                html.open(colour_class(s[i + 2]));
            }
            i += 3;
            continue;
        }

        if (stray && is_colour_letter(s[i]) && word_start)
        {
            // A colour letter (and a background letter after it) before a capital or a bracket
            size_t next = i + 1;
            if (next < s.size() && is_background_letter(s[next]))
            {
                next++;
            }
            if (next < s.size() && (isupper((unsigned char)s[next]) || strchr("[(<", s[next])))
            {
                html.open(colour_class(s[i]));
                i = next;
                continue;
            }
        }

        if (stray && html.is_open && s[i] == 'h' && !word_start && s[i - 1] != ' ' && closing_h(s, i))
        {
            html.close(); // the 'h' that ends a coloured run, "Symbolh"
            i++;
            continue;
        }

        html.out += s[i++];
        after_code = false;
    }
    html.close();
    return html.out;
}

std::string repaired_text(const std::string &saved, const std::string &zone, bool keep_own)
{
    if (saved == zone)
    {
        return saved;
    }
    const bool coded = has_old_codes(saved);
    const std::string uncoded = coded ? without_sure_codes(saved) : saved;
    std::vector<size_t> after;
    const std::string saved_words = words(uncoded, &after);
    const std::string zone_words = words(zone);
    if (saved_words == zone_words)
    {
        return zone;
    }
    // The zone's words, and for a text with codes also without a leading article the saved text
    // lacks ("pKhepresh mCrown" for "the Khepresh Crown")
    std::vector<std::string> zone_forms{zone_words};
    for (const char *article : {"a pair of ", "the ", "an ", "a ", "some "})
    {
        if (!coded)
        {
            break;
        }
        const size_t n = strlen(article);
        if (strncasecmp(zone_words.c_str(), article, n) == 0 && strncasecmp(saved_words.c_str(), article, n) != 0)
        {
            zone_forms.push_back(zone_words.substr(n));
            break;
        }
    }
    for (const std::string &form : zone_forms)
    {
        if (form.empty())
        {
            continue;
        }
        const size_t end = zone_with_letters(saved_words, form);
        if (end == saved_words.size())
        {
            return zone;
        }
        if (coded && end != std::string::npos && saved_words[end] == ' ')
        {
            // What the game added, "(engraved: ...)" or "(full)", as it was saved: its own line
            // breaks and entities
            return zone + uncoded.substr(after[end - 1]);
        }
    }
    if (coded)
    {
        // Otherwise a title is the unit's own (a renamed item, a prize's month); other texts are
        // the zone's in an older wording
        return (zone.empty() || keep_own) ? old_codes_to_html(saved) : zone;
    }
    return saved;
}

unit_data *read_zone_copy(file_index_type *fi)
{
    if (fi == nullptr || fi->getFilepos() < 1)
    {
        return nullptr;
    }
    // Not read_unit(fi, FALSE): that is for rooms, and reads into the shared g_FileBuffer. Reading
    // the copy must not count against the unit being read (g_nCorrupt).
    const int corrupt = g_nCorrupt;
    CByteBuffer buf;
    read_unit_datafile(fi, &buf);
    unit_data *zone = read_unit_string(&buf, fi->getType(), fi->getLength(), "zone copy", FALSE);
    if (g_nCorrupt && zone)
    {
        extract_unit(zone); // read_unit_string's slime, already in the unit list
        zone = nullptr;
    }
    g_nCorrupt = corrupt;
    return zone;
}

void free_zone_copy(unit_data *zone)
{
    // As the game removes a unit: its functions first, while it is whole (they free their data)
    while (zone->getFunctionPointer())
    {
        destroy_fptr(zone, zone->getFunctionPointer());
    }
    delete zone;
}

void repair_old_unit_texts(unit_data *u, file_index_type *fi)
{
    // A slime's texts are its own ("The slimy remains of ..."), not the plain slime's
    unit_data *zone = fi == g_slime_fi ? nullptr : read_zone_copy(fi);
    if (zone == nullptr)
    {
        own_texts_to_html(u);
        without_old_codes(u->getNames()); // a player's own names are left alone
        return;
    }

    // The zone's names when the unit's have codes or are the zone's with letters added (an empty
    // list of the zone's never: a program named the unit, as the tailor does), with the unit's
    // own names that the zone doesn't have kept after them, without their codes: names a program
    // gave it ("shirt", the recipient a package is for), which DIL looks up. "|" can't be in a
    // code, so a code is never split between two names.
    const std::string names = joined(u->getNames());
    const std::string zone_names = joined(zone->getNames());
    if (!zone_names.empty() &&
        (has_old_codes(names) || (names != zone_names && zone_with_letters(names, zone_names) == names.size())))
    {
        cNamelist own;
        own.CopyList(&u->getNames());
        without_old_codes(own);
        u->getNames().Free();
        u->getNames().CopyList(&zone->getNames());
        for (ubit32 i = 0; i < own.Length(); i++)
        {
            const std::string name = own.Name(i);
            bool zones = name.empty();
            for (ubit32 z = 0; !zones && z < zone->getNames().Length(); z++)
            {
                const std::string zone_name = words(zone->getNames().Name(z));
                zones = strcasecmp(name.c_str(), zone_name.c_str()) == 0 || zone_with_letters(name, zone_name) == name.size();
            }
            if (!zones)
            {
                u->getNames().AppendName(name.c_str());
            }
        }
    }
    else
    {
        without_old_codes(u->getNames());
    }

    u->setTitle(repaired_text(u->getTitle(), zone->getTitle(), true));
    u->setDescriptionOfOutside(repaired_text(u->getDescriptionOfOutside(), zone->getDescriptionOfOutside()));
    u->setDescriptionOfInside(repaired_text(u->getDescriptionOfInside(), zone->getDescriptionOfInside()));
    for (extra_descr_data *e = u->getExtraList().m_pList; e; e = e->next)
    {
        if (kept_as_saved(e->names.Name(0)))
        {
            continue;
        }
        without_old_codes(e->names);
        const extra_descr_data *ze = same_names(zone->getExtraList(), e->names);
        if (ze)
        {
            e->descr = repaired_text(e->descr, ze->descr);
        }
        else if (has_old_codes(e->descr))
        {
            e->descr = old_codes_to_html(e->descr);
        }
    }

    free_zone_copy(zone);
}

void repair_old_player_texts(unit_data *pc)
{
    own_texts_to_html(pc);
    extras_to_html(PC_QUEST(pc));
}

namespace
{
// A string as without_old_codes makes a name of it, in place (malloc'd, as DIL's are)
void plain_string(char *&s)
{
    if (s && has_old_codes(s))
    {
        char *plain = str_dup(words(old_codes_to_html(s)).c_str());
        FREE(s);
        s = plain;
    }
}
} // namespace

void repair_old_dil_vars(dilvar *vars, int count)
{
    for (int i = 0; vars && i < count; i++)
    {
        dilvar &v = vars[i];
        if (v.itype == DilIType_e::Global)
        {
            continue; // shared with other programs, not this unit's
        }
        if (v.type == DilVarType_e::DILV_SP)
        {
            plain_string(v.val.string);
        }
        else if (v.type == DilVarType_e::DILV_SLP && v.val.namelist)
        {
            without_old_codes(*v.val.namelist);
        }
    }
}

void repair_old_dilcopy_args(dilargstype &args)
{
    for (int j = 0; j < args.no; j++)
    {
        if (args.dilarg[j].type == DilVarType_e::DILV_SP)
        {
            plain_string(args.dilarg[j].data.string);
        }
        else if (args.dilarg[j].type == DilVarType_e::DILV_SLP)
        {
            for (char **sl = args.dilarg[j].data.stringlist; sl && *sl; sl++)
            {
                plain_string(*sl);
            }
        }
    }
}

void repair_old_dil_strings(unit_data *u)
{
    for (unit_fptr *f = u->getFunctionPointer(); f; f = f->getNext())
    {
        if (f->getFunctionPointerIndex() == SFUN_DIL_INTERNAL && f->getData())
        {
            // Frame 0 is what was saved: the template's arguments and variables
            dilframe &frame = static_cast<dilprg *>(f->getData())->frame[0];
            if (frame.tmpl)
            {
                repair_old_dil_vars(frame.vars, frame.tmpl->varc);
            }
        }
        else if (f->getFunctionPointerIndex() == SFUN_DILCOPY_INTERNAL && f->getData())
        {
            repair_old_dilcopy_args(*static_cast<dilargstype *>(f->getData())); // not started yet
        }
    }
}
