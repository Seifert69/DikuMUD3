/*
 $Author: All $
 $RCSfile: convert.cpp,v $
 $Date: 2005/06/28 20:17:48 $
 $Revision: 2.7 $
 */
#include "affect.h"
#include "constants.h"
#include "db.h"
#include "db_file.h"
#include "extra.h"
#include "formatter.h"
#include "handler.h"
#include "nanny.h"
#include "old_texts.h"
#include "pcsave.h"
#include "reception.h"
#include "skills.h"
#include "textutil.h"
#include "utility.h"
#include "utils.h"
#include "zon_basis.h"

#include <dirent.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <tuple>

#include <boost/filesystem/directory.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>

namespace fs = boost::filesystem;

char player_directory[1024] = "\0";
int max_id = -1;
int top_id = 200000;
ubit8 *ids = nullptr; /** For checking duplicate players... */

#define OUTPUT_DIR "lib/"

int sel_name(const dirent *dptr)
{
    if (strchr(dptr->d_name, '.') == nullptr)
    {
        return 1;
    }
    return 0;
}

void convert_free_unit(unit_data *u)
{
    while (u->getUnitContains())
    {
        convert_free_unit(u->getUnitContains());
    }

    u->setUnitAffected(nullptr);
    u->setFunctionPointer(nullptr);

    unit_from_unit(u);
    remove_from_unit_list(u);

    delete u;
}

void free_inventory(unit_data *u)
{
    unit_data *tmp = nullptr;
    unit_data *nxt = nullptr;

    for (tmp = u; tmp; tmp = nxt)
    {
        nxt = tmp->getNext();
        convert_free_unit(tmp);
    }
}

int days_old(time_t last_logon)
{
    return (int)(difftime(time(nullptr), last_logon) / SECS_PER_REAL_DAY);
}

unit_data *convert_item(unit_data *u, unit_data *pc, int bList)
{
    if (bList)
    {
        if (u->getFileIndex()->getZone()->getName() == "treasure")
        {
            extra_descr_data *ed = u->getExtraList().m_pList;
            std::cout << std::endl << u->getFileIndexName() << "@treasure" << std::endl;
            if (ed)
            {
                bool found = false;
                for (; ed; ed = ed->next)
                {
                    if (ed->names.StrStr("$piname"))
                    {
                        if (found == false)
                        {
                            std::cout << "Owned by:  ";
                            found = true;
                        }

                        std::cout << ed->descr.c_str() << " ";
                    }
                }
                std::cout << std::endl;
            }
        }

        return u;
    }

    if (u->isObj())
    {
        u->setSize(pc->getSize());
    }

    return u;
}

void convert_inventory(unit_data *u, unit_data *pc, int bList = FALSE)
{
    unit_data *bla = nullptr;

    if (u == nullptr)
    {
        return;
    }

    convert_inventory(u->getUnitContains(), pc, bList);

    convert_inventory(u->getNext(), pc, bList);

    bla = convert_item(u, pc, bList);

    assert(!u->is_destructed());

    if (bla != u)
    {
        unit_data *tmpu = nullptr;

        assert(u->getUnitIn());

        unit_to_unit(bla, u->getUnitIn());

        while (u->getUnitContains())
        {
            tmpu = u->getUnitContains();
            unit_from_unit(tmpu);
            unit_to_unit(tmpu, bla);
        }

        unit_from_unit(u);
        convert_free_unit(u);
    }
}

/**
 * This procedure makes any conversion you might want on every player in
 * the playerfile, including affects and inventory
 */
void convert_player(unit_data *pc)
{
    ;
}

/**
 * @returns TRUE if Ok.
 */
