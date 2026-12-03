// Halo Map Porter - conversion engine (portable: Windows + Linux for testing)
#pragma once
#include <cstdint>
#include <array>
#include <filesystem>
#include "fsutil.hpp"
#include <functional>
#include <map>
#include <set>
#include <mutex>
#include <string>
#include <vector>

namespace porter {

namespace fs = std::filesystem;

enum class Game { MCC = 0, CE = 1, Xbox = 2, Unknown = 3 };

const char *game_name(Game g);
const char *game_engine(Game g); // invader-build -g value

using Log = std::function<void(const std::string &)>;

struct Config {
    fs::path invader_dir;  // folder containing invader-*.exe
    fs::path ce_dir;       // Halo Custom Edition install (has maps\)
    fs::path mcc_maps_dir; // MCC ...\halo1\maps
    fs::path ek_dir;       // H1A-EK root (has tags\ and data\)
    fs::path xbox_tags_dir; // Xbox tagset (e.g. haloxbox-revised), preferred
    fs::path xbox_maps_dir; // Xbox stock maps folder (fallback source of stock tags)
    fs::path cache_dir;    // app cache (stock tags, work dirs, reports)
    // Xbox-only build options
    bool xbox_shrink = false;  // halve the map's own textures until it fits the Xbox size limit
    // And when the map is still over after its own are shrunk as far as they go: Bungie's (the Xbox tags' the map uses)
    // too, on edited copies (your Xbox tags stay as they are): long stereo sounds to 22.05 kHz, then mono; textures halved.
    bool xbox_shrink_stock = false;
    double xbox_max_mb = 0;    // 0 = the standard Xbox limit (47 MB); otherwise a modded Xbox's bigger limit
    // Texture memory target (MB): the memory all the map's textures take (stock weapons, vehicles and HUD included),
    // plus the tag memory the map leaves free, which OpenCE (test build 24 and later) lends to its texture cache.
    // Over it, "Shrink textures to fit" halves the map's own textures until they fit. 0 = no target.
    double xbox_texture_target_mb = 20;
    // Xbox multiplayer slots. The Xbox engine only spawns the vehicles in the first three entries of the
    // globals multiplayer vehicle list. Empty = automatic: the map's own vehicle of the slot's kind, else the Xbox's
    // (left out when nothing places it); "#xbox" = the Xbox's own.
    std::string xbox_vehicle_slots[3];
    // Halo Universal XBE: every placed vehicle can spawn (with the gametype's vehicles on Default), so keep
    // vehicles that have no slot of their own type instead of swapping them for a slotted one or removing them.
    bool xbox_keep_all_vehicles = false;
    // PC-only weapons to keep on Xbox instead of swapping them for an Xbox weapon (weapon tag paths). Both, as the app
    // sets it: the weapons & vehicles window's picks (and its automatic ones) decide what's replaced.
    std::vector<std::string> xbox_keep_weapons{"weapons/flamethrower/flamethrower.weapon", "weapons/plasma_cannon/plasma_cannon.weapon"};
    // PC-only weapons that are NOT kept: weapon tag path -> Xbox weapon name (e.g. "shotgun").
    // Missing entries use the default replacement (flamethrower -> shotgun, fuel rod -> rocket launcher).
    std::map<std::string, std::string> xbox_weapon_replacements;
    // Swap the map's own copies of stock weapons, vehicles and the player model (e.g. a custom tagset's
    // HD sniper rifle) for the Xbox originals that every Xbox multiplayer map already carries.
    bool xbox_use_stock_versions = true;
    // Stereo weapon fire made mono for the Xbox (a stereo sound plays in the player's head wherever it was made: CMT
    // Dissolusion's SMG fire, every one heard as your own). Only the map's own weapon_fire sounds an effect plays.
    bool xbox_mono_weapon_fire = true;
    // Models with lower-detail versions but no switch distances always draw in full; the map's own get stock-style
    // distances. This also does it for stock Xbox models (36 ship that way, mostly trees, rocks and plants), and makes
    // lower-detail versions for Bungie's models that have none, as for the map's own (xbox_make_lods): Precipice's
    // pine trees, 541 triangles x 58. Edited copies; your Xbox tags stay as they are.
    bool xbox_lod_stock_models = false;
    // Make lower-detail versions (LODs) for the map's own models that have none (lod.hpp): 1,000 triangles or more, or
    // 300 or more with 5,000 or more on the map in all. Kept in the LOD library (empty: cache_dir/lod_library) so the
    // same model in another map reuses them.
    bool xbox_make_lods = true;
    fs::path lod_library;
    // The most detailed version of the map's own heavy models made lighter (lod.hpp trim_top), before any LODs are
    // made from it, by shape: each model loses every triangle it can while its shape stays within a limit, however few
    // that leaves. 0 as made, 1 so they look the same (shape kept within 0.25% of the model's size, 0.18% for
    // characters, 0.12% for first-person weapons, at most 0.006 units), 2 harder (0.6%, 0.4%, 0.25%, 0.015 units: small
    // details may change). 3: as 1, then a model still over what Bungie's models of its kind and size have (lod.hpp
    // stock_triangles) goes on towards that, its shape moving at most 1% of its size (0.03 units). 4: as 3, with a
    // first pass of 0.05%. 5 hardest (1%, characters 0.65%, first-person weapons 0.4%, 0.025 units: thin parts change). First-person weapons lose what's never on screen whatever the limit. A model's own choice in
    // the LODs window (lod.hpp Choice) comes first.
    int xbox_trim_models = 1;
    // Foliage (trees, plants: models made mostly of leaf cards, lod.hpp Cards): the percent of their leaf cards to take
    // out (0 none), evenly through each; 100 Bungie's most for each one's size (lod.hpp fit_cards). A model's own choice in
    // the LODs window comes first.
    int xbox_foliage_cards = 0;
    // Campaign levels: a fight the scripts bring in at once with more than 20 at Legendary (Boxfight's limit; Bungie's own
    // levels go past it in 7 fights) is staggered: its first squads up to that come in, the rest one squad at a time as
    // those fall, so every one still comes (core.cpp stagger_encounters).
    bool xbox_stagger_ai = true;
    // Store the map's animations (its own and the Xbox's it uses) the way Bungie stored the Xbox's cinematics: as
    // keyframes ("compressed", animcomp.hpp), about half the tag memory for first-person animations, a quarter less
    // for characters. 0 as made; 1 compress (every bone within the rounding the Xbox's 6-byte rotations make anyway);
    // 2 compress harder (fast moves can be a few millimetres off).
    int xbox_compress_animations = 1;
    // Collision of the map's own vehicles, scenery and devices made lighter (collision.hpp): first, parts that match a
    // stock vehicle's (by name) take Bungie's own collision where it sits on the model as well as on Bungie's (most
    // custom Warthogs and their wrecks); then scenery and devices still too dense for bipeds to walk against are made
    // again the way Bungie made theirs: a few convex pieces with big flat faces, just outside the model, gaps and small
    // details filled over, nothing thin. 0 as made; 1 when one costs more than Bungie's densest (about 130,000 steps of
    // a biped's collision test); 2 harder (90,000). The window sets it with the heavy-models choice (its 3: 2).
    int xbox_collision = 1;
    // Vehicles' collision far denser than Bungie's (over 300 surfaces a part) made again Bungie's way, Perfect
    // Conversion too: one gather near a dense vehicle (a Wasp's 2,944 surfaces) froze the Xbox for up to a second.
    bool xbox_vehicle_collision = true;
    // A level's flat collision made of fewer, bigger surfaces, the shape exactly as it was (core.cpp
    // merge_level_collision), Perfect Conversion too: the pair check knows it.
    bool xbox_merge_level_collision = true;
    // Scenery's and machines' pathfinding spheres fitted to what they are at walking height where theirs don't fit
    // (core.cpp refit_path_spheres), and big props flagged "not a pathfinding obstacle" made obstacles, Perfect
    // Conversion too: the AI and Halo 1 Unlimited's bots walk round them. The pair check knows it.
    bool xbox_path_spheres = true;
    // Give a level made without portals (one cluster: everything in view is drawn, walls or not) clusters and portals
    // at its doorways and corridors (portals.hpp), when that cuts what the Xbox draws.
    bool xbox_add_portals = true;
    // Add waypoints for Halo 1 Unlimited's multiplayer bots where its AI path search can't finish a hop and there's no
    // way around (item spawn points that spawn nothing: botnodes.hpp).
    bool xbox_bot_nodes = true;
    // Waypoints for the bots placed in the Level window (each where an item spawn point that spawns nothing goes).
    std::vector<std::array<double, 3>> xbox_bot_waypoints;
    // Spots the Level window took added waypoints out of: none is added near them (botnodes::Options::removed).
    std::vector<std::array<double, 3>> xbox_bot_removed;
    // And divide further the clusters of levels made with portals of their own, when that draws 15% less (each keeps
    // its cluster's sky, fog, sound and weather); also a second time over a level the app just gave portals.
    bool xbox_replan_portals = false;
    // The level's fog (its skies' outdoor fog): 0 automatic: fog that's nearly opaque (90% or more) is made fully
    // opaque, so the Xbox draws nothing past it (the engine moves the view's far end to the fog's opaque distance
    // only at full density); 1 as the map has it; 2 fully opaque at `xbox_fog_scale` x its own opaque distance; 3
    // fully opaque at `xbox_fog_distance` world units (0: its own distance), starting at `xbox_fog_start` (below 0:
    // where it starts as made). Halo's fog is linear: none at its start distance, its maximum density at its opaque one.
    int xbox_fog = 0;
    double xbox_fog_scale = 1.0;
    double xbox_fog_distance = 0;
    double xbox_fog_start = -1;
    // The map's own effects (effects.hpp): 0 brought down to Bungie's busiest where past them; 1 as made; 2 lighter
    // (looping ones on objects keep a quarter of their particles).
    int xbox_effects = 0;
    // The map's own skies (sky.hpp): 0 drawn in fewer layers, looking the same (layers drawn together in one pass, clear
    // parts cut away); 1 as made.
    int xbox_sky = 0;
    // The level's rain or snow (perf::weather_lighten): 0 as made, 1 lighter (as dense up close, ending at 5 units), 2
    // half the drops, 3 none.
    int xbox_weather = 0;
    // Units the scripts give AI while attaching them to another object (perf::script_riders): their ai_attach calls
    // are left out, so they sit there without thinking.
    bool xbox_rider_ai_off = false;
    // Small scenery with very detailed collision (perf::kDetailedProp...): its collision left out (players and shots
    // pass through it).
    int xbox_detailed_props = 0;   // small props with very detailed collision: 0 as made, 1 without it, 2 made simpler
    // The scenario's script node table trimmed to the nodes the scripts use once built (maptrim.hpp; Halo 1 Unlimited
    // reads a table that size): up to 371 KB of tag memory back.
    bool xbox_trim_scripts = true;
    // Dynamic lights on the objects the map places (always on, like Deathtrap's warthogs' headlights): each one in
    // view has the Xbox draw the level and objects around it again, twice (diffuse and specular). 0 as made; 1 no
    // specular (the light stays, without its shine: about 70% of its passes' cost); 2 off (a lens flare stays).
    int xbox_object_lights = 0;
    // With an Xbox build: a camera tour for Halo 1 Unlimited's perf log (its spawns, busiest and typical views),
    // written to perf\tours\<map>.txt beside the map.
    bool write_perf_tour = false;
    // With an Xbox build into a map folder (one with its info.txt): showcase.txt beside the map, the flythrough Halo
    // 1 Unlimited's showcase screensaver flies while bots play (showcase.hpp). This map's own shots from the Level
    // window when it has some (the file's text), else ones made from the level. A showcase.txt there that the app
    // didn't write is left as it is.
    bool xbox_showcase = true;
    std::string xbox_showcase_text;
    // Scenery and devices not drawn once smaller on screen than this many pixels across (their models' smallest
    // switch size raised to it; 0: as the map has them).
    double xbox_scenery_pixels = 0;
    // Level shaders' reflections (levelshaders.hpp): kept unless this map's choice in the level shaders window says
    // otherwise: drop the suggested ones (the ones that show least for the Xbox passes they cost, while the level costs
    // more than stock ones), or `xbox_reflection_picks` (exactly these shader tags lose their reflections).
    bool xbox_drop_reflections = false;
    bool xbox_reflection_picks_set = false;
    std::set<std::string> xbox_reflection_picks;
    // Only measure the level's shaders (no build): Result::shaders is the file for the level shaders window.
    bool level_shaders_only = false;
    bool extras_only = false;
    // The level's clusters made fewer (H1U's DeathTrap test, portals::merge_clusters): 0 as made, 1 neighbours with
    // the same sky, fog, sound and weather made one, 2 one cluster. Its leaves' clusters and portals then differ from
    // the PC map's, which the pair check allows (nothing about clusters crosses the network).
    int xbox_merge_clusters = 0;
    bool xbox_chunks_only = false;   // (Perfect Conversion with the portals option on: only the subclusters made smaller)   // (with level_shaders_only: the showcase and bot file made too, for write_extras)
    // Xbox: convert (or build) only as far as the LODs window: the tags prepared, the models' levels of detail made,
    // the window's file and "Update the map"'s written (Result::lods, Result::update), but no map built. The window's
    // "Build the map" ("Update the map") builds it from there.
    bool xbox_prepare_only = false;
    // (with xbox_prepare_only, the LODs window opened on a map not converted yet: only what its models are made from and
    // their levels of detail; no textures, sounds, HUDs, scripts, campaign parts, lights or portals. Its tags can't be
    // built: the window's "Build the map" converts the map, with the choices made in it.)
    bool xbox_lods_only = false;
    // Custom weapons with no Xbox original: empty = keep them, else an Xbox weapon name (e.g. "sniper rifle").
    std::string xbox_other_weapons;
    // MCC maps' options a custom vehicle set turns on (a named vehicle only a custom set spawns, which the map's scripts
    // look for: CE Digsite's timer_check is "Talking Timer"): the names to keep on, separated by spaces or commas. The
    // Xbox has no custom vehicle sets and spawns such a vehicle in every game, so every other one is off, as in a game
    // with the default vehicles.
    std::string xbox_map_options;
    // Largest side for the map's own world textures (stock Xbox maps stay at 512) and for lightmaps.
    // 0 = no limit. HUD/menu textures and stock tags are never scaled.
    int xbox_max_texture = 512;
    int xbox_max_lightmap = 0;
    bool xbox_lightmap_dxt1 = false;   // lightmap pages (R5G6B5) as DXT1: a quarter (faint steps in dark, smooth light)
    double xbox_level_texture_mb = 6;  // level (BSP) texture budget in MB, like stock maps; 0 = none
    int xbox_max_object_texture = 256; // props, vehicles, effects (not the level or sky); 0 = same as xbox_max_texture
    // Weapons & vehicles window picks: weapon/vehicle tag -> replacement tag ("" = none).
    std::map<std::string, std::string> xbox_replace;
    // The scripts window's edits for this map: a folder of .hsc files compiled instead of the map's own scripts (or a
    // build's data folder's), for every game, converted for it as the map's own are. Empty, or a folder without .hsc
    // files: the map's own.
    fs::path user_scripts;
    // Perfect Conversion (Custom Edition to Xbox): Halo 1 Unlimited can then put Custom Edition PCs and Xboxes in one
    // game on this map. Gameplay stays exactly the Custom Edition map's (its own weapons, vehicles, objects, damage,
    // collision, animations, placements and globals' gameplay, never the Xbox tagset's); only what's drawn and heard
    // is made lighter. The bots' waypoints go to the map's bot file (bots.txt beside it), not the scenario. After the
    // build the two maps are compared tag by tag (pairs.hpp); when they match, <map>.h1ulink is written beside it.
    bool xbox_perfect = false;
    // Perfect Conversion for campaign levels too (the map's header says singleplayer). Off: a campaign level is converted
    // for the Xbox on its own (not linked), so the Xbox tab's tools all apply to it (swaps, trims, gameplay parts).
    bool xbox_perfect_campaign = false;
    // How many maps' extracted tags are kept (cache_dir/extracted), so converting one again skips extracting it: the
    // ones used last. 1 to 100.
    int extracted_kept = 3;
    // Added to the names of the work folders (cache_dir/work) this conversion makes, so maps converted at the same time
    // (the batch's "Maps at once") each have their own. "": the plain names.
    std::string work_tag;
    // An Xbox map still over its file limit after every shrink (textures and sounds as far as they go for it): built for
    // this bigger limit instead, as shrunk (a modded Xbox's 115 MB). 0: it fails.
    double xbox_overflow_mb = 0;
    // Campaign levels (campaign.hpp): the cutscenes split off into maps of their own (bits: 1 the opening, 2 the
    // closing), and which piece this conversion makes (0 the level, 1 its opening cutscene, 2 its closing one). The
    // pieces go in folders beside each other, each naming the next by its folder (map_name "+./folder"): the level's,
    // and the closing cutscene's. Each piece logs what was found ([campaign] lines; Result::campaign).
    int campaign_split = 0, campaign_piece = 0;
    std::string campaign_level_folder, campaign_closing_folder;
    // The Campaign tab's "Estimate parts": the level (its cutscenes split off as ticked) prepared, each BSP built
    // quickly on its own for its tag memory, the fewest parts that fit planned from that (cut where the fewest ways
    // back cross) and built to check; nothing is kept (Result::campaign, with an "HMP_PARTS: <part of each BSP>" line).
    bool campaign_halves = false;
    // Campaign levels split into gameplay parts at their BSP switches (campaign.hpp PartPlan): how many (0, 1: none),
    // which this conversion makes (with campaign_piece 0), and each part's folder (part 0's is campaign_level_folder):
    // a part ends by loading the next ("+./folder"), the last one the closing cutscene's as the level did.
    int campaign_parts = 0, campaign_part = 0;
    std::vector<std::string> campaign_part_folders;
    // Which part each BSP is in (by BSP index; "Estimate parts" plans it); empty, or not one for each BSP: worked out
    // (the BSPs in the order a player reaches them, in runs of about the same size). A switch volume from a part's BSP
    // into one of another part (other than the next's, its way on) becomes a closed way back: a player stepping in is
    // put back just outside it (the BSP beyond isn't in the part).
    std::vector<int> campaign_part_of;
};

// A model to show in the weapons & vehicles window: its most detailed version (each region's first permutation),
// with each part's base texture made small.
struct ModelPreview {
    std::vector<float> pos, uv;    // per vertex: x y z (world units, z up); u v (texture repeats, as Halo maps it)
    std::vector<uint32_t> tris;    // 3 vertex indices per triangle, in Halo's winding
    struct Part { uint32_t first = 0, count = 0; int texture = -1; };   // a run of triangles and its texture (-1 none)
    std::vector<Part> parts;
    struct Texture { int w = 0, h = 0; std::vector<uint8_t> rgba; };   // top row first
    std::vector<Texture> textures;
    // Per triangle: which of its edges are a polygon's outline, always drawn (bit 0 its first corner to its second, 1
    // second to third, 2 third to first). Empty: none (a model; "Show the triangles" draws every triangle's).
    std::vector<uint8_t> edges;
    int triangles() const { return (int)(tris.size() / 3); }
};

// The Xbox tab's "Weapons & vehicles" window: each weapon and vehicle the map can give a player, what it costs
// in the Xbox's 22 MB of tag memory and in the map file, and what the picks (replace with another one, or none)
// would save. Costs come from an analysis build of the map (Invader with the tag space limit lifted), read back
// tag by tag, so shared parts (a family of weapons using one model) are only counted once.
struct ContentItem {
    std::string tag;       // tag path with extension, forward slashes
    std::string name;      // short name to show
    bool vehicle = false;
    bool in_map = true;    // false: an Xbox stock weapon/vehicle offered as a replacement
    std::string used_by;   // e.g. "18 spawn points, weapon list"
    double memory_mb = 0;  // tag memory freed if only this one is replaced with none (a stock one: what it adds)
    double file_mb = 0;    // map file size freed (or added)
    int seats = -1;            // a vehicle's seats (-1: a weapon, or unknown)
    std::string seat_roles;    // e.g. "driver, gunner, 2 passengers"
    std::string piece_of;      // a vehicle with no seats the map's scripts create and attach to this one (its tag)
    int preview = -1;          // its model in ContentAnalysis::previews (-1: none)
    // What a conversion does with it when you pick nothing (automatic_picks): `automatic` true, replaced with
    // `automatic_to` ("" none). The gravity rifle (Halo's cut weapon) when nothing spawns it; the needlers when a map
    // has more than one: the one players can get, or the Xbox's.
    bool automatic = false;
    std::string automatic_to;
};
struct ContentAnalysis {
    std::string error;
    std::string map_name;
    double limit_mb = 22, file_limit_mb = 47;
    double used_mb = 0;            // tag memory as the map converts now (before Invader's optimize)
    double optimize_saves_mb = 0;  // what the optimize rebuild saved on top, when it's needed
    double file_mb = 0;            // uncompressed map size
    std::vector<ContentItem> items;
    // For estimate(): the map's tags and what they use.
    std::vector<std::string> tags;
    std::vector<uint64_t> bytes, file_bytes;
    std::vector<std::vector<int>> deps;
    std::vector<int> roots;
    std::vector<std::vector<std::pair<uint32_t, uint32_t>>> geometry;   // model vertex/index ranges per tag
    double fixed_mb = 0, fixed_file_mb = 0;                              // what no pick changes (level BSP, ...)
    std::vector<ModelPreview> previews;                                  // the items' models (shared ones once)
};
struct ContentEstimate { double memory_mb = 0, memory_optimized_mb = 0, file_mb = 0; };   // optimized: roughly, after Invader's optimize
// The replacements a conversion makes for weapons nobody picked anything for. `weapons`: the map's weapon tags, each
// with whether players can get it (a spawn point, placed, a starting weapon, the player's own). The gravity rifle (a
// cut weapon: only in the weapon list), the flamethrower and the fuel rod gun (in every PC and MCC weapon list) -> none
// unless players can get them. The needlers (needler, mp_needler,
// needler_mp), when there are two or more: the ones players can't get -> the one they can (if one); none of them
// gettable: all -> the Xbox's needler.
std::map<std::string, std::string> automatic_picks(const std::map<std::string, bool> &weapons);
// `picks` with the automatic ones (ContentItem::automatic) for weapons not picked, and without "replaced with itself"
// (a kept one): what a conversion uses.
std::map<std::string, std::string> effective_picks(const ContentAnalysis &a, const std::map<std::string, std::string> &picks);
// Tag memory and file size with these picks (weapon/vehicle tag -> replacement tag, "" = none).
ContentEstimate estimate_contents(const ContentAnalysis &a, const std::map<std::string, std::string> &picks);
// Runs the Xbox preparation of a map (input = a .map, or a .scenario in a tags folder when in_game is Unknown)
// and measures it. Takes about as long as a conversion.
bool analyze_xbox_contents(const Config &cfg, const fs::path &input, Game in_game, ContentAnalysis &out, const Log &log);
// Prepares the map for the Xbox as a conversion would (without building it) and measures its level's shaders:
// `file` the level shaders file (levelshaders.hpp save()). `in_game` Unknown: `input` is a scenario in a tags folder.
bool analyze_level_shaders(const Config &cfg, const fs::path &input, Game in_game, fs::path &file, std::string &error, const Log &log);
// An Xbox map converted before: its showcase flythrough (showcase.txt) and bot file (bots.txt: the waypoints the app
// adds and the ladders, which Halo 1 Unlimited adds to the map's own) made from `input` (the map it was converted
// from) and written beside `xbox_map` in its folder, without building or touching the map. A showcase.txt or bots.txt
// the app didn't write is kept. `report`: what was written (or kept, and why not). `input` can be an Xbox map too (a mod
// pack's own: made from it, the map itself as it was).
bool write_extras(const Config &cfg, const fs::path &input, Game in_game, const fs::path &xbox_map, std::string &report,
                  std::string &error, const Log &log);
// A measurement saved to / read from a file (read: false if missing, damaged or from another version). The models
// go in a second file beside it (`file` + ".models"); without it the measurement still reads, with no models.
bool save_content_analysis(const ContentAnalysis &a, const fs::path &file);
bool load_content_analysis(ContentAnalysis &a, const fs::path &file);

// An Xbox build's models, to look at in the "LODs" window: the map's own (drawn in the world, or first-person
// weapons), changed or not, Bungie's drawn in the world with no lower-detail versions of their own, and others whose
// levels of detail it changed (stock models' switch distances) or whose collision it changed. Each detail level drawn, and where the game switches to it; the collision as made and as
// converted.
struct LodView {
    struct Model {
        std::string tag;                 // the model tag
        std::string name;                // the object it's drawn for ("mp_boulder_granite_medium")
        char kind = 's';                 // v vehicle, b character, s scenery (and machines...), w weapon or item, f first
                                         // person
        std::string change;              // "made" (lower-detail versions), "library" (reused from the LOD library),
                                         // "distances" (switch distances for its own), "stock" (a stock model's),
                                         // "trimmed" (only its most detailed version made lighter), "" left as made
        std::string note;                // left as made (or partly): why, e.g. "only 640 triangles"
        int density = 0;                 // Bungie's triangles for its kind and size (lod.hpp stock_triangles)
        bool had_lods = false;           // the map made it with lower-detail versions of its own
        bool stock = false;              // Bungie's (the Xbox tags'): its levels of detail can change, nothing else
        bool undone = false;             // taken out again: the map didn't fit with them
        int placed = 0;                  // how many are on the map (placed, or at weapon/item spawn points)
        bool unused = false;             // nothing in a match can hand out what it's drawn for: crunched to a triangle
                                         // per part (Perfect Conversion), so its levels of detail don't matter
        double cutoffs[5] = {0, 0, 0, 0, 0};   // switch distances, pixels across (super high, high, medium, low, super low)
        double radius = 0;               // the model's size (world units), for the distances in metres
        int level[5] = {-1, -1, -1, -1, -1};   // each level's drawing in `previews` (levels sharing a version share it)
        int trimmed_from = 0;            // its most detailed version was trimmed: its triangles as the map made it
        int as_made = -1;                // and that version's drawing in `previews`
        std::string collision;           // its collision changed: how ("" none), e.g. "the Warthog's on 4 parts: ..."
        int cards = 0, card_triangles = 0;   // its leaf cards as made (lod.hpp Cards), and their triangles
        int cards_taken = 0;             // of those, taken out
        int coll_made = -1, coll_now = -1;   // its collision's drawings in `previews`: as the map made it, as converted
    };
    std::string map_name;
    std::string map_key;   // the map's scenario name: its own choices in the LOD library (lod::Settings::map)
    fs::path update;                   // the conversion's file for "Update the map" (update_xbox_models)
    std::vector<Model> models;
    std::vector<ModelPreview> previews;
};
bool save_lod_view(const LodView &v, const fs::path &file);   // (and `file` + ".models")
bool load_lod_view(LodView &v, const fs::path &file);

struct Result {
    bool ok = false;
    fs::path lods;                     // an Xbox build: its LodView, when it changed any model's levels of detail
    fs::path shaders;                  // an Xbox build: its level shaders (levelshaders.hpp, for the window)
    fs::path update;                   // an Xbox build: the file it kept for "Update the map" (and the other windows)
    std::string memory;                // an Xbox build: its tag memory and texture memory, for the log and report
    std::string error;                 // human readable reason when !ok
    std::vector<std::string> changes;  // automatic fixes
    std::vector<std::string> warnings; // build warnings
    std::string info;                  // invader-info output
    fs::path output;
    fs::path report;
    fs::path link;                     // Perfect Conversion: the link file written (empty: the pair didn't match)
    fs::path linked_ce;                // ...and the PC map it links to (the Custom Edition or MCC map converted)
    std::vector<fs::path> linked_resources;   // ...an MCC map's: the bitmaps.map / sounds.map its link was hashed with
    std::string linked_pc_name;        // ...the name the link gives it: "custom_maps\x", or "mcc_maps\<package>\x"
    fs::path pair_check;               // Perfect Conversion: the comparison's report
    std::string campaign;              // a campaign level: its cutscenes, for the Campaign tab (campaign.hpp)
    bool no_piece = false;             // a cutscene piece (Config::campaign_piece) the level hasn't: nothing built
    std::string showcase, showcase_note, bot_file, bot_note;   // Config::extras_only: what write_extras writes
};

// What a built map offers, for the Halo Universal XBE's map browser (build 20): the info.txt lines "Gametypes:" and
// "Players:", and genre suggestions.
struct MapTraits {
    std::string gametypes;               // "CTF, King, Oddball, Race, Slayer" (Slayer always; the rest from the map's flags)
    int pmin = 0, pmax = 0;              // a guess from the spawn points and vehicles (0 = fewer than 2 spawn points)
    int spawns = 0, vehicles = 0;        // player spawn points; placed vehicles
    double spread[3] = {0, 0, 0};        // the box the spawn points fill (m)
    std::string players_why;             // what the guess is based on, for the log
    std::vector<std::string> genres;     // suggestions: "Custom vehicles", "Custom weapons", "Total conversions"
    std::vector<std::string> custom_vehicles, custom_weapons;   // short names, for the log
    std::string character;               // the multiplayer character, when it isn't Halo's
    std::string why_genres;              // a line for the log
    // Halo 1 Unlimited's vehicle categories: every vehicle in the scenario's vehicle palette ("vehicles\\warthog\\
    // mp_warthog", lowercase, no extension), its category (light, medium, heavy, flying or turret) and why, for the log.
    struct Vehicle { std::string tag, category, why; };
    std::vector<Vehicle> vehicle_categories;
};
// Reads the scenario, globals and item collections of a built map (any game). False when it can't.
bool analyze_map_traits(const Config &cfg, const fs::path &map, MapTraits &out, std::string *err = nullptr);
// Whether a map's scripts hand out the globals' cheat power-ups (the Xbox trim leaves them out otherwise):
// 1 they call cheat_all_powerups, 0 they don't (or there are no scripts), -1 can't tell (scripts without source).
int scripts_use_cheat_powerups(const std::string &script_text, int script_count);

// Reads the cache file header. Returns Unknown if not a Halo CE-family map.
Game detect_game(const fs::path &map, std::string *scenario_name = nullptr);

bool invader_ok(const Config &cfg);

// The app's working files, the kind it deletes by itself: every map's extracted tags (cache_dir/extracted) and the
// work folders conversions and measurements make (cache_dir/work), but none in use. Your picks, map cards, reports,
// measurements and the LOD library stay. Returns the bytes freed; `what` says what went.
uint64_t clear_working_files(const Config &cfg, std::string &what);
// What those take now (bytes).
uint64_t working_files_size(const Config &cfg);

// Convert a compiled map from one game to another.
// `measure` (Xbox): when the map doesn't fit (tag memory or file size) and no weapons & vehicles picks are applied,
// it's also measured for the weapons & vehicles window from the tags already prepared (map_name set = measured).
// Whether a PC map is a campaign level (its header's map kind: singleplayer).
bool map_is_campaign(const fs::path &input);
Result convert_map(const Config &cfg, const fs::path &input, Game in_game, Game out_game,
                   const fs::path &output, bool share_resources, const Log &log, ContentAnalysis *measure = nullptr);

// Build a scenario from a tags folder (e.g. H1A-EK\tags) for a target game. `measure`: as for convert_map.
Result build_from_tags(const Config &cfg, const fs::path &scenario_file, Game out_game,
                       const fs::path &output, bool share_resources, const Log &log, ContentAnalysis *measure = nullptr);

// "Update the map" (the LODs window): a finished Xbox conversion's (or build's) models done again on the tags it
// prepared, their levels of detail and trims (the LODs window's choices, the Xbox tab's options in `cfg`), and the map
// built again: seconds, instead of converting it again. `update`: the file the conversion left (LodView::update).
// Fails (r.error) when those tags are gone: another conversion or build since.
Result update_xbox_models(const Config &cfg, const fs::path &update, const Log &log);

// What an Xbox conversion's prepared tags depend on besides the map itself: every option the preparation reads,
// including the weapons & vehicles picks, the Level window's choices and the models' options (not the showcase or
// the perf tour: made as the map is built). The same text (and the same models' choices in the LOD library) means
// tags prepared with these options are what a conversion with them would prepare.
std::string xbox_prepare_key(const Config &cfg);

// Convert's shortcut (the Convert tab's "Unpack", then Convert): the tags a conversion or Unpack prepared (`update`:
// Result::update), built as a conversion would build them; for when the caller has checked that the map, the models'
// choices and xbox_prepare_key are as they were. can_build_prepared: false with `why`
// when they can't be used: gone, prepared for another output, or cut down to fit by a build since (textures halved,
// vehicles dropped), which a conversion from scratch with other options might not need.
bool can_build_prepared(const fs::path &update, const fs::path &output, bool share, std::string &why);
Result build_prepared(const Config &cfg, const fs::path &update, const Log &log);

// The models done again on prepared tags with the options in `cfg` (their levels of detail and trims), and the LODs
// window's file written again, without building the map: seconds, for the LODs window after those options changed.
Result redo_xbox_models(const Config &cfg, const fs::path &update, const Log &log);

// The LODs window's "Make again": one model (`model`, its tag path) done again on the tags a conversion prepared (the
// LodView `view_file`'s), from the model as the map made it: its trim and lower-detail versions with its choice now
// (choices.txt) and the Xbox tab's options in `cfg`, and its entry in the window's file drawn again. The map isn't
// built ("Update the map" builds it, the model as it is now). Fails (r.error) when those tags are gone.
Result redo_model_lods(const Config &cfg, const fs::path &view_file, const std::string &model, const Log &log);

// The weapons & vehicles window's measurement made from the tags a conversion (or build) prepared (`update`:
// Result::update), instead of preparing the map again: false (out.error) when they're gone, or the conversion used
// weapons & vehicles picks (the window measures the map as it is). Leaves the tags as the conversion had them.
bool measure_prepared(const Config &cfg, const fs::path &update, ContentAnalysis &out, const Log &log);

// Rewrites HSC script text for the target game (functions/globals it lacks get equivalents or stand-ins).
std::string convert_script_text(Game target, const std::string &text, std::vector<std::string> *notes);

// The scripts window (scripts_win.hpp). A script file: its name ("extracted.hsc") and text.
struct ScriptFile { std::string name, text; };
// The map's own scripts: each .hsc file as invader-recover gets it back out of the map's scenario tag (for a scenario
// in a tags folder: its data folder's scripts, which its build compiles, else the tag's). False (`err`) when there are
// none or they can't be read.
// `tricks` (when given): the old network tricks the scripts play (a host check from whether a unit placed out of
// play exists, a unit dropped on another to signal its death), as the Xbox conversion's log notes them.
bool read_map_scripts(const Config &cfg, const fs::path &input, std::vector<ScriptFile> &files, std::string &err,
                      std::vector<std::string> *tricks = nullptr);
// `files` as a build for `target` compiles them: converted together as a build converts the map's (the target's
// function names, stand-ins for what it lacks, `cfg`'s script options). `notes`: what changed; then, after an empty
// line, how they'll run there (what they cost a tick on the Xbox, any whose calls go too deep for its script stack).
std::vector<ScriptFile> convert_script_files(const Config &cfg, Game target, const std::vector<ScriptFile> &files,
                                             std::vector<std::string> &notes);
// What stops HSC text being read at all ("Line 12: this ( is never closed"), or "" if nothing does. (The build
// compiles the scripts against the map's objects and tags, and says what else is wrong, with the line.)
std::string script_syntax_problem(const std::string &text);
// How deep each script that runs on its own (not static) goes in calls, in bytes of the 512 the Xbox has for each:
// "name bytes a > b > c" (the static scripts at its deepest), one per script (the test driver).
std::vector<std::string> script_stack_report(const std::vector<std::string> &texts);

// Runs a process, returns exit code, captures combined stdout/stderr.
int run_process(const std::vector<std::string> &args, std::string &output);
// A tool run another thread can stop (ProcessStop::stop ends it; one not started yet ends as it starts).
struct ProcessStop {
    std::mutex m;
    bool stopped = false;
    void *proc = nullptr;
    void stop();
};
int run_process(const std::vector<std::string> &args, std::string &output, ProcessStop *stop);
// Every tool run from now on appends a line to `file` (ms, the tool and its first arguments); empty: none.
void set_tool_log(const std::filesystem::path &file);

std::string u8(const fs::path &p);
fs::path from_u8(const std::string &s);

} // namespace porter
