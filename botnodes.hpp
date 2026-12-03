// Halo Map Porter - route points for Halo 1 Unlimited's multiplayer bots, added where they need them.
//
// The bots (Halo 1 Unlimited's bots.c) go between waypoints made from a map's player spawns, item spawn points and
// netgame flags: each dropped onto the ground under it (3 units at most), teleporters first, then spawns, item spots,
// the other flags; one within 1 unit of another is that one; 512 at most, the rest left out. Each links both ways to
// its nearest (a floor up or down counting double), up to 8 within 40 units and at least 2. A hop between two is
// walked with Halo's AI path search (path.c): a best-first search over the level's walkable collision surfaces, from
// one to the next across their shared edges, that opens 1,024 surfaces at most, goes no further than twice the hop
// plus 10 units (60 at most), and stops when it gets no closer. When it doesn't reach the waypoint's surface, the bot
// walks to the closest spot it found and searches again from there: on a level cut into many small surfaces, a hop
// from the ground up to a walkway runs out before it finds the stairs, and the bot stands under its waypoint. Shorter
// hops fix that, and an item spawn point with every game type "none" (it never spawns anything) is a waypoint too.
//
// plan() makes the waypoints and links as the bots do, runs each hop's search as the game does (both ways), and for
// a hop the search can't finish but the level's walkable surfaces do join, follows their shortest way and adds
// waypoints along it, each as far along as a search from the last still finishes (with room to spare), until the
// rest of the way finishes too. Again with the new waypoints' own links, a few times.
#pragma once
#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace botnodes {

using V3 = std::array<double, 3>;

struct Options {
    int budget = 512;          // the bots' waypoints
    int spare = 8;             // left free of that (for the map's later changes)
    int max_add = 48;          // nodes added at most
    int node_limit = 1024;     // the game's search's surfaces at most (PATH_NODE_LIST_SIZE)
    int plan_limit = 640;      // a hop with a node added is planned to open no more than this (room to spare)
    double radius = 0.25;      // the bots' pathfinding radius (a biped's collision radius and a little)
    double jump = 0.8;         // a ledge this high a search's end can be straight from (the cyborg's crouch-jump, 9 in 10)
    double drop = 2.7;         // and a drop this far down (the globals' harmless fall: 3 units, 9 in 10 of it)
    int rounds = 3;            // plans again with the nodes' own links
    bool features = true;      // waypoints along the level's ramps and narrow ways (doorways, tunnels, bridges), and on
                               // open floor far from every waypoint
    int max_features = 400;    // those at most (the bots' 512 waypoints, less the map's, usually stop them first)
    std::vector<char> walk_from;   // per point given: bots walk on from it (empty: every point). The player spawns and your
                                   // waypoints: an item spot, flag or teleporter on a ledge only a trick jump reaches would
                                   // have the floor up there taken as floor bots walk (a teleporter's way out counts once its
                                   // way in is reached)
    std::vector<V3> removed;       // spots you took an added waypoint out of (the Level window): none is added within
                                   // kRemovedRadius of one, though the map's own and yours still are
    std::vector<V3> ladder_tops;   // each ladder's top and foot (find_ladders): bots climb it, so a platform only a ladder
    std::vector<V3> ladder_feet;   // reaches (Snow Space's sniper rifles) is floor they walk too, once its foot is
};

const double kRemovedRadius = 1.5;

struct Hop {                   // a link, walked one way
    int a = -1, b = -1;        // waypoints (indices into Result::waypoints)
    bool ok = false;           // the game's search finishes it (or ends where a jump or drop does)
    bool joined = false;       // the level's walkable surfaces join its ends (a search with no limits would)
    bool around = false;       // it fails, but the links that work go from a to b another way
    int opened = 0;            // surfaces the game's search opened
    double straight = 0;
};

struct Result {
    bool ok = false;
    std::string why;           // not ok: why
    int given = 0;             // the map's own waypoints (after merging; on the ground)
    int dropped = 0;           // of the points given, ones with no ground under them, or past the budget
    int merged = 0;            // of them, ones within 1 unit of an earlier one's ground (that waypoint; past the
                               // budget, one already counted there)
    int no_ground = 0;         // ones with no ground within 3.5 units under them (no waypoint)
    std::vector<int> left_out; // the points (indices into those given) that would be waypoints but for the budget
    std::vector<int> point_waypoint;   // each point given: its waypoint (into `waypoints`; an earlier point's when
                                       // merged), or -1
    std::vector<V3> waypoints; // the map's, then the nodes added (on the ground)
    std::vector<V3> added;     // the nodes as placed in the scenario (a little above the ground)
    std::vector<int> added_kind;   // each one's: 0 where the search can't finish a hop, 1 a ramp, 2 a narrow way, 3 open, 4 a doorway (a portal)
                                   // floor far from every waypoint
    int on_ramps = 0, in_narrow = 0, on_open = 0;
    std::vector<Hop> hops;     // the links (both ways) with the nodes added
    int failing_before = 0, failing_after = 0;   // hops the search can't finish, before and after the nodes
    int stuck_before = 0, stuck_after = 0;       // of those, ones the links that work don't go around either
    int unjoined = 0;          // of those after, ones no walk joins (a jump, a ladder, a lift, a teleporter)
    long reach_before = 0, reach_after = 0;   // of the map's waypoints, pairs (a to b) the links that work join
    std::vector<std::vector<V3>> walks;   // the ways nodes were added along
    int walkable = 0, surfaces = 0;       // the level's walkable collision surfaces, of all of them
};