int sanity_check(unit_data *u)
{
    if (g_nCorrupt == TRUE)
    {
        printf("Corrupted unit in READ.");
        return FALSE;
    }

    if (PC_ID(u) > top_id)
    {
        printf("Maximum ID exceeded: %d > top id %d", PC_ID(u), top_id);
        return FALSE;
    }

    if (PC_ID(u) < 0)
    {
        printf("Illegal ID < 0!");
        return FALSE;
    }

    if ((u->getCurrentHitpoints() > 10000) || (u->getMaximumHitpoints() > 10000))
    {
        printf("Corrupted UNIT HITPOINTS");
        return FALSE;
    }

    if (!u->isPC())
    {
        printf("Not a player!");
        return FALSE;
    }

    if (PC_TIME(u).getPlayerCharacterCreationTime() > time(nullptr))
    {
        printf("Corrupted creation time.");
        return FALSE;
    }

    if (PC_TIME(u).getPlayerLastConnectTime() > time(nullptr))
    {
        printf("Corrupted connect time.");
        return FALSE;
    }

    if (CHAR_RACE(u) >= PC_RACE_MAX)
    {
        printf("Corrupted RACE");
        return FALSE;
    }

    if (!u->getUnitContains() && (u->getWeight() != u->getBaseWeight()))
    {
        printf("Fixed illegal weight.\n");
        u->setWeight(u->getBaseWeight());
    }

    return TRUE;
}

int shall_delete(unit_data *pc)
{
    int days = 0;

    days = days_old(PC_TIME(pc).getPlayerLastConnectTime());

    /* Player which have paid at some point in time remain almost permanent. */
    if (PC_ACCOUNT(pc).getTotalCredit() > 0)
    {
        return FALSE;
    }

    if ((days > 60) && (CHAR_LEVEL(pc) <= START_LEVEL + 4))
    {
        std::cout << "2 month inactivity and less than lvl 5 Will delete ";
        return TRUE;
    }

    if ((days > 185) && (CHAR_LEVEL(pc) <= START_LEVEL + 8))
    {
        std::cout << "1/2 year inactivity and less than lvl 8 Will delete ";
        return TRUE;
    }

    return FALSE;
}

int shall_exclude(const char *name)
{
    char buf[256];
    int result = 0;

    result = _parse_name(name, buf);

    if (result == 3)
    {
        std::cout << "Name in Badnames will delete\n";
        return TRUE;
    }

    if (result == 2)
    {
        std::cout << "Name in Badstrings will delete\n";
        return TRUE;
    }

    if (result != 0)
    {
        std::cout << "Name illegal will delete\n";
        return TRUE;
    }

    return FALSE;
}

unit_data *convert_load_player(const char *name)
{
    unit_data *ch = nullptr;

    if (!player_exists(name))
    {
        /* printf("No such player.\n"); */
        return nullptr;
    }

    ch = load_player(name);

    if (ch == nullptr)
    {
        printf("NULL.\n");
        return nullptr;
    }

    insert_in_unit_list(ch);
    unit_to_unit(ch, g_destroy_room);

    if (shall_exclude(name))
    {
        printf("EXCLUDED.\n");
        convert_free_unit(ch);
        return nullptr;
    }

    if (!sanity_check(ch))
    {
        printf("SANITY ERROR.\n");
        convert_free_unit(ch);
        return nullptr;
    }

    if (PC_ID(ch) > top_id)
    {
        printf("TOP ID ERROR %d vs %d.\n", PC_ID(ch), top_id);
        convert_free_unit(ch);
        return nullptr;
    }

    if (PC_ID(ch) > max_id)
    {
        max_id = PC_ID(ch);
    }

    return ch;
}

const char *isodate(tm *t)
{
    static std::string isodate;

    isodate = diku::format_to_str("%04d-%02d-%02d", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday);
    return isodate.c_str();
}

/// names[i], or "UNDEFINED" when i is out of range or not defined (the race and profession
/// tables can have gaps, so sprinttype()'s count up to the first nullptr is too short).
static const char *table_name(int i, const char *names[], int max)
{
    return (0 <= i && i < max && names[i]) ? names[i] : "UNDEFINED";
}

/// The email and maiden name columns, empty when not set. ';' becomes ',' and line breaks
/// become spaces, so that every character is one line with the same columns.
std::string GetInfo(unit_data *pc)
{
    std::string s;
    for (const char *key : {"$email", "$maiden"})
    {
        if (extra_descr_data *e = PC_INFO(pc).find_raw(key))
        {
            for (char ch : e->descr)
            {
                s += ch == ';' ? ',' : (ch == '\n' || ch == '\r') ? ' ' : ch;
            }
        }
        s += ";";
    }
    return s;
}

