// Halo Map Porter - lower-detail versions (LODs) for models that have none, and a library that keeps them so the
// same model in another map reuses them instead of making them again.
//
// Each part of the model (one shader's triangles) is simplified with meshoptimizer: it removes vertices where that
// changes the shape least, keeping every remaining vertex exactly as it was (position, texture coordinates, normal,
// bones), the part's open edges where it meets other parts (no cracks), and the edges between pieces moved by
// different bones (a wheel stays separate from the body). The result is stored as Halo's triangle strips.
#pragma once
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace lod {

// How a model's shader draws (by its tag path with extension): opaque, cut out where its texture's alpha is half or
// less (alpha-tested, and the texture has see-through parts: leaves, grates), or blended (a transparent shader, an
// alpha-blended decal); from both sides or one. `known` false: its tag couldn't be read.
// Where a cut-out shader's texture is see-through: a grid over it (up to 64 cells a side), a cell set when any of
// its pixels is; and how many times across the texture repeats on the model (its map scale).
struct ClearMask {
    int w = 0, h = 0;
    std::vector<char> clear;
    double u_scale = 1, v_scale = 1;
};
struct ShaderLook {
    enum Kind { kOpaque, kCutOut, kBlended };
    Kind kind = kOpaque;
    bool two_sided = false;
    bool known = false;
    std::shared_ptr<const ClearMask> mask;   // (cut out: where; none: the whole part counts as cut out)
};
using LookUp = std::function<ShaderLook(const std::string &shader_tag)>;

struct Settings {
    std::filesystem::path library;   // the LOD library folder (empty: make every time, keep nothing)
    std::string map;                 // the map being converted (its scenario's name): its own choices come first
    int min_triangles = 1000;        // models with fewer (most detailed version) are left alone
    // The model's shaders (none given: every part is simplified). Trimming a model's most detailed version (seen up
    // close) keeps the triangles drawn cut out (leaf cards, grates: where their texture is see-through,
    // ShaderLook::mask) exactly as made: a card's outline is its texture's. Lower-detail versions simplify them like
    // the rest (a tree's leaf clusters come down too; the LODs window shows each version and can change it).
    LookUp look;
};

// How much of the time each triangle of a first-person model is on screen (fpview.hpp): per geometry (its index in the
// model), per part, per triangle in the part's order (its strip read as triangles); 0 never.
struct Seen {
    std::map<int, std::vector<std::vector<float>>> geometry;
    std::string about;   // what was measured, for the log ("12 animations, 940 frames")
};

struct Result {
    bool changed = false;
    std::string why;                     // nothing changed: why
    int triangles = 0;                   // the model's most detailed version (each region's first permutation)
    int level_triangles[2] = {0, 0};     // its medium and low versions now (0 = none added)
    size_t bytes_added = 0;              // vertex and triangle data added to the tag
    size_t xbox_bytes = 0;               // what that takes in an Xbox map: tag memory and file (32-byte vertices, strips)
    bool from_library = false;           // reused from the library
};

// Adds lower-detail versions to the model tag `model` (.model or .gbxmodel), saved in place: every permutation
// whose detail levels all use one geometry gets a medium version (about half its triangles, used from the "high"
// switch distance down) and a low one (about a fifth, from "medium" down). So does one whose lower levels draw
// another permutation's most detailed geometry (a variant, like one of a tree's four shapes drawing the first shape at
// a distance): it gets lower levels of its own, made from its own shape. A model with no switch distances gets
// `cutoffs` (tag order: super high, high, medium, low, super low; pixels). `tag`: its tag path, for the library's
// index. `targets`: the model's triangles to aim for, medium and low, instead (0: as above; chosen in the LODs
// window), allowed to move the shape further to get there.
// A model's own lower-detail versions taken out (each permutation draws its most detailed geometry at every level;
// geometries nothing draws any more dropped), so add_lods makes new ones: the LODs window's "Make them" for a model the
// map made with poor ones. Permutations the engine picks itself ("~blur") are left as made. False: nothing changed.
bool drop_own_lods(const std::filesystem::path &model);

Result add_lods(const std::filesystem::path &model, const double cutoffs[5], const Settings &settings,
                const std::string &tag = {}, const int targets[2] = nullptr);

// A heavy model's most detailed version made lighter ("trimmed"), for the Xbox: every permutation's most detailed
// geometry is simplified by the same share, aiming at `budget` triangles for the model (its regions' first
// permutations, as the game counts them), but never moving its shape further than `max_change` of the model's size
// or `max_units` world units, whichever is less, so a model whose triangles all show keeps them. Texture seams stay
// exactly as made (the simplifier only slides along them), hard edges left stay as hard, every vertex keeps its bones
// (a character bends as before), and layers drawn over a part (a shield shimmer) follow it. Lower levels made for the
// old version that are now as detailed as the trimmed one draw it instead, and geometries nothing draws any more are
// dropped. Saved in place; the trimmed geometries are kept in the library (.top files) and reused.
// `density` > 0: the budget is that many times Bungie's for the model's kind and size instead (stock_triangles,
// `kind`), and a model is only trimmed when it's over its budget by more than `slack` times.
// `seen` (a first-person model): what's never on screen in its animations is taken out first (even within its budget),
// keeping the edge between what shows and what doesn't as it is; then, to get to its budget, what's seen least of the
// time (under 15%) may move three times as far before what's seen more moves at all.
struct TrimSettings {
    int budget = 4000;
    double max_change = 0.004;
    double max_units = 0.01;
    double density = 0;
    char kind = 's';
    double slack = 1.0;
    const Seen *seen = nullptr;
};
struct Trim {
    bool changed = false;
    std::string why;                 // nothing changed: why
    int before = 0, after = 0;       // most detailed triangles, as made and now
    int unseen = 0;                  // of those taken out, never on screen (`seen`)
    int budget = 0;                  // what it aimed at
    size_t xbox_bytes_saved = 0;     // vertex and triangle data the Xbox map no longer holds (32-byte vertices, strips)
    bool from_library = false;
};
Trim trim_top(const std::filesystem::path &model, const TrimSettings &ts, const Settings &settings, const std::string &tag = {});

// Leaf cards: the separate small pieces of a model's cut-out parts (a tree's or a plant's leaves and fronds, grass,
// branches drawn as pictures on flat cards: drawn with a cut-out shader, reaching see-through texture), each 32
// triangles or fewer and touching no other. A tree can be thousands of them, which trimming keeps exactly as made (a
// card's outline is its texture's), so this is how such a model gets lighter: fewer cards.
struct Cards {
    int cards = 0;            // in its most detailed versions (every permutation's)
    int card_triangles = 0;   // their triangles
    int triangles = 0;        // the model's most detailed triangles (its regions' first permutations, as the game counts)
    // Foliage: 24 cards or more, and a quarter of its triangles or more
    bool foliage() const { return cards >= 24 && card_triangles * 4 >= triangles; }
};
Cards count_cards(const std::filesystem::path &model, const Settings &settings);
// Takes out `share` of the model's leaf cards (0 to 0.9), in every geometry it draws (lower-detail versions too), evenly
// through the model: the cards in order along a path that fills its box (nearby cards next to each other), every
// so many of them taken out, so the foliage thins out the same everywhere and keeps its outline. No part loses its
// last card. Saved in place.
struct Thin {
    bool changed = false;
    std::string why;              // nothing changed: why
    int cards = 0, taken = 0;     // leaf cards in its most detailed versions, and of those taken out
    int before = 0, after = 0;    // most detailed triangles
    size_t xbox_bytes_saved = 0;
    // (fit_cards: Bungie's most for its size, and how deep its cut-out parts stack, as made and now)
    int limit = 0;
    double size = 0, layers_before = 0, layers_after = 0;
};
Thin thin_cards(const std::filesystem::path &model, double share, const Settings &settings);
// Brings a tree or a plant to Bungie's most for its size, and leaves one within it as it is: the most leaf cards
// Bungie's foliage of its size has (theirs from 2 to 16 world units across: 41 cards at 2 or less, 89 at 3.7, 159 at
// 9.8, 193 at 14.1, about 8 more a world unit past that), and its cut-out parts stacked no more than 5.3 layers deep where they
// cover (seen square-on from 8 sides around it; Bungie's deepest, Silent Cartographer's plant clumps; their trees 2
// to 5). One less than a tenth over Bungie's line on cards is left as it is (near enough theirs). The cards taken out are the innermost first (nearest the middle of its box, as a share of it), so it keeps
// its outline and gets thinner inside, where the layers stack; up to 90% of them. Its lower-detail versions lose the
// same share, innermost first. Saved in place.
Thin fit_cards(const std::filesystem::path &model, const Settings &settings);
// Bungie's most leaf cards for a model this size (fit_cards).
int bungie_cards(double size);

// Takes out every separate piece of the model smaller than `share` of its size (the diagonal of the box around its
// most detailed versions; each piece's the same, pieces being triangles that share no place with the rest): small
// decorative bits, bolts, trim, greebles. In every geometry it draws; leaf cards (cut-out parts) are left to
// thin_cards; each geometry keeps its biggest piece. Saved in place. `cards`/`taken` in the result: pieces.
Thin drop_small_pieces(const std::filesystem::path &model, double share, const Settings &settings);

// An Xbox model's compressed vertices name their nodes by a byte (three vertex shader constants a node: nodes 0-42).
// A part with only uncompressed vertices skinned to later nodes (a 54-node MCC biped's fingers and jaw) can't have
// compressed ones made: those vertices go to the nearest node up the skeleton that one can name. Returns how many
// vertices changed (-1: couldn't be read).
int fit_compressed_nodes(const std::filesystem::path &model);

// Triangles that name vertices their part doesn't have (Custom Edition's tools let some through and its game skips
// them; Invader refuses the model): left out, in every geometry. Saved in place. The parts changed (0: none, -1: the
// model couldn't be read or saved).
int drop_bad_triangles(const std::filesystem::path &model);

// What Bungie's stock models of a kind have, for their size: the triangles of the most detailed version (the
// regions' first permutations), `size` the diagonal of the box around them (world units). Fitted to all of Bungie's
// models (Xbox tags; lod.cpp has the numbers). `kind`: f first-person weapon, w weapon or item, b character, v vehicle,
// s scenery and devices.
double stock_triangles(char kind, double size);
// A model's size as stock_triangles takes it: the diagonal of the box around its most detailed geometries (every
// permutation's). 0 if it can't be read.
double model_size(const std::filesystem::path &model);

// What to do with a model, chosen in the LODs window: kept in the library's choices.txt, one line per model, for
// every map that uses it. A model in skip.txt (below) with no line there is left as made: not trimmed, no
// lower-detail versions, no switch distances.
struct Choice {
    char lods = 'a';            // lower-detail versions: a as the Xbox tab says, m make them, n don't (nor switch distances)
    int medium = 0, low = 0;    // m: the model's triangles to aim for (0: automatic, about half and a fifth)
    char top = 'a';             // most detailed version: a as "Heavy models" says, k keep it as made, t trim it
    int top_triangles = 0;      // t: to this many
    int cards = -1;             // leaf cards to take out, in percent: -1 as the Xbox tab says (for foliage), 0 none,
                                // 100 Bungie's most for its size (fit_cards)
    int pieces = 0;             // separate pieces smaller than this percent of the model's size taken out (0: none)
    bool skip = false;          // from skip.txt (lods n, top k)
    bool chosen = false;        // a line in choices.txt
    bool this_map = false;      // the line is for this map only (Settings::map), not every map that uses the model
};
Choice choice(const Settings &settings, const std::string &model_tag, const std::string &object_name);
// A line can be for one map only ("map NAME" after the model): for that map it comes before the model's line for
// every map, which no other map sees changed.
// Writes `c` for the model (its tag path) in choices.txt, replacing its line (for this map only with c.this_map:
// Settings::map's; else the one for every map, and this map's own goes); `note` (e.g. its name and map) ends the
// line. A choice that's all automatic takes the line out (unless the model is in skip.txt: the line overrides that).
// False if it can't.
bool set_choice(const Settings &settings, const std::string &model_tag, const Choice &c, const std::string &note);

// The models never to touch, listed in the library's skip.txt: one per line, a tag path like vehicles/jet/jet.model,
// or just a name like jet (the model's or its object's). The library also keeps index.txt, its record of what it
// holds.
bool skipped(const Settings &settings, const std::string &model_tag, const std::string &object_name);
// Adds a model (its tag path) to skip.txt, with a comment line before it (e.g. its name and map). False if it can't.
bool add_skip(const Settings &settings, const std::string &model_tag, const std::string &comment);

}   // namespace lod
