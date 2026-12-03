// Halo Map Porter - portals for a level that has few or none.
//
// A level (structure BSP) is drawn by clusters: the engine starts in the cluster the camera is in and goes on into
// the clusters it can see through the portals between them (an opening's outline: the view is narrowed to it), so
// what's behind walls isn't drawn. A level made without portals is one cluster: everything in view is drawn, walls
// or not.
//
// This finds the open space's rooms and the narrow openings between them (doorways, corridor and tunnel mouths)
// and makes those rooms clusters and those openings portals. The level's own geometry, collision and lightmaps
// stay exactly as they are: only which cluster each region of open space (BSP leaf) is in, the portals, and what
// goes with clusters (their surfaces, visibility and sound data) change.
//
//   1. The open space's convex regions (the collision BSP's leaves) and the openings between them (leaf portals,
//      found by cutting each BSP node's plane down to the space it divides), and the openings collision closes but
//      the eye sees through (glass, grates, invisible walls, hairline seams: hidden_openings in portals.cpp).
//   2. Rooms: a field of how far each point of the open space is from the nearest wall, sampled on a grid. Rooms
//      are its basins around the widest spots (watershed); two basins are one room unless the opening between
//      them is clearly narrower than both.
//   3. Each leaf goes to the room most of it is in (keep_clusters: within the cluster it was in). Where two rooms
//      meet, the boundary moves onto a wall's plane near it when one parts them (a doorway's opening).
//   4. The leaf portals between rooms become the cluster portals (coplanar neighbours merged), within the engine's
//      limits. add_portals writes them into a level that has one cluster, when estimate() says they help.
#pragma once
#include <array>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace portals {

using V3 = std::array<double, 3>;

// An opening between two leaves of the open space (or a leaf and solid: a wall).
struct LeafPortal {
    int front = -1, back = -1;   // leaf on the plane's front side, back side (-1: solid)
    int plane = -1;              // the collision BSP plane it's on
    std::vector<V3> points;      // a convex polygon, wound counterclockwise seen from the front
};

struct Leaves {
    int count = 0;
    std::vector<LeafPortal> portals;     // leaf-leaf and leaf-solid
    std::vector<int> cluster;            // each leaf's cluster now
    V3 lo{}, hi{};                       // the world bounds
};

// Whether a level shader can be seen through (glass, water, grates and fences drawn with alpha testing). `shader`:
// the reference's path without its extension; `group`: its tag group's four letters ("senv", "sgla", "schi"...).
using SeeThrough = std::function<bool(const std::string &shader, const std::string &group)>;

// The leaves of a structure BSP tag and the openings between them, including the ones the collision BSP closes but
// the eye sees through (a seam of solid thinner than a hair between two pieces of the level, an invisible wall,
// glass, a grate: no solid-looking triangle between the two sides). False if it can't be read.
bool leaf_portals(const std::filesystem::path &bsp, Leaves &out, std::string *why = nullptr, const SeeThrough &see_through = nullptr);

// Where players play: the box around the scenario's player spawns, flags, item spawns and vehicles, with room to
// move around them (a level's floors far outside it, like the ground of a backdrop, aren't sampled). `set` false:
// the scenario couldn't be read (every floor is sampled).
// Where players play: a box around the scenario's spawns, flags, equipment and vehicles, less the trigger volumes
// its name says kill whoever enters (a "kill_volume" the scripts test players against: falling off Deathtrap's
// vehicle onto the plains below).
struct PlayArea {
    bool set = false;
    V3 lo{}, hi{};
    struct Box { V3 corner{}, forward{}, left{}, up{}, extents{}; };   // (as the engine tests a trigger volume)
    std::vector<Box> kill;
    bool killed(const V3 &p) const;
};
PlayArea play_area(const std::filesystem::path &scenario);