void clist()
{
    void boot_global_dil(void);
    
    std::string ipath;
    /*
        std::cout << "\nEnter the full path to the root player directory for example '/home/mud/vme2.0/lib/ply' or \n<enter> for the one
    listed in the server.cfg file:  "; char cpath[1024]; cpath[0]=0; std::cin.ignore(); std::cin.getline(cpath,1024); ipath=cpath;
    */
    if (ipath.empty())
    {
        ipath = g_cServerConfig.getFileInLibDir("ply");
    }

    fs::path full_path(ipath);

    unsigned long file_count = 0;
    unsigned long dir_count = 0;
    unsigned long err_count = 0;
    time_info_data tid2;

    unit_data *pc = nullptr;

    if (!fs::exists(full_path))
    {
        std::cout << "\nNot found: " << full_path << std::endl;
        return;
    }

    if (fs::is_directory(full_path))
    {
        std::cout << "\nIn directory: " << full_path << "\n\n";
        fs::directory_iterator end_iter;
        std::string path_end = "";

        // Every character's line has these 18 columns (deploy/vme_list_stats.py reads them).
        std::cout << "name;id;Level;Admin;days since login;email;maiden;created;birth;played;"
                     "race;profession;sex;virtual level;created epoch;last connect epoch;played seconds;flags"
                  << std::endl;

        boot_global_dil();

        for (char c = 'a'; c <= 'z'; c++)
        {
            path_end = c;
            full_path = ipath + "/" + path_end;
            if (!fs::exists(full_path))
            {
                std::cout << "\nNot found: " << full_path << std::endl;
                continue;
            }

            if (!fs::is_directory(full_path))
            {
                continue;
            }
            // std::cout << "\nIn directory: " << full_path << "\n\n";

            for (fs::directory_iterator dir_itr(full_path); dir_itr != end_iter; ++dir_itr)
            {
                std::string temp;
                try
                {
                    if (fs::is_directory(*dir_itr))
                    {
                        ++dir_count;
                    }
                    else if (dir_itr->path().filename().string().find(".") == std::string::npos)
                    {
                        ++file_count;

                        // A name in etc/badnames or etc/badstrings, or an illegal one: the file is fine,
                        // but the game won't let the character log in.
                        temp = dir_itr->path().filename().string();
                        char name_buf[256];
                        if (_parse_name(temp.c_str(), name_buf) != 0)
                        {
                            std::cout << dir_itr->path() << ";ERROR: BARRED\n";
                            continue;
                        }

                        // Loading prints its own complete lines (sanity check), so the character's line
                        // starts only after it.
                        pc = convert_load_player(temp.c_str());
                        if (pc == nullptr)
                        {
                            std::cout << dir_itr->path() << ";ERROR: Corrupt\n";
                            continue;
                        }
                        shall_exclude(pc->getNames().Name()); // the name inside the file

                        std::cout << dir_itr->path() << ";";

                        std::cout << PC_ID(pc) << ";" << (int)CHAR_LEVEL(pc) << ";" << (IS_MORTAL(pc) ? " PLY  " : "ADMIN") << ";"
                                  << days_old(PC_TIME(pc).getPlayerLastConnectTime()) << ";";

                        std::cout << GetInfo(pc);

                        const char *flags = "";
                        if (ids[PC_ID(pc)])
                        {
                            flags = "Duplicate ID!";
                        }
                        else
                        {
                            ids[PC_ID(pc)] = 1;
                        }

                        bool tmp = false;

                        const auto creation_time = PC_TIME(pc).getPlayerCharacterCreationTime();
                        tm *t = gmtime(&creation_time);
                        std::cout << isodate(t) << ";";

                        const auto birthday = PC_TIME(pc).getPlayerBirthday();
                        t = gmtime(&birthday);
                        std::cout << isodate(t) << ";";

                        time_t secs = static_cast<time_t>(PC_TIME(pc).getTotalTimePlayedInSeconds());

                        time_t val = 0;
                        val = secs / SECS_PER_REAL_HOUR;
                        tid2.setHours(val % 24);
                        tid2.setDay(val / 24);
                        tid2.setMonth(-1);
                        tid2.setYear(val / (365 * 24));

                        if (tid2.getYear() > 0)
                        {
                            std::cout << " " << tid2.getYear() << " years";
                            tmp = true;
                        }
                        if (tid2.getDay() > 0)
                        {
                            std::cout << " " << tid2.getDay() << " days";
                            tmp = true;
                        }
                        if (tid2.getHours() > 0)
                        {
                            std::cout << " " << tid2.getHours() << " hours";
                            tmp = true;
                        }
                        if (tmp)
                        {
                            std::cout << ".";
                        }
                        else
                        {
                            std::cout << " Less than an hour";
                        }

                        std::cout << ";" << table_name(CHAR_RACE(pc), g_pc_races, PC_RACE_MAX) << ";"
                                  << table_name(PC_PROFESSION(pc), g_professions, PROFESSION_MAX) << ";"
                                  << sprinttype(nullptr, pc->getSex(), g_char_sex) << ";" << PC_VIRTUAL_LEVEL(pc) << ";" << creation_time
                                  << ";" << PC_TIME(pc).getPlayerLastConnectTime() << ";" << secs << ";" << flags << "\n";

                        convert_free_unit(pc);
                    }
                }
                catch (const std::exception &ex)
                {
                    ++err_count;
                    std::cout << dir_itr->path() << ";ERROR: " << ex.what() << std::endl;
                }
            }
        }

        std::cout << "Maximum ID was " << max_id << " / Top " << top_id << "\n";
        std::cout << "\n" << file_count << " files\n" << dir_count << " directories\n" << err_count << " errors\n";
    }
    else // must be a file
    {
        std::cout << "\nFound: " << full_path << "\n";
    }
}

