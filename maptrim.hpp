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
}   // namespace maptrim
