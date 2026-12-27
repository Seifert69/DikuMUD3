#!/usr/bin/env python3
"""
How hard things are, for bin/channel-answer: which level an area, a quest, a monster or an object
is for. A line each, tab-separated:
       area    <title>: <area>   <zone>  for levels <n-m>
       quest   <name>            <zone>  for levels <n-m>, or from level <n>; <what it asks>
       npc     <title>           <zone>  level <n>
       item    <title>           <zone>  carried by <npc> (level <n>), ...; sold by ...; lies in ...

usage: zonelevels.py DUMP AREAS > levels.txt
       DUMP    `vme -j` on a copy of the world (CLAUDE.md, "Run locally")
       AREAS   a table with a header line, tab-separated, with the columns zone, area, mob levels,
               suggested levels and levels (the builder's own, which wins)

A zone that isn't in AREAS (a city, a guild) has no level of its own: "a town or guild".
"""
import collections, json, re, sys

CARRIERS = 3  # carriers named for an object


def plain(s):
    """A title without its colour codes and markup"""
    return " ".join(re.sub(r"<[^>]*>|&[a-z]\w?", " ", s or "").split())


def zone_of(sym):
    return sym.rpartition("@")[2]


def unit_data(x):
    u = x["unit"]
    return u.get("unit_data") or u["char_data"]["unit_data"]


def level_of(x):
    return x["unit"]["char_data"]["char_data"]["points"]["level"]


def span(lo, hi):
    return "%d" % lo if lo == hi else "%d-%d" % (lo, hi)


def quests(x):
    """(name, what it asks, lowest level or None) of the quests this unit's programs give. A
    quest's name may be "title|its name while ongoing|when complete" (quests.zon)."""
    for f in unit_data(x)["func"]:
        if f["name"] == "qstsimplequest@quests":
            name, descr, prereq = f["args"][0], f["args"][3], f["args"][-1]
            m = re.match(r"minv?level@quests (\d+)", prereq or "", re.I)
            yield name.split("|")[0], plain(descr), int(m.group(1)) if m else None


def main():
    if len(sys.argv) != 3:
        print(__doc__.strip())
        sys.exit(2)
    out = set()
    zones = collections.defaultdict(list)
    with open(sys.argv[2]) as f:
        cols = f.readline().rstrip("\n").split("\t")
        for line in f:
            r = dict(zip(cols, line.rstrip("\n").split("\t")))
            zones[r["zone"]].append((r["area"], (r["levels"] or r["suggested levels"] or r["mob levels"])
                                     .replace("–", "-")))

    def zone_levels(zone):
        areas = zones.get(zone)
        if not areas:
            return "a town or guild"
        return "for levels " + (areas[0][1] if len(areas) == 1 else
                                ", ".join("%s (%s)" % (lv, area) for area, lv in areas))

    npcs = collections.defaultdict(set)      # (title, zone) -> levels
    where = collections.defaultdict(set)     # object -> (level, text) of who has it
    items = {}
    for line in open(sys.argv[1]):
        x = json.loads(line)
        kind = x["kind"]
        if kind == "zone":
            u = x["unit"]
            for area, lv in zones.get(u["name"], []):
                title = plain(u["title"])
                out.add(("area", title if area == "all" else "%s: %s" % (title, area), u["name"], "for levels " + lv))
        elif kind == "npc":
            d = unit_data(x)
            title, zone, level = plain(d["title"]), zone_of(x["id"]), level_of(x)
            npcs[title, zone].add(level)
            shop = any("shop" in f["name"] for f in d["func"])
            for c in x["derived"]["contents"]:
                where[c["id"]].add((0, "sold by " + title) if shop and c.get("equipped") == "inventory"
                                   else (level, "carried by %s (level %d)" % (title, level)))
        elif kind == "object" and x["room"] and unit_data(x)["outside"] == x["room"]:
            where[x["id"]].add((0, "lies in a room of " + zone_of(x["room"])))
        if kind in ("npc", "object", "prototype") and "room_data" not in x["unit"]:
            for name, descr, lowest in quests(x):
                zone = zone_of(x["id"])
                lv = zone_levels(zone) + ("; from level %d" % lowest if lowest else "")
                out.add(("quest", name, zone, "%s; %s" % (lv, descr)))
        if kind == "prototype" and "obj_data" in x["unit"]:
            items[x["id"]] = plain(unit_data(x)["title"])
    for (title, zone), levels in npcs.items():
        out.add(("npc", title, zone, "level " + span(min(levels), max(levels))))
    for sym, title in items.items():
        has = [t for _, t in sorted(where.get(sym, ()))][:CARRIERS]
        out.add(("item", title, zone_of(sym), "; ".join(has) or "nothing places it (a quest's, or a program's)"))
    for row in sorted(out):
        if row[1]:
            print("\t".join(row))


if __name__ == "__main__":
    main()