struct Options {
    double ratio = 0.6;        // two basins are separate rooms when the opening is at most this share of the narrower one
    double min_room = 0.0;     // rooms smaller than this (cubic world units) join a neighbour (0: automatic)
    bool keep_clusters = true; // divide the map's own clusters only (keeps their sky, fog, sound and weather)
    double min_cell = 0.1;     // the distance grid's finest spacing (world units)
    double max_cells = 6e6;    // and its most cells (a bigger level gets a coarser grid)
    double max_cell = 0.75;    // a level that would need a coarser grid than this is left alone (too big)
    bool use_max = true;       // compare an opening with the wider basin (else the narrower)
    int max_pieces = 100000;   // two clusters whose opening takes more portals than this join (not a doorway)
    bool refine = true;        // move room boundaries onto one plane (a doorway's) when one is near
    int reach = 12;            // how far (in leaves) from where two rooms meet that plane may be
    double refine_seconds = 20;   // time for that at most (the rest of the boundaries stay as they are)
    SeeThrough see_through;    // which level shaders can be seen through (none given: all but shader_environment)
    PlayArea area;             // where players play (play_area), for estimate()
    // A level with clusters of its own too: each of them divided further (a new one keeps its cluster's sky, fog,
    // sound and weather, and which clusters it can see), when that draws at least 15% less than its own portals.
    bool replan = false;
    double min_gain = 0.15;    // what they must cut from what's drawn (a typical view's and on average) to be added
    // No rooms to find (open ground) or none worth it: a grid of squares over the ground instead (grid_cells of
    // them, about), within the level's own clusters when it has them.
    bool grid = true;
    int grid_cells = 48;
    // Which clusters can be seen at all from each (occlusion()), for the visibility data: else every one sees every other.
    bool occlude = true;
    std::vector<std::array<double, 3>> cameras;   // where cutscene cameras are (eyes too)
    bool flying = false;                          // something flies (an eye can be anywhere in the open)
    int chunk = 16;            // the most triangles in a subcluster the app writes (rechunk())
};

// A portal between two clusters as Halo stores it: the "front" cluster is behind its plane (a collision BSP plane),
// the "back" one in front; its corners go counterclockwise around the plane's normal.
struct ClusterPortal {
    int front = -1, back = -1, plane = -1;
    std::vector<V3> points;
};
// The portals between the clusters of leaves (`cl`: each leaf's cluster): the leaf portals between two clusters,
// coplanar neighbours merged. `planes_n`/`planes_d`: the BSP's planes (else each portal's own).
void cluster_portals(const Leaves &leaves, const std::vector<int> &cl, std::vector<ClusterPortal> &out,
                     const std::vector<V3> *planes_n = nullptr, const std::vector<double> *planes_d = nullptr);

// How many of the level's triangles the engine draws, from spots a player's eyes can be (above floors), looking
// around level: from the camera's cluster through the portals it can see (each narrowing the view), as the
// engine's visibility does. A triangle counts when it's in a reached cluster and on screen within that cluster's
// view. `Own`: the tag's clusters and portals; `None`: one cluster (no portals); `Given`: `cl` and `portals`.
enum class Arrangement { Own, None, Given };
struct Drawn { double median = 0, high = 0, mean = 0; int samples = 0, triangles = 0; };   // high: 9 in 10 views draw fewer
bool estimate(const std::filesystem::path &bsp, Arrangement which, const std::vector<int> *cl, const std::vector<ClusterPortal> *portals,
              Drawn &out, const PlayArea &area = PlayArea(), const std::vector<std::vector<char>> *pvs = nullptr, int chunk = 0);
// (`chunk`: each cluster's pieces (its subclusters, which the engine checks against the view one by one) of up to that
// many triangles; 0: with `Own`, the tag's own subclusters.)

// The view's shape: the tangents of half its width and height (Halo's 70 degrees across at 4:3 by default), and the
// pitches it looks at from each spot (level alone by default).
struct ViewShape {
    double tan_x = 0.7002075382097097, tan_y = 0.5251556536572823;
    std::vector<double> pitches;
    std::vector<double> eye_heights;   // above the floor (a standing player's eyes, 0.62, by default)
    bool count_front = false;          // count the triangles facing the camera too
};
// Halo 1 Unlimited's console view: 16:9, as tall as Halo's 4:3 one and wider (86 degrees across: H1U's widescreen),
// looking down steeply to a little up (a player on a tower looking down draws most: Cursed Halo's Prison, Dec 2026);
// from a standing player's eyes, a vehicle's chase camera (about 2 up) and, on a map with flying vehicles, a Banshee
// over it (8 and 20 up), where those are inside the level.
inline ViewShape console_view(bool flying = false) {
    ViewShape v;
    v.tan_x = v.tan_y * 16 / 9;
    v.pitches = {-60, -40, -20, 0, 20};
    v.eye_heights = {0.62, 2.0};
    if (flying) v.eye_heights.insert(v.eye_heights.end(), {8.0, 20.0});
    v.count_front = true;
    return v;
}
// The most level triangles one view draws (the engine's count: every triangle of every subcluster it draws, through
// the portals from the camera's cluster), from `count` views where players' eyes can be (as estimate() samples them),
// each looked at with `shape`; where and which way it looks (degrees: yaw 0 = +x, counterclockwise; pitch up). -1
// when the level has no floors.
// With shape.count_front: `most_front`, the most facing the camera in one view; `most_kept`, the most H1U keeps in one
// view past its raised cap of 32,768: those facing the camera and those facing away whose shader isn't an opaque
// environment shader (senv), which it draws anyway. Over 32,768 kept, that view loses its farthest.
int busiest_view(const std::filesystem::path &bsp, const PlayArea &area, int count, const ViewShape &shape, V3 *eye = nullptr,
                 double *yaw = nullptr, double *pitch = nullptr, int *most_front = nullptr, int *most_kept = nullptr);