void convert_file()
{
    std::string ipath{g_cServerConfig.getFileInLibDir("ply")};
    fs::path full_path(ipath);

    unsigned long file_count = 0;
    unsigned long dir_count = 0;
    unsigned long err_count = 0;

    unit_data *pc = nullptr;

    if (!fs::exists(full_path))
    {
        std::cout << "\nNot found: " << full_path << std::endl;
        return;
    }

    if (fs::is_directory(full_path))
    {
        std::cout << "\nIn directory: " << full_path << "\n\n";
        fs::directory_iterator end_iter;
        std::string path_end = "";
        for (char c = 'a'; c <= 'z'; c++)
        {
            path_end = c;
            full_path = ipath + "/" + path_end;
            if (!fs::exists(full_path))
            {
                std::cout << "\nNot found: " << full_path << std::endl;
                continue;
            }

            if (!fs::is_directory(full_path))
            {
                continue;
            }
            std::cout << "\nIn directory: " << full_path << "\n\n";

            for (fs::directory_iterator dir_itr(full_path); dir_itr != end_iter; ++dir_itr)
            {
                std::string temp;
                try
                {
                    if (fs::is_directory(*dir_itr))
                    {
                        ++dir_count;
                    }
                    else if (dir_itr->path().filename().string().find(".") == std::string::npos)
                    {
                        ++file_count;
                        std::cout << dir_itr->path() << "\n";

                        temp = dir_itr->path().filename().string();
                        pc = convert_load_player(temp.c_str());

                        if (pc == nullptr)
                        {
                            std::cout << "Corrupt Player ERASED." << std::endl;
                            delete_player(temp.c_str(), "convert, a corrupt file");
                            continue;
                        }

                        if (ids[PC_ID(pc)])
                        {
                            std::cout << "Duplicate ID! (" << (signed long)PC_ID(pc) << ")" << std::endl;
                        }
                        else
                        {
                            ids[PC_ID(pc)] = 1;
                        }

                        std::cout << pc->getNames().Name() << " Lvl [" << CHAR_LEVEL(pc) << "] " << (IS_MORTAL(pc) ? "   " : "ADMIN")
                                  << std::endl;

                        std::cout.flush();
                        load_contents(temp.c_str(), pc);
                        convert_player(pc);
                        save_player(pc);
                        save_player_contents(pc, TRUE);

                        convert_free_unit(pc);
                    }
                }
                catch (const std::exception &ex)
                {
                    ++err_count;
                    std::cout << dir_itr->path() << " " << ex.what() << std::endl;
                }
            }
        }

        std::cout << "\n" << file_count << " files\n" << dir_count << " directories\n" << err_count << " errors\n";
    }
    else // must be a file
    {
        std::cout << "\nFound: " << full_path << "\n";
    }
} /*end of convert_file*/

