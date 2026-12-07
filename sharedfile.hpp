// Halo Map Porter - shared files (Halo 1 Unlimited's docs/shared_maps.md, format version 3, game build v1.102): the
// texture and sound data Xbox maps have in common stored once, in shared files, and left out of each map.
//
// A shared file is a cache file like a map's with no tags (its header names it; its checksum, a CRC32 of everything
// after the header unpacked, is the version the maps are built against). A map draws on up to two: its pack's
// <name>-<version>.shared (data two or more of the pack's maps use) and stock.shared (every texture and sound of the 13
// stock multiplayer maps and what three or more campaign levels use, laid out the same way everywhere: the installer
// builds it on every Xbox).
// In a map, a bitmap's pixels_offset or a sound permutation's samples offset of 0x80000000 | offset is in the pack's
// file, 0xC0000000 | offset in stock.shared; the map's header names both at 0x700, with its identity in map sharing
// (the standalone build's size on disk and header checksum). What moved is left out of the map: it's laid out again
// without it, in whole 2048-byte sectors (a sector something that stays needs is kept), and every offset to what stays
// (the tag data's, the BSPs', the textures' and sounds') moved down; the map padded to a whole sector. A pack's maps are
// laid out in the order of their identities (size, then the CRC32s of their first and last 64 KB), whatever their names,
// and its file starts with a list after its header: each map's identity and its small map's length and CRC32, then each
// block's SHA-256, offset and size (its checksum leaves the list out). The same maps make the same files, byte for byte
// unpacked, as the installer's.
#pragma once
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace sharedfile {
namespace fs = std::filesystem;

// Format 4 (docs/shared_maps.md, "Shared tag data"): when on, every map made is given a recipe: its tag data rebuilt as
// it loads from the stock tag pool (stocktags.shared, which Halo 1 Unlimited's installer builds on each Xbox; made here
// once from the Xbox maps folder's 23 retail maps and kept in `cache`) and from its pack's tag part (in the pack's file),
// the words they hold zeroed in the map. Off: maps as format 3 (one with a recipe read is made again without it).
void set_tag_recipes(bool on);
bool tag_recipes();

struct Result {
    bool ok = false;
    std::string error;
    std::string report;        // for people: each map's size before and after, the shared files', in all
    bool used_stock = false;   // a map draws on stock.shared (written, or already there)
    std::string pack_file;     // the pack's file written (<pack>-<8 hex of its checksum>.shared), if any
    std::vector<std::string> left;   // the maps left as they are, and why (they can't be read): "<folder>/<map>: why"
};
// `maps`: finished Xbox maps, rewritten in place (one already drawing on shared files is read through them, so running
// this again after one is rebuilt works; one that can't be read is left as it is). Data two or more of them use goes in
// the pack's file in `folder`, named for its version: <pack_name>-<8 hex of its checksum>.shared (30 characters at most);
// stored unpacked when a map drawing on it is over 47 MB unpacked. `stock_maps`: the Xbox's own maps folder; when it has
// the 13 stock multiplayer maps and the 10 campaign levels, and stock.shared laid out from them is the installer's,
// data in it is drawn from there instead, written unpacked in `stock_folder` (the folder that will be the Xbox's maps
// folder; empty: `folder`). The pack's earlier files in `folder` that no map draws on any more are removed. Every map is
// read back through the new files and compared with what it was before anything is written.
// `cache`: a folder to keep stock.shared in once laid out (empty: laid out every time).
Result make(const fs::path &folder, const std::string &pack_name, const std::vector<fs::path> &maps, const fs::path &stock_maps,
            const fs::path &stock_folder, const fs::path &cache, const std::function<void(const std::string &)> &log);

// Maps of a pack converted again (or added to it), each drawing on the pack's file as it is: its textures and sounds
// the file has (by its list) drawn from there, stock.shared's from there, the rest kept in the map; the pack's file and
// its other maps aren't touched, so an Xbox with the pack only needs these maps again. (A map not in the file's list
// can't be shrunk into it by the installer's Shrink maps; storing the pack's shared file again puts it in.) `paths`:
// finished Xbox maps not drawing on shared files yet.
Result update(const fs::path &pack_file, const std::vector<fs::path> &paths, const fs::path &stock_maps, const fs::path &stock_folder,
              const fs::path &cache, const std::function<void(const std::string &)> &log);
// The pack's file every map in `folder`'s map folders but `except` draws on, when they all draw on one that's there ("" not).
fs::path pack_in_use(const fs::path &folder, const std::vector<fs::path> &except);

// The 13 stock multiplayer maps then the 10 campaign levels in `folder` (empty if any is missing).
std::vector<fs::path> stock_maps_in(const fs::path &folder);
}   // namespace sharedfile