// A spot on open, level ground near `near` (within `search` units across), with room `radius` units around it and
// 2.5 up (a vehicle made there fits): the nearest one found, standing on the ground. False if none.
bool ground_spot(const std::filesystem::path &bsp, const V3 &near, double radius, double search, V3 &spot);

// Views from where players play (as estimate() samples them, with the tag's own clusters and portals): where the
// eyes are, which way they look (level), and the level's surfaces the engine draws.
struct SampleView { V3 eye{}; double yaw = 0; std::vector<int> drawn; };
bool sample_views(const std::filesystem::path &bsp, const PlayArea &area, int count, std::vector<SampleView> &out);
// Where a player's eyes can be: up to `count` spots 0.62 units above the level's floors (spread by their area; in the
// play area when it has floors there), inside the level. False when it has no floors.
bool eye_points(const std::filesystem::path &bsp, const PlayArea &area, int count, std::vector<V3> &out);
// Which of `points` are inside the level (in one of its rooms, not solid or outside): where an object is drawn while
// this BSP is loaded. False when it can't be read.
bool inside_level(const std::filesystem::path &bsp, const std::vector<V3> &points, std::vector<char> &inside);

// The clusters add_portals would make: each leaf's new cluster. `report`: what it did, or why it couldn't.
bool plan(const std::filesystem::path &bsp, const Options &options, Leaves &leaves, std::vector<int> &cluster_of_leaf,
          std::string *report = nullptr);

struct Result {
    bool changed = false;
    std::string why;                       // nothing changed: why
    int clusters_before = 0, clusters_after = 0, portals_before = 0, portals_after = 0;
    double drawn_before = 0, drawn_after = 0;             // level triangles drawn from a typical spot (estimate)
    double drawn_high_before = 0, drawn_high_after = 0;   // and the most in 9 views out of 10
    bool grid = false;                     // the clusters are a grid's squares (no rooms found worth it)
    double grid_cell = 0;                  // their size (world units)
    std::string rooms_why;                 // grid: why not rooms
    int pairs = 0, hidden = 0;             // cluster pairs, and how many of them the visibility data says can't see
};

// Each of the level's clusters' subclusters made again, of up to `most` triangles each (near each other, halved
// across their longest side, height too): the engine checks each one's box against its view of the cluster, so
// smaller ones draw less of a cluster seen only in part (over a wall, through a doorway's corner), and a dynamic
// light takes less again. Kept when the estimate draws less (`original`: the tag as it was).
struct ChunkResult {
    bool changed = false;
    std::string why;
    int before = 0, after = 0;                   // subclusters
    double drawn_before = 0, drawn_after = 0, high_before = 0, high_after = 0;
    long long bytes = 0;                         // what the map grows by (about)
    std::string original;
};
ChunkResult rechunk(const std::filesystem::path &bsp, int most, const PlayArea &area);

// A level's triangles, for measuring how much of it a light reaches (the Xbox draws every level triangle a dynamic
// light reaches again, for each light, out of 32,768 triangles a frame).
struct LevelTriangles {
    std::vector<V3> centre;
    std::vector<double> radius;   // each triangle's bounding sphere
    bool load(const std::filesystem::path &bsp);
    int within(const V3 &p, double r) const;   // triangles within r of p
};