void cleanup()
{
    std::string ipath{g_cServerConfig.getFileInLibDir("ply")};

    fs::path full_path(ipath);

    unsigned long file_count = 0;
    unsigned long players_deleted = 0;
    unsigned long players_converted = 0;
    unsigned long dir_count = 0;
    unsigned long err_count = 0;

    unit_data *pc = nullptr;
    unit_data *void_char = new_unit_data(UNIT_ST_NPC, nullptr); // Would be preferable to have a file_index_type passed here

    if (!fs::exists(full_path))
    {
        std::cout << "\nNot found: " << full_path << std::endl;
        return;
    }

    if (fs::is_directory(full_path))
    {
        std::cout << "\nIn directory: " << full_path << "\n\n";
        fs::directory_iterator end_iter;
        std::string path_end = "";
        for (char c = 'a'; c <= 'z'; c++)
        {
            path_end = c;
            full_path = ipath + "/" + path_end;
            if (!fs::exists(full_path))
            {
                std::cout << "\nNot found: " << full_path << std::endl;
                continue;
            }

            if (!fs::is_directory(full_path))
            {
                continue;
            }
            std::cout << "\nIn directory: " << full_path << "\n\n";

            for (fs::directory_iterator dir_itr(full_path); dir_itr != end_iter; ++dir_itr)
            {
                std::string temp;
                try
                {
                    if (fs::is_directory(*dir_itr))
                    {
                        ++dir_count;
                    }
                    else if (dir_itr->path().filename().string().find(".") == std::string::npos)
                    {
                        ++file_count;
                        std::cout << dir_itr->path() << "\n";

                        temp = dir_itr->path().filename().string();
                        std::cout << temp;
                        pc = convert_load_player(temp.c_str());

                        if (pc == nullptr)
                        {
                            std::cout << "Corrupt Player ERASED." << std::endl;
                            delete_player(temp.c_str(), "convert, a corrupt file");
                            ++players_deleted;
                            continue;
                        }

                        if (str_ccmp(temp.c_str(), pc->getNames().Name()))
                        {
                            std::cout << "Name in file doesn't match filename." << std::endl;
                            convert_free_unit(pc);
                            delete_player(temp.c_str(), "convert, the name in the file isn't the file's");
                            ++players_deleted;
                            continue;
                        }

                        std::cout << pc->getNames().Name() << "]  Lvl " << CHAR_LEVEL(pc) << "]  " << (IS_MORTAL(pc) ? "   " : "ADMIN");

                        if (shall_delete(pc))
                        {
                            convert_free_unit(pc);
                            delete_player(temp.c_str(), "convert, inactive");
                            ++players_deleted;
                            continue;
                        }

                        std::cout.flush();

                        void_char->setUnitContains(nullptr);
                        load_contents(temp.c_str(), void_char);
                        if (void_char->getUnitContains())
                        {
                            std::cout << "  INV";
                            convert_inventory(void_char->getUnitContains(), pc, TRUE);
                            free_inventory(void_char->getUnitContains());
                        }

                        convert_free_unit(pc);
                        ++players_converted;
                    }
                }
                catch (const std::exception &ex)
                {
                    ++err_count;
                    std::cout << dir_itr->path() << " " << ex.what() << std::endl;
                }
            }
        }

        std::cout << "Players deleted:  " << players_deleted << std::endl << "Players converted:  " << players_converted << std::endl;
        std::cout << "\n" << file_count << " files\n" << dir_count << " directories\n" << err_count << " errors\n";
    }
    else // must be a file
    {
        std::cout << "\nFound: " << full_path << "\n";
    }

    return;
}

/**********************************************************************************
 * vme -T: the texts of every player file and inventory, read only, for finding texts
 * that old conversions mangled (colour codes left as letters, "OdefaultP" and the like) and
 * checking what the repair makes of them (old_texts.h).
 * Writes player_texts.tsv in the current directory, one line per distinct text:
 *   where  symname  field  saved text  zone's text  repaired text  count
 * where is "pc" (the player's own texts, which have no zone copy), "inv" (a unit in an
 * inventory) or "store" (a unit DIL saved with store(), in lib/dilfiles/units). The repaired text is what loading the file makes of it: each inventory is
 * loaded twice, as saved and with the repair, and the player's texts go through
 * repair_old_player_texts as at login. An inventory unit's text is listed when it differs from
 * the zone's or the repair changes it; the player's own texts are all listed. Tabs and line breaks in texts are written as \t, \n and \r. The
 * players' administration info (email, maiden name) is never read.
 */
