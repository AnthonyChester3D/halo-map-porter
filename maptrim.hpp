// Halo Map Porter - trimming a built Xbox map's tag data.
//
// Invader writes the scenario's script node table at the engine's full size, 19,001 nodes of 20 bytes (371 KB),
// however few the scripts use; Halo 1 Unlimited reads a table sized to the scripts. This trims it to the nodes in use
// (and some to spare) and moves the tag data after it down: every pointer in the tag data and the structure BSPs is
// found by walking each tag through its group's structs (map_layouts.inc, from Invader's definitions), moved, and the
// result walked again and compared with the map as it was before it's written.
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace maptrim {
namespace fs = std::filesystem;

const uint32_t kXboxTagSpace = 0x1600000;   // 22 MiB of tag memory: the tag data from the start, each BSP at the top
const uint32_t kMaxSaving = 0x5D000;        // (more than a trim can take out: the whole table but its header)

struct Result {
    bool ok = false;               // read, and (if anything changed) checked and written
    std::string error;
    uint32_t nodes = 0, kept = 0;  // script nodes in use; the table's size after
    uint32_t saved = 0;            // bytes of tag data taken out
    uint32_t tag_data = 0, largest_bsp = 0;   // after, in bytes: together they're the tag memory the map needs
    int h1u_calls = 0, h1u_failed = 0;        // calls of Halo 1 Unlimited's MCC functions made its own (and not)
    int h1u_repaired = 0;                     // links cut in a map an earlier maptrim made the calls in (one node linked twice)
    int bsp_fixed = 0;                        // a BSP's blocks Invader's --optimize pointed outside it, put right (maptrim.cpp)
    std::string bsp_error;                    // a BSP that's damaged and couldn't be put right (the map mustn't be kept): where
};
// `map`: an Xbox map Invader just built (compressed or not), rewritten in place. `tag_space`: the tag space Invader was
// told the map has (its -T) when more than the Xbox's 22 MiB: Invader put the BSPs at the top of that, so they're
// moved to the top of the Xbox's (0: built for the Xbox's). `spare`: nodes kept free past those in use.
// `trim` false: only Halo 1 Unlimited's MCC functions' calls made its own (h1u_calls), the table left its size.
// Every pointer in each BSP is checked first: one Invader's --optimize pointed outside its BSP is put right (bsp_fixed);
// one that can't be is `bsp_error`.
Result trim_scripts(const fs::path &map, uint64_t tag_space = 0, uint32_t spare = 256, bool trim = true);

// Where a built Xbox map's tag memory goes, as lines for a report (each ending in a newline): its tag data by kind of
// tag (blocks and data walked once each, as the map stores them) and its biggest tags and scenario parts, and its
// BSPs, with the largest one's blocks (the tag memory a map needs is its tag data and its largest BSP). Empty if the
// map can't be read.
std::string tag_memory_report(const fs::path &map);

// An MCC or Custom Edition map's textures kept in a bitmaps.map (flagged external): each one's offset and size there
// against the bitmaps.map it's read with. One whose offset points at no texture of that size is looked up by name
// there (bitmaps.map names each "<tag path>_<its index in the tag>"), as a map built against another bitmaps.map has
// them (Aerial's h1_spillway, uploaded after the pack's bitmaps.map: none of its 749 matched, its textures other
// images). `fixes`: the map's file offsets to write the right offsets at; `missing` those that aren't there at all.
struct ResourceCheck {
    bool read = false;
    int external = 0, exact = 0;
    std::vector<std::pair<uint64_t, uint32_t>> fixes;
    std::vector<std::string> missing;
};
ResourceCheck check_bitmap_resources(const fs::path &map, const fs::path &bitmaps_map);

// A protected Custom Edition map's tags whose names were scrambled (`renamed`: their places in its tag array), told by
// what's in them: one that's Custom Edition's own stock tag (one of its stock maps', `stock_maps`) byte for byte,
// whose tags it names are too (and theirs, ten steps down), is given back that tag's path (`names`). Every byte of each
// tag is compared but those a build can make differ (padding, the fields Invader's definitions mark cache-only,
// pointers, where its pixels, vertices or samples landed in the file, a sound's distances and gain, pitch and skip
// modifiers), with its textures' pixels, its models' vertices and triangles and its sounds' samples; the tags it names
// by what they are. (The stock maps' bitmaps and sounds are read from the bitmaps.map and sounds.map, where Custom
// Edition keeps them.) Stock tags alike all the way down (the pistol's and the needler's "ready" effects) take the
// name the stock tag that names them gives them there. A scrambled tag the same as another of the map's (a copy of a
// stock tag it also keeps by name) is `same` as that one, and `writes` (the map's file offsets, and the IDs to put
// there) make the references and tag IDs that named it name that one. What the stock maps hold is kept in `cache`,
// made again when `key` differs.
struct StockNames {
    std::vector<std::pair<uint32_t, std::string>> names;    // (index, path)
    std::vector<std::pair<uint32_t, uint32_t>> same;        // (index, the index of the tag it's the same as)
    std::vector<std::pair<uint64_t, uint32_t>> writes;      // (file offset, tag ID)
};
StockNames stock_names(const fs::path &map, const std::vector<uint32_t> &renamed, const std::vector<fs::path> &stock_maps,
                       const fs::path &bitmaps_map, const fs::path &sounds_map, const fs::path &cache, const std::string &key,
                       const std::vector<std::pair<uint32_t, uint32_t>> &groups = {});

// A protected Custom Edition map's tags whose kind (group) was scrambled too (Yoyorast Island V2's and Revelations':
// "ztpt" on 1,300 and more, the scenario's among them), told by what names them: every reference holds the kind of
// the tag it names, so from the scenario (the one the header names) and the tags whose kinds are still known, each
// tag a reference names gets that kind and is walked in turn, the scenario's BSPs too (read where it puts them in
// the file). (index, kind) of each whose kind differs from its entry's; one nothing names keeps it (nothing uses it).
// `groups` for stock_names: those, so it reads the tags as what they are.
std::vector<std::pair<uint32_t, uint32_t>> scrambled_groups(const fs::path &map);

// The tags a Custom Edition map's compiled scripts name, as their text names them (the script string data) and as
// the game finds them (each node's tag ID): a protected map's scripts keep the names its tags had before it was
// protected (Precipice's "levels\none\explosion_invis"), which the game never reads. (name, its tag's index); a
// name they give more than one tag is left out.
std::vector<std::pair<std::string, uint32_t>> script_tag_names(const fs::path &map);
}   // namespace maptrim
