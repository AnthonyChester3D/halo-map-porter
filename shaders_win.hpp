// Halo Map Porter - the Xbox tab's "Level shaders" window (Windows): the level's shaders with what each one's
// reflection costs on the Xbox and how much it shows, which reflections a conversion drops (the suggested ones, your
// own picks, or none), and the level drawn from where players stand, before and after (levelshaders.hpp).
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <array>
#include <filesystem>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace shadersui {

// Measures the map's level (in a worker thread; `log` may be called from it): the level shaders file, or false with
// `error`.
using Measure = std::function<bool(std::filesystem::path &file, std::string &error, const std::function<void(const std::string &)> &log)>;

// What a conversion does with the level's reflections: 0 the suggested ones go, 1 exactly `drops` go (shader tags),
// 2 they all stay (the default).
struct Picks {
    int mode = 2;
    std::set<std::string> drops;
    // The level's fog and tiny scenery (Config::xbox_fog, xbox_fog_scale, xbox_fog_distance, xbox_fog_start,
    // xbox_scenery_pixels).
    int fog = 0;
    double fog_scale = 1.0;
    double fog_distance = 0;
    double fog_start = -1;
    double tiny_px = 0;
    int weather = 0;   // (Config::xbox_weather)
    int riders = 0;    // 1: no AI for units riding other objects (Config::xbox_rider_ai_off)
    int props = 0;     // small props with very detailed collision: 1 without it, 2 made simpler (Config::xbox_detailed_props)
    int sky = 0;       // 0: the map's own skies drawn in fewer layers, looking the same; 1 as made (Config::xbox_sky)
    int effects = 0;   // 0: the map's own effects no busier than Bungie's; 1 as made; 2 lighter (Config::xbox_effects)
    int lights = 0;    // dynamic lights on the map's objects: 0 as made, 1 no specular, 2 off (Config::xbox_object_lights)
    // The map's own showcase flythrough (showcase.txt's text, showcase.hpp), made in the window; empty: the
    // conversion makes one from the level (Config::xbox_showcase_text).
    std::string showcase;
    // Its QC (the showcase's Pass / Needs fixing): "pass" or "fix" ("" not checked), with the shots it was given for
    // (showcase_qc_shots: a fingerprint of them; a change after clears the pass), and why it needs fixing.
    std::string showcase_qc, showcase_qc_shots, showcase_qc_note;
    // Waypoints for Halo 1 Unlimited's bots placed here (each where an item spawn point that spawns nothing goes:
    // Config::xbox_bot_waypoints), and whether conversions add their own (Config::xbox_bot_nodes: the window plans as
    // a conversion would; not kept with the picks).
    std::vector<std::array<double, 3>> bots;
    // Added waypoints you took out: spots no waypoint is added near (botnodes::Options::removed).
    std::vector<std::array<double, 3>> bots_removed;
    bool bots_auto = true;
    // Ladders for Halo 1 Unlimited's bots (botnodes::Ladder: foot, top end, the way in, a way down too), written to the
    // map's bot file, never into the map. `ladders_set`: changed in the window (kept); else found in the level anew.
    struct Ladder {
        std::array<double, 3> foot{}, top{};
        double dx = 0, dy = 0;
        bool down = true;
    };
    std::vector<Ladder> ladders;
    bool ladders_set = false;
    std::string map_name;   // (the bot file's name: the map's file name without .map, lower case; not kept)
};

// The showcase's "Save to map folder": writes its shots now, without a conversion. `text`: showcase.txt's; `own`: the
// map's own shots (else made from the level, as a conversion makes them). Returns what happened, for the status line.
using SaveShowcase = std::function<std::string(const std::string &text, bool own)>;

// Modal. `key` identifies the map and what changes its level (a measurement is reused while it's the same).
// Returns true on OK with `picks` updated.
// `showcase_only`: opened for the showcase flythrough (its QC): straight to its shots, on any earlier measurement of
// this map (the level's shape is all they need), measured only when there's none.
bool edit(HWND owner, const std::wstring &title, const std::string &key, Measure measure, Picks &picks,
          SaveShowcase save_showcase = nullptr, bool showcase_only = false);
// The fingerprint of a flythrough's shots (Picks::showcase_qc_shots).
std::string shots_fingerprint(const std::string &showcase_text);

// Where measurements are kept between runs of the app.
void set_cache_folder(const std::filesystem::path &dir);

// A conversion measured the map's level as well (Result::shaders): keep a copy for the window, under `key`.
void remember(const std::string &key, const std::filesystem::path &file);

}   // namespace shadersui