namespace
{
using TextKey = std::tuple<std::string, std::string, std::string, std::string, std::string, std::string>;
std::map<TextKey, int> g_texts;
std::map<file_index_type *, unit_data *> g_zone_copies;

std::string tsv(const std::string &s)
{
    std::string out;
    for (char ch : s)
    {
        switch (ch)
        {
            case '\t':
                out += "\\t";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\\':
                out += "\\\\";
                break;
            default:
                out += ch;
        }
    }
    return out;
}

std::string names_text(const cNamelist &names)
{
    std::string s;
    for (ubit32 i = 0; names.Name(i); i++)
    {
        s += (i ? " | " : "") + std::string(names.Name(i));
    }
    return s;
}

void add_text(const char *where,
              const std::string &sym,
              const std::string &field,
              const std::string &saved,
              const std::string &zone,
              const std::string &repaired)
{
    if (saved != zone || saved != repaired)
    {
        g_texts[{where, sym, field, saved, zone, repaired}]++;
    }
}

// The zone's own copy of fi, read once; none for a slimed unit
unit_data *zone_copy(file_index_type *fi)
{
    auto it = g_zone_copies.find(fi);
    if (it != g_zone_copies.end())
    {
        return it->second;
    }
    unit_data *u = (fi && fi != g_slime_fi) ? read_zone_copy(fi) : nullptr;
    g_zone_copies[fi] = u;
    return u;
}

std::string zone_extra(const unit_data *z, const cNamelist &names)
{
    const std::string wanted = names_text(names);
    for (const extra_descr_data *e = z ? z->getExtraList().m_pList : nullptr; e; e = e->next)
    {
        if (names_text(e->names) == wanted)
        {
            return e->descr;
        }
    }
    return "";
}

// The same units loaded as saved (u) and repaired (r)
void unit_texts(unit_data *u, unit_data *r, const char *where)
{
    for (; u && r; u = u->getNext(), r = r->getNext())
    {
        unit_texts(u->getUnitContains(), r->getUnitContains(), where);

        const unit_data *z = zone_copy(u->getFileIndex());
        const std::string sym = u->getFileIndexSymName();
        add_text(where, sym, "names", names_text(u->getNames()), z ? names_text(z->getNames()) : "", names_text(r->getNames()));
        add_text(where, sym, "title", u->getTitle(), z ? z->getTitle() : "", r->getTitle());
        add_text(where, sym, "descr", u->getDescriptionOfOutside(), z ? z->getDescriptionOfOutside() : "", r->getDescriptionOfOutside());
        add_text(where, sym, "inside", u->getDescriptionOfInside(), z ? z->getDescriptionOfInside() : "", r->getDescriptionOfInside());
        const extra_descr_data *re = r->getExtraList().m_pList;
        for (const extra_descr_data *e = u->getExtraList().m_pList; e; e = e->next, re = re ? re->next : nullptr)
        {
            add_text(where, sym, "extra " + names_text(e->names), e->descr, zone_extra(z, e->names), re ? re->descr : "");
        }
    }
}

// What a list of extras holds, for comparing after the repair
std::vector<std::pair<std::string, std::string>> extras_of(const extra_list &list)
{
    std::vector<std::pair<std::string, std::string>> v;
    for (const extra_descr_data *e = list.m_pList; e; e = e->next)
    {
        v.emplace_back(names_text(e->names), e->descr);
    }
    return v;
}

void pc_texts(unit_data *pc, int version)
{
    const std::string title = pc->getTitle();
    const std::string descr = pc->getDescriptionOfOutside();
    const auto extras = extras_of(pc->getExtraList());
    const auto quests = extras_of(PC_QUEST(pc));

    if (version < UNIT_VERSION_TEXTS_REPAIRED)
    {
        repair_old_player_texts(pc); // as loading does it
    }

    add_text("pc", "", "title", title, "", pc->getTitle());
    add_text("pc", "", "descr", descr, "", pc->getDescriptionOfOutside());
    for (const auto &[label, list, before] : {std::tuple{"extra ", &pc->getExtraList(), &extras}, std::tuple{"quest ", &PC_QUEST(pc), &quests}})
    {
        const extra_descr_data *e = list->m_pList;
        for (const auto &[names, text] : *before)
        {
            add_text("pc", "", label + names, text, "", e ? e->descr : "");
            // The names too: a quest's name is what DIL compares (its text is often empty)
            const std::string repaired_names = e ? names_text(e->names) : "";
            if (repaired_names != names)
            {
                add_text("pc", "", std::string(label) + "names", names, "", repaired_names);
            }
            e = e ? e->next : nullptr;
        }
    }
}
} // namespace