// `points`: the map's points as the bots take them (in their order: teleporters, spawns, item spots, other flags);
// `teleporters`: how many of them are teleporter ends at the start (way in, its way out, ...: pairs).
// Nothing is added past the budget.
Result plan(const std::filesystem::path &bsp, const std::vector<V3> &points, int teleporters, const Options &options = Options());

// A ladder for Halo 1 Unlimited's bots (v1.64 and later: "ladder fx fy fz tx ty tz dx dy" in the map's bot file): the
// foot node, on the floor in front of it; the top end, a node on the upper floor; (dx, dy) the way a climber walks
// into it (the opposite of the way its front faces). The bot walks along it into the ladder, steered back onto the
// line through the foot, and once its feet are 0.15 above the top end's height it jumps and walks to the top end.
// `down`: a climb-down link top -> foot too ("link ... c": the bot walks straight off the top, a drop it survives).
// Positions on the ground, as the game drops a node.
struct Ladder {
    V3 foot{}, top{};
    double dx = 0, dy = 0;
    bool down = true;
};

// The level's ladders: its climbable collision surfaces (bipeds climb them at any slope while facing them), joined
// where they share a corner. Each one's foot: the floor about 0.75 out from its front at its bottom; its top end: the
// upper floor about 0.75 behind its top edge, else in front of it about 1.6 out (a ladder up the back of an alcove,
// like Prisoner's four), else beside its top. Ones with no floor at the foot or the top are left out.
std::vector<Ladder> find_ladders(const std::filesystem::path &bsp);

// Hops the game's search can't finish and no walk joins, with their two ends stacked (less than 2 units apart
// across, a unit or more apart in height): where a ladder, a lift or a jump the bots don't know may be. Pairs of
// waypoints (a below b), each pair once.
std::vector<std::pair<int, int>> stacked_hops(const Result &r);

// The bot file Halo 1 Unlimited reads for the map (maps\bots\<map>.txt for a stock map, bots.txt in a folder map's
// folder; 64 KB at most): node lines for the waypoints `added` and `mine` (on the ground), each ladder's two nodes,
// then its "ladder" line and, coming down, its "link top foot c" line. Numbers with 2 decimals, the same in each.
// At most 16 ladders (the game's limit). `note` gets what was left out, if anything.
// `unusable`: links the game will make that its own search can't walk (each one way: from, to), written as
// "link from to b" so the bots start out knowing them unusable, as a trained map's do (unusable_links).
std::string bot_file(const std::string &map, const std::vector<V3> &added, const std::vector<V3> &mine,
                     const std::vector<Ladder> &ladders, std::string *note = nullptr,
                     const std::vector<std::pair<V3, V3>> &unusable = {});

// The links in `r` (the game's, with the waypoints added) that the game's search can't finish, one way each (from,
// to), teleporters left out, nor ones across a gap or down where no walk joins the ends (bots jump or drop about half
// of those). Against five trained maps (Dec 2026), the bot trainer had 9 in 10 of these unusable; they're a third of
// all it finds, the rest bots failing on the way (stuck on scenery, knocked off), which only training finds.
std::vector<std::pair<V3, V3>> unusable_links(const Result &r);

// A map's new bot file with what Halo 1 Unlimited's bot trainer learned kept: when the file already beside the map
// (`had`) has a "trained" line, the new file's comments, then the old file's training (its comments about it, its
// trained line, its nodes in their order and its "l" links, which number them), then the new file's nodes that aren't
// already there (within a quarter unit) and its ladder and link lines that aren't (but not its guessed unusable
// links, "link ... b": training's own stand). Otherwise the new file as it is.
// `note` says what was kept.
std::string keep_training(const std::string &had, const std::string &fresh, std::string *note = nullptr);

// A picture of it from above (a .bmp): the walkable floors by height, the waypoints (blue), the nodes added
// (orange), the ways they were added along (yellow), the hops still failing (red) and the ladders (green: foot to top).
bool picture(const std::filesystem::path &bsp, const Result &r, const std::filesystem::path &bmp,
             const std::vector<Ladder> *ladders = nullptr);

}   // namespace botnodes