// What a dynamic light makes the engine draw again of a level (structure_visibility_build_surfaces): a light of
// radius 2 or more takes whole subclusters (a cluster's pieces of up to about 100 triangles, some spanning much of
// the level) whose bounds touch the box around its sphere, not just the triangles it reaches; under 2, the
// triangles near it. Of those, the ones in view are drawn again, for its diffuse and its specular pass.
struct LevelChunks {
    struct Chunk { V3 lo{}, hi{}; std::vector<int> surfaces; };
    std::vector<Chunk> chunks;
    LevelTriangles triangles;
    int surface_count = 0;
    bool load(const std::filesystem::path &bsp);
    int gathered(const V3 &p, double r) const;   // the level triangles a light of radius r at p takes
};

// Which clusters each cluster can see at all (sees[a][c]), by rays from where eyes can be in `a` (above floors, up
// to eye_height; near its portals; cameras; anywhere open when something flies) to `c`'s surfaces and open space:
// hidden only when every ray meets a drawn, solid-looking level triangle face on (glass, grates, water and walls
// only the collision has hide nothing). Neighbours (a portal between them) and every cluster a seen ray goes
// through are seen. `cl`: each leaf's cluster; `ps`: the portals between them.
struct Occlusion {
    SeeThrough see_through;
    std::vector<std::array<double, 3>> cameras;
    bool flying = false;
    double eye_height = 3.0;          // world units above a floor (a jump, a vehicle's camera)
    long long rays_per_pair = 2048;   // at most, before a cluster is called hidden from another
    int margin = 1;                   // and then what's this many portals from a seen cluster is seen too
};
struct OcclusionStats { int pairs = 0, hidden = 0; long long rays = 0; };
std::vector<std::vector<char>> occlusion(const std::filesystem::path &bsp, const Leaves &leaves, const std::vector<int> &cl,
                                         const std::vector<ClusterPortal> &ps, const Occlusion &o, OcclusionStats *stats = nullptr);

// Adds portals to a structure BSP tag with one cluster (saved in place), when they'd cut what's drawn by at least
// 15% (estimate()). Its clusters get the one cluster's settings; every cluster may see every other (the portals do
// the culling); the sound data is each pair's distance through the portals.
Result add_portals(const std::filesystem::path &bsp, const Options &options = Options());

// Fewer clusters for a level cut into more than it needs (H1U's DeathTrap test): every object that moves finds the
// clusters its sphere touches by walking their portals (structure_clusters_in_sphere), so fewer portals walk less.
// `mode` 1: neighbouring clusters with the same settings (sky, fog, background sound, sound environment, weather)
// made one, so every area sounds as it did; 2: the whole level one cluster (no portals: its areas' sound and weather
// those of its first cluster). The portals left are the level's own, as they were; each new cluster's visibility is
// what any of its old ones saw. The level's geometry, collision and lightmaps don't change.
Result merge_clusters(const std::filesystem::path &bsp, int mode);

// Water without a fog plane: the clusters inside the scenario's trigger volumes named "water..." ("water_river")
// are made underwater as a whole (each cluster's fog: a water fog region, no plane), as the engine
// (scenario_location_underwater) tests it: so a river between two lakes at different heights can be water, which a
// level's fog planes (one height each) can't be. A cluster is water when most of its open space is in a volume; the
// engine has no finer say than a cluster, so a cluster only partly in one is reported (put a portal where the
// volume's edge crosses it: the water's surface, its ends).
struct WaterCluster {
    int cluster = -1;
    double inside = 0;          // its share of open space in the volume (0..1)
    V3 rest{};                  // the middle of its part on the other side of the volume's edge
    double rest_lo = 0, rest_hi = 0;   // and that part's height (z) range
    bool was_water = false;     // it was underwater already (a fog plane's water or a water region)
};
struct WaterVolume {
    std::string name;
    std::vector<WaterCluster> water;     // made water (inside >= 0.5)
    std::vector<WaterCluster> partly;    // touched but not water, or water with much of it outside
    int region = -1;                     // the fog region used
    std::string fog;                     // its fog tag
};
struct WaterResult {
    bool any = false;          // the scenario has water volumes
    bool needs = false;        // a cluster's fog is to change
    bool changed = false;      // the BSP was saved
    std::string why;           // couldn't: why
    std::vector<WaterVolume> volumes;   // the ones touching this BSP's open space
    std::vector<std::string> untouched; // ones that don't
    bool region_added = false;
};
// `is_water`: whether a fog tag ("path/name.fog") is water (its "is water" flag). `write` false: only report.
WaterResult water_volumes(const std::filesystem::path &bsp, const std::filesystem::path &scenario,
                          const std::function<bool(const std::string &fog)> &is_water, bool write = true);

}   // namespace portals