void boot_global_dil();

void list_texts()
{
    const std::string ipath{g_cServerConfig.getFileInLibDir("ply")};
    unit_data *saved_char = new_unit_data(UNIT_ST_NPC, nullptr);
    unit_data *repaired_char = new_unit_data(UNIT_ST_NPC, nullptr);
    unsigned long players = 0;
    unsigned long errors = 0;

    boot_global_dil(); // the programs every NPC gets (an NPC can be in an inventory)

    for (char c = 'a'; c <= 'z'; c++)
    {
        const fs::path dir(ipath + "/" + c);
        if (!fs::is_directory(dir))
        {
            continue;
        }
        for (fs::directory_iterator it(dir), end; it != end; ++it)
        {
            const std::string name = it->path().filename().string();
            if (fs::is_directory(*it) || name.find('.') != std::string::npos)
            {
                continue;
            }
            g_repair_old_texts = false; // the texts as saved
            unit_data *pc = convert_load_player(name.c_str());
            const int version = g_nUnitVersionRead;
            if (pc == nullptr)
            {
                ++errors;
                continue;
            }
            ++players;
            pc_texts(pc, version);

            for (unit_data *ch : {saved_char, repaired_char})
            {
                g_repair_old_texts = ch == repaired_char;
                ch->setUnitContains(nullptr);
                load_contents(name.c_str(), ch);
            }
            unit_texts(saved_char->getUnitContains(), repaired_char->getUnitContains(), "inv");
            for (unit_data *ch : {saved_char, repaired_char})
            {
                free_inventory(ch->getUnitContains());
                ch->setUnitContains(nullptr);
            }
            convert_free_unit(pc);
        }
    }

    // Units DIL saved with store(): restore() repairs them the same way
    unsigned long stored = 0;
    const fs::path units(g_cServerConfig.getDILFileDir() + "/units");
    for (fs::directory_iterator it(fs::is_directory(units) ? units : fs::path(".")), end; fs::is_directory(units) && it != end; ++it)
    {
        if (!fs::is_regular_file(*it))
        {
            continue;
        }
        ++stored;
        for (unit_data *ch : {saved_char, repaired_char})
        {
            g_repair_old_texts = ch == repaired_char;
            ch->setUnitContains(nullptr);
            restore_all_unit(it->path().c_str(), ch);
        }
        unit_texts(saved_char->getUnitContains(), repaired_char->getUnitContains(), "store");
        for (unit_data *ch : {saved_char, repaired_char})
        {
            free_inventory(ch->getUnitContains());
            ch->setUnitContains(nullptr);
        }
    }
    g_repair_old_texts = true;

    std::ofstream out("player_texts.tsv");
    out << "where\tsymname\tfield\tsaved\tzone\trepaired\tcount\n";
    for (const auto &[key, count] : g_texts)
    {
        const auto &[where, sym, field, saved, zone, repaired] = key;
        out << where << "\t" << sym << "\t" << tsv(field) << "\t" << tsv(saved) << "\t" << tsv(zone) << "\t" << tsv(repaired) << "\t"
            << count << "\n";
    }
    std::cout << players << " players, " << errors << " not loaded, " << stored << " stored units, " << g_texts.size()
              << " distinct texts in player_texts.tsv"
              << std::endl;
}

void cleanup_playerfile(int c)
{
    top_id = read_player_id();
    CREATE(ids, ubit8, top_id + 1);

    memset(ids, 0, top_id);

    g_entry_room = new_unit_data(UNIT_ST_ROOM, nullptr);   // Would be preferable to have a file_index_type passed here
    g_destroy_room = new_unit_data(UNIT_ST_ROOM, nullptr); // Would be preferable to have a file_index_type passed here

    if (c == 1)
    {
        convert_file();
    }
    else if (c == 2)
    {
        cleanup();
    }
    else if (c == 4)
    {
        list_texts();
    }
    else
    {
        clist();
    }

    printf("\n\nFinished.\n");
}
