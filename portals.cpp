// Halo Map Porter - portals for a level that has few or none (see portals.hpp)
#include "portals.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <thread>
#include <tuple>
#include <unordered_map>

#include "tagfile.hpp"

namespace portals {

namespace fs = std::filesystem;

namespace {

V3 operator+(V3 a, V3 b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 operator-(V3 a, V3 b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 operator*(V3 a, double s) { return {a[0] * s, a[1] * s, a[2] * s}; }
double dot(V3 a, V3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 cross(V3 a, V3 b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
double len(V3 a) { return std::sqrt(dot(a, a)); }

const double kEps = 0.0005;   // world units (a unit is 10 feet)

struct Plane { V3 n; double d; };   // n.p - d: positive in front

using Poly = std::vector<V3>;

// The part of `w` in front of the plane (keep_front) or behind it. Empty: none.
Poly clip(const Poly &w, const Plane &p, bool keep_front) {
    if (w.size() < 3) return {};
    std::vector<double> s(w.size());
    bool all_in = true, all_out = true;
    for (size_t i = 0; i < w.size(); i++) {
        s[i] = (dot(p.n, w[i]) - p.d) * (keep_front ? 1 : -1);
        if (s[i] < -kEps) all_in = false;
        if (s[i] > kEps) all_out = false;
    }
    if (all_in) return w;
    if (all_out) return {};
    Poly out;
    for (size_t i = 0; i < w.size(); i++) {
        size_t j = (i + 1) % w.size();
        if (s[i] >= -kEps) out.push_back(w[i]);
        if ((s[i] > kEps && s[j] < -kEps) || (s[i] < -kEps && s[j] > kEps)) {
            double t = s[i] / (s[i] - s[j]);
            out.push_back(w[i] + (w[j] - w[i]) * t);
        }
    }
    if (out.size() < 3) return {};
    return out;
}

double area(const Poly &w) {
    V3 a{0, 0, 0};
    for (size_t i = 1; i + 1 < w.size(); i++) a = a + cross(w[i] - w[0], w[i + 1] - w[0]);
    return 0.5 * len(a);
}

// A square on the plane, `size` from its middle, wound counterclockwise seen from the front.
Poly base_winding(const Plane &p, double size) {
    int ax = 0;
    for (int k = 1; k < 3; k++)
        if (std::fabs(p.n[k]) > std::fabs(p.n[ax])) ax = k;
    V3 up = ax == 2 ? V3{1, 0, 0} : V3{0, 0, 1};
    V3 v = up - p.n * dot(up, p.n);
    v = v * (1.0 / len(v));
    V3 u = cross(v, p.n);
    V3 o = p.n * p.d;
    return {o - u * size - v * size, o + u * size - v * size, o + u * size + v * size, o - u * size + v * size};
}

// Tree node ids: an internal node's index (>= 0), a leaf (kLeaf - index), solid, or the outside of the world box.
const int kSolid = -1, kOutside = -2, kLeaf = -3;
int leaf_id(int k) { return kLeaf - k; }
bool is_leaf(int id) { return id <= kLeaf; }
int leaf_of(int id) { return kLeaf - id; }

struct TreePortal {
    Poly w;
    Plane plane;
    int plane_index = -1;
    int nodes[2] = {0, 0};   // the node in front of the plane, behind it
    bool alive = true;
};

// The collision BSP: its planes and tree (enough to find the leaf a point is in, and the leaves' portals).
struct Bsp {
    std::vector<Plane> planes;
    struct Node { int plane, front, back; };
    std::vector<Node> nodes;
    int leaves = 0;
    V3 lo{}, hi{};   // world bounds
    // The leaf a point is in (-1: solid).
    int leaf_at(const V3 &p) const {
        int id = 0;
        for (size_t steps = 0; id >= 0 && steps <= nodes.size(); steps++) {
            const Node &n = nodes[(size_t)id];
            const Plane &pl = planes[(size_t)n.plane];
            id = dot(pl.n, p) - pl.d >= 0 ? n.front : n.back;
        }
        return is_leaf(id) ? leaf_of(id) : -1;   // (a loop in a broken tree: solid)
    }
};

bool load_bsp(const tagfile::Elem &r, Bsp &b, std::string *why) {
    auto fail = [&](const char *w) { if (why) *why = w; return false; };
    tagfile::Block cbs = r.block("collision bsp");
    if (cbs.size() == 0) return fail("has no collision BSP");
    tagfile::Elem cb = cbs[0];
    tagfile::Block bn = cb.block("bsp3d nodes"), bp = cb.block("planes"), bl = cb.block("leaves");
    if (bn.size() == 0 || bl.size() == 0) return fail("has no BSP tree");
    if (r.block("leaves").size() != bl.size()) return fail("has a leaf list that doesn't match its BSP tree");
    b.planes.resize(bp.size());
    for (size_t i = 0; i < bp.size(); i++) {
        V3 n{bp[i].num("plane", 0), bp[i].num("plane", 1), bp[i].num("plane", 2)};
        double l = len(n), d = bp[i].num("plane", 3);
        if (l > 0) { n = n * (1 / l); d /= l; }
        b.planes[i] = {n, d};
    }
    b.nodes.resize(bn.size());
    b.leaves = (int)bl.size();
    auto child = [&](uint32_t c) -> int {
        if (c == 0xFFFFFFFFu) return kSolid;
        if (c & 0x80000000u) return leaf_id((int)(c & 0x7FFFFFFFu));
        return (int)c;
    };
    for (size_t i = 0; i < bn.size(); i++) {
        uint32_t pl = (uint32_t)bn[i].integer("plane") & 0x7FFFFFFFu;
        if (pl >= b.planes.size()) return fail("has a BSP node with no plane");
        b.nodes[i] = {(int)pl, child((uint32_t)bn[i].integer("front child")), child((uint32_t)bn[i].integer("back child"))};
        for (int c : {b.nodes[i].front, b.nodes[i].back})
            if ((c >= 0 && c >= (int)b.nodes.size()) || (is_leaf(c) && leaf_of(c) >= b.leaves))
                return fail("has a broken BSP tree");
    }
    // A tree: every node has one parent (the root none), so following children always ends.
    std::vector<int> parents(b.nodes.size(), 0);
    for (auto &n : b.nodes)
        for (int c : {n.front, n.back})
            if (c >= 0) parents[(size_t)c]++;
    if (parents[0] != 0) return fail("has a broken BSP tree");
    for (int k : parents)
        if (k > 1) return fail("has a broken BSP tree");
    b.lo = {r.num("world bounds x", 0), r.num("world bounds y", 0), r.num("world bounds z", 0)};
    b.hi = {r.num("world bounds x", 1), r.num("world bounds y", 1), r.num("world bounds z", 1)};
    return true;
}

// The portals between the tree's leaves, and between leaves and solid (walls).
void portalize(const Bsp &b, std::vector<LeafPortal> &result) {
    const std::vector<Plane> &planes = b.planes;
    const std::vector<Bsp::Node> &nodes = b.nodes;
    // Portals between the tree's nodes (Quake's qbsp way): the world box's six sides first, between the root and
    // the outside; then at each node, its plane cut down to the node's space (by the portals around it) is a new
    // portal between its two children, and the portals around it are split between its children.
    std::vector<TreePortal> ps;
    std::vector<std::vector<int>> on;   // portals touching each node
    auto slot = [&](int id) -> std::vector<int> & {
        if (id >= 0) return on[(size_t)id];
        if (id == kSolid) return on[nodes.size()];
        if (id == kOutside) return on[nodes.size() + 1];
        return on[nodes.size() + 2 + (size_t)leaf_of(id)];
    };
    on.resize(nodes.size() + 2 + (size_t)b.leaves);
    auto add = [&](TreePortal p) {
        int k = (int)ps.size();
        ps.push_back(std::move(p));
        slot(ps[k].nodes[0]).push_back(k);
        slot(ps[k].nodes[1]).push_back(k);
    };
    auto unlink = [&](int k, int id) {
        auto &v = slot(id);
        v.erase(std::remove(v.begin(), v.end(), k), v.end());
    };
    V3 lo = b.lo - V3{16, 16, 16}, hi = b.hi + V3{16, 16, 16};
    double size = 4 * std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2], 100.0});
    for (int ax = 0; ax < 3; ax++)
        for (int side = 0; side < 2; side++) {
            // The box's side: its plane faces out (the world is behind it).
            Plane p;
            p.n = {0, 0, 0};
            p.n[ax] = side == 0 ? 1 : -1;
            p.d = side == 0 ? hi[ax] : -lo[ax];
            Poly w = base_winding(p, size);
            for (int ax2 = 0; ax2 < 3; ax2++)
                for (int s2 = 0; s2 < 2 && ax2 != ax; s2++) {
                    Plane q;
                    q.n = {0, 0, 0};
                    q.n[ax2] = s2 == 0 ? 1 : -1;
                    q.d = s2 == 0 ? hi[ax2] : -lo[ax2];
                    w = clip(w, q, false);
                }
            TreePortal tp;
            tp.w = w;
            tp.plane = p;
            tp.nodes[0] = kOutside;
            tp.nodes[1] = 0;
            add(tp);
        }
    // Each node's parent and which side of it the node is on, for its space: the box, cut by its ancestors' planes.
    std::vector<int> parent(nodes.size(), -1);
    std::vector<char> in_front(nodes.size(), 0);
    for (size_t i = 0; i < nodes.size(); i++)
        for (int side = 0; side < 2; side++) {
            int c = side == 0 ? nodes[i].front : nodes[i].back;
            if (c >= 0) { parent[(size_t)c] = (int)i; in_front[(size_t)c] = side == 0; }
        }
    std::vector<Plane> box;
    for (int ax = 0; ax < 3; ax++)
        for (int side = 0; side < 2; side++) {
            Plane q;
            q.n = {0, 0, 0};
            q.n[ax] = side == 0 ? 1 : -1;
            q.d = side == 0 ? hi[ax] : -lo[ax];
            box.push_back(q);
        }
    // Depth first, without recursion (a BSP can be deep).
    std::vector<int> todo{0};
    while (!todo.empty()) {
        int i = todo.back();
        todo.pop_back();
        const Bsp::Node &nd = nodes[(size_t)i];
        const Plane &pl = planes[(size_t)nd.plane];
        // The node's own portal: its plane, within its space.
        Poly w = base_winding(pl, size);
        for (const Plane &q : box) w = clip(w, q, false);
        for (int c = i; parent[(size_t)c] >= 0 && !w.empty(); c = parent[(size_t)c])
            w = clip(w, planes[(size_t)nodes[(size_t)parent[(size_t)c]].plane], in_front[(size_t)c] != 0);
        // The portals around it, split between its children.
        std::vector<int> around = slot(i);
        for (int k : around) {
            int side = ps[(size_t)k].nodes[0] == i ? 0 : 1;
            int other = ps[(size_t)k].nodes[1 - side];
            unlink(k, i);
            unlink(k, other);
            ps[(size_t)k].alive = false;
            Poly f, b;
            bool on_plane = true;
            for (const V3 &x : ps[(size_t)k].w) on_plane = on_plane && std::fabs(dot(pl.n, x) - pl.d) <= kEps;
            if (on_plane) {   // on this node's plane: it goes to the child on the node's side of it
                bool front = (side == 0) == (dot(ps[(size_t)k].plane.n, pl.n) > 0);
                (front ? f : b) = ps[(size_t)k].w;
            } else {
                f = clip(ps[(size_t)k].w, pl, true);
                b = clip(ps[(size_t)k].w, pl, false);
            }
            for (int pass = 0; pass < 2; pass++) {
                Poly &part = pass == 0 ? f : b;
                if (part.empty()) continue;
                TreePortal q;
                q.w = std::move(part);
                q.plane = ps[(size_t)k].plane;
                q.plane_index = ps[(size_t)k].plane_index;
                q.nodes[side] = pass == 0 ? nd.front : nd.back;
                q.nodes[1 - side] = other;
                add(q);
            }
        }
        slot(i).clear();
        if (!w.empty() && area(w) > 1e-6) {
            TreePortal q;
            q.w = std::move(w);
            q.plane = pl;
            q.plane_index = nd.plane;
            q.nodes[0] = nd.front;
            q.nodes[1] = nd.back;
            add(q);
        }
        if (nd.back >= 0) todo.push_back(nd.back);
        if (nd.front >= 0) todo.push_back(nd.front);
    }
    // What's left: portals between leaves (and solid, and the outside).
    for (auto &p : ps) {
        if (!p.alive || p.w.size() < 3 || p.plane_index < 0) continue;
        bool fl = is_leaf(p.nodes[0]), bl2 = is_leaf(p.nodes[1]);
        if (!fl && !bl2) continue;
        if ((!fl && p.nodes[0] != kSolid) || (!bl2 && p.nodes[1] != kSolid)) continue;   // (the outside)
        if (area(p.w) < 1e-6) continue;
        LeafPortal lp;
        lp.front = fl ? leaf_of(p.nodes[0]) : -1;
        lp.back = bl2 ? leaf_of(p.nodes[1]) : -1;
        lp.plane = p.plane_index;
        lp.points = p.w;
        result.push_back(std::move(lp));
    }
}

bool load_triangles(const tagfile::Elem &r, std::vector<std::array<V3, 3>> &tri, std::vector<char> *not_senv = nullptr);
void hidden_openings(const Bsp &b, const tagfile::Elem &r, const SeeThrough &see_through, std::vector<LeafPortal> &portals);

}   // namespace

bool leaf_portals(const fs::path &bsp_file, Leaves &out, std::string *why, const SeeThrough &see_through) {
    tagfile::Tag t;
    if (!t.load(bsp_file)) {
        if (why) *why = "couldn't be read";
        return false;
    }
    Bsp b;
    if (!load_bsp(t.root(), b, why)) return false;
    out = Leaves();
    out.count = b.leaves;
    tagfile::Block sl = t.root().block("leaves");
    out.cluster.resize((size_t)out.count);
    for (int i = 0; i < out.count; i++) out.cluster[(size_t)i] = (int)sl[(size_t)i].integer("cluster");
    out.lo = b.lo;
    out.hi = b.hi;
    portalize(b, out.portals);
    hidden_openings(b, t.root(), see_through, out.portals);
    return true;
}

namespace {

// Squared distance transform along one line (Felzenszwalb and Huttenlocher): d[i] = min over j of f[j] + (i - j)^2.
void edt_line(const float *f, int n, float *d, std::vector<int> &v, std::vector<float> &z) {
    v.resize((size_t)n);
    z.resize((size_t)n + 1);
    int k = 0;
    v[0] = 0;
    z[0] = -1e30f;
    z[1] = 1e30f;
    for (int q = 1; q < n; q++) {
        if (f[q] >= 1e29f) continue;   // (no wall here: skipped)
        if (f[v[(size_t)k]] >= 1e29f) { v[(size_t)k] = q; continue; }
        float s;
        while (true) {
            int p = v[(size_t)k];
            s = ((f[q] + (float)q * q) - (f[p] + (float)p * p)) / (2.0f * (q - p));
            if (s <= z[(size_t)k] && k > 0) k--;
            else break;
        }
        k++;
        v[(size_t)k] = q;
        z[(size_t)k] = s;
        z[(size_t)k + 1] = 1e30f;
    }
    if (f[v[0]] >= 1e29f) {   // no wall on the line at all
        for (int q = 0; q < n; q++) d[q] = f[q];
        return;
    }
    k = 0;
    for (int q = 0; q < n; q++) {
        while (z[(size_t)k + 1] < (float)q) k++;
        int p = v[(size_t)k];
        d[q] = (float)(q - p) * (q - p) + f[p];
    }
}

// Maximum flow (Dinic), for the smallest opening between two rooms.
struct Flow {
    struct E { int to; double cap; };
    std::vector<E> e;
    std::vector<std::vector<int>> g;
    std::vector<int> level, it;
    explicit Flow(int n) : g((size_t)n), level((size_t)n), it((size_t)n) {}
    void add(int a, int b, double c) {   // both ways (an opening is passable both ways)
        g[(size_t)a].push_back((int)e.size());
        e.push_back({b, c});
        g[(size_t)b].push_back((int)e.size());
        e.push_back({a, c});
    }
    bool bfs(int s, int t) {
        std::fill(level.begin(), level.end(), -1);
        std::vector<int> q{s};
        level[(size_t)s] = 0;
        for (size_t i = 0; i < q.size(); i++)
            for (int k : g[(size_t)q[i]])
                if (e[(size_t)k].cap > 1e-12 && level[(size_t)e[(size_t)k].to] < 0) {
                    level[(size_t)e[(size_t)k].to] = level[(size_t)q[i]] + 1;
                    q.push_back(e[(size_t)k].to);
                }
        return level[(size_t)t] >= 0;
    }
    double dfs(int v, int t, double f) {
        if (v == t) return f;
        for (int &i = it[(size_t)v]; i < (int)g[(size_t)v].size(); i++) {
            E &x = e[(size_t)g[(size_t)v][(size_t)i]];
            if (x.cap <= 1e-12 || level[(size_t)x.to] != level[(size_t)v] + 1) continue;
            double d = dfs(x.to, t, std::min(f, x.cap));
            if (d > 0) {
                x.cap -= d;
                e[(size_t)g[(size_t)v][(size_t)i] ^ 1].cap += d;
                return d;
            }
        }
        return 0;
    }
    void run(int s, int t) {
        for (int round = 0; round < 1000 && bfs(s, t); round++) {
            std::fill(it.begin(), it.end(), 0);
            while (dfs(s, t, 1e30) > 0) {}
        }
    }
    std::vector<char> source_side(int s) {   // after run(): what's still reachable from s
        std::vector<char> in(g.size(), 0);
        std::vector<int> q{s};
        in[(size_t)s] = 1;
        for (size_t i = 0; i < q.size(); i++)
            for (int k : g[(size_t)q[i]])
                if (e[(size_t)k].cap > 1e-12 && !in[(size_t)e[(size_t)k].to]) {
                    in[(size_t)e[(size_t)k].to] = 1;
                    q.push_back(e[(size_t)k].to);
                }
        return in;
    }
};

struct UnionFind {
    std::vector<int> up;
    int add() { up.push_back((int)up.size()); return (int)up.size() - 1; }
    int find(int a) {
        while (up[(size_t)a] != a) a = up[(size_t)a] = up[(size_t)up[(size_t)a]];
        return a;
    }
};

}   // namespace

namespace {

// A plane's 2D basis: u, v with u x v = n (so counterclockwise in (u, v) is counterclockwise around n).
void basis(const V3 &n, V3 &u, V3 &v) {
    int ax = 0;
    for (int k = 1; k < 3; k++)
        if (std::fabs(n[k]) > std::fabs(n[ax])) ax = k;
    V3 up = ax == 2 ? V3{1, 0, 0} : V3{0, 0, 1};
    v = up - n * dot(up, n);
    v = v * (1.0 / len(v));
    u = cross(v, n);
}

// The convex hull of points on a plane (counterclockwise around its normal).
Poly hull_on_plane(const std::vector<V3> &pts, const Plane &pl) {
    V3 u, v;
    basis(pl.n, u, v);
    V3 o = pl.n * pl.d;
    std::vector<std::pair<double, double>> q;
    for (auto &p : pts) q.push_back({dot(p - o, u), dot(p - o, v)});
    std::sort(q.begin(), q.end());
    q.erase(std::unique(q.begin(), q.end(), [](auto &a, auto &b) {
                return std::fabs(a.first - b.first) < 1e-7 && std::fabs(a.second - b.second) < 1e-7;
            }), q.end());
    if (q.size() < 3) return {};
    auto turn = [](std::pair<double, double> a, std::pair<double, double> b, std::pair<double, double> c) {
        return (b.first - a.first) * (c.second - a.second) - (b.second - a.second) * (c.first - a.first);
    };
    std::vector<std::pair<double, double>> h(2 * q.size());
    size_t k = 0;
    for (size_t i = 0; i < q.size(); i++) {
        while (k >= 2 && turn(h[k - 2], h[k - 1], q[i]) <= 1e-12) k--;
        h[k++] = q[i];
    }
    for (size_t i = q.size() - 1, t = k + 1; i-- > 0;) {
        while (k >= t && turn(h[k - 2], h[k - 1], q[i]) <= 1e-12) k--;
        h[k++] = q[i];
    }
    h.resize(k - 1);
    Poly out;
    for (auto &[x, y] : h) out.push_back(o + u * x + v * y);
    return out.size() >= 3 ? out : Poly();
}

}   // namespace

void cluster_portals(const Leaves &L, const std::vector<int> &cl, std::vector<ClusterPortal> &out, const std::vector<V3> *planes_n,
                     const std::vector<double> *planes_d) {
    out.clear();
    // The leaf portals between clusters, by cluster pair, plane and side: Halo's portal has the "front" cluster
    // behind its plane.
    std::map<std::tuple<int, int, int>, std::vector<const LeafPortal *>> groups;
    for (auto &p : L.portals) {
        if (p.front < 0 || p.back < 0) continue;
        int f = cl[(size_t)p.front], b = cl[(size_t)p.back];
        if (f == b || f < 0 || b < 0) continue;
        groups[{b, f, p.plane}].push_back(&p);   // (back leaf's cluster is behind the plane)
    }
    for (auto &[key, list] : groups) {
        auto [front, back, plane] = key;
        // Coplanar pieces merge while their hull is about their own area (not across walls between them).
        std::vector<Poly> polys;
        std::vector<double> areas;
        for (auto *p : list) { polys.push_back(p->points); areas.push_back(area(p->points)); }
        Plane pl;
        V3 nrm = cross(polys[0][1] - polys[0][0], polys[0][2] - polys[0][0]);
        pl.n = nrm * (1 / len(nrm));
        pl.d = dot(pl.n, polys[0][0]);
        if (planes_n && planes_d && plane >= 0 && plane < (int)planes_n->size()) { pl.n = (*planes_n)[(size_t)plane]; pl.d = (*planes_d)[(size_t)plane]; }
        for (bool merged = true; merged && polys.size() > 1;) {
            merged = false;
            for (size_t i = 0; i < polys.size() && !merged; i++)
                for (size_t j = i + 1; j < polys.size() && !merged; j++) {
                    std::vector<V3> pts = polys[i];
                    pts.insert(pts.end(), polys[j].begin(), polys[j].end());
                    Poly h = hull_on_plane(pts, pl);
                    if (h.empty()) continue;
                    double ha = area(h);
                    if (ha > (areas[i] + areas[j]) * 1.15 + 1e-4) continue;
                    polys[i] = h;
                    areas[i] = ha;
                    polys.erase(polys.begin() + (long)j);
                    areas.erase(areas.begin() + (long)j);
                    merged = true;
                }
        }
        for (size_t i = 0; i < polys.size(); i++) {
            if (areas[i] < 1e-6) continue;
            ClusterPortal c;
            c.front = front;
            c.back = back;
            c.plane = plane;
            c.points = polys[i];
            if (c.points.size() > 128) c.points = hull_on_plane(c.points, pl);   // (at most 128 corners)
            out.push_back(std::move(c));
        }
    }
}

bool plan(const fs::path &bsp_file, const Options &o, Leaves &L, std::vector<int> &cluster_of_leaf, std::string *report) {
    tagfile::Tag t;
    if (!t.load(bsp_file)) {
        if (report) *report = "couldn't be read";
        return false;
    }
    Bsp b;
    if (!load_bsp(t.root(), b, report)) return false;
    L = Leaves();
    L.count = b.leaves;
    tagfile::Block sl = t.root().block("leaves");
    L.cluster.resize((size_t)L.count);
    for (int i = 0; i < L.count; i++) L.cluster[(size_t)i] = (int)sl[(size_t)i].integer("cluster");
    L.lo = b.lo;
    L.hi = b.hi;
    portalize(b, L.portals);

    // 1. The open space on a grid: the box around the leaves' portals (open space and its walls).
    V3 lo{1e30, 1e30, 1e30}, hi{-1e30, -1e30, -1e30};
    for (auto &p : L.portals)
        for (auto &x : p.points)
            for (int k = 0; k < 3; k++) { lo[k] = std::min(lo[k], x[k]); hi[k] = std::max(hi[k], x[k]); }
    for (int k = 0; k < 3; k++) { lo[k] = std::max(lo[k], b.lo[k]); hi[k] = std::min(hi[k], b.hi[k]); }
    if (!(lo[0] < hi[0] && lo[1] < hi[1] && lo[2] < hi[2])) {
        if (report) *report = "has no open space";
        return false;
    }
    double volume = (hi[0] - lo[0]) * (hi[1] - lo[1]) * (hi[2] - lo[2]);
    double h = std::max(o.min_cell, std::cbrt(volume / o.max_cells));
    if (h > o.max_cell && o.area.set) {
        // Too big for a fine enough grid: only where players play (a backdrop's open space far around it needs no
        // rooms; its leaves go with the nearest room).
        for (size_t k = 0; k < 3; k++) { lo[k] = std::max(lo[k], o.area.lo[k] - 5); hi[k] = std::min(hi[k], o.area.hi[k] + 5); }
        if (!(lo[0] < hi[0] && lo[1] < hi[1] && lo[2] < hi[2])) {
            if (report) *report = "has no open space where players play";
            return false;
        }
        volume = (hi[0] - lo[0]) * (hi[1] - lo[1]) * (hi[2] - lo[2]);
        h = std::max(o.min_cell, std::cbrt(volume / o.max_cells));
    }
    if (h > o.max_cell) {   // (a doorway would be a cell or two)
        if (report) *report = "is too big for its rooms to be found";
        return false;
    }
    hidden_openings(b, t.root(), o.see_through, L.portals);
    int n[3];
    for (int k = 0; k < 3; k++) n[k] = std::max(1, (int)std::ceil((hi[k] - lo[k]) / h));
    size_t cells = (size_t)n[0] * n[1] * n[2];
    auto at = [&](int x, int y, int z) { return ((size_t)z * n[1] + y) * n[0] + x; };
    std::vector<int> leaf(cells);
    for (int z = 0; z < n[2]; z++)
        for (int y = 0; y < n[1]; y++)
            for (int x = 0; x < n[0]; x++)
                leaf[at(x, y, z)] = b.leaf_at({lo[0] + (x + 0.5) * h, lo[1] + (y + 0.5) * h, lo[2] + (z + 0.5) * h});

    // 2. How far each open cell is from the nearest wall (cells; beyond the grid counts as wall).
    std::vector<float> dist(cells);
    for (size_t i = 0; i < cells; i++) dist[i] = leaf[i] < 0 ? 0.0f : 1e30f;
    {
        int m = std::max({n[0], n[1], n[2]}) + 2;
        std::vector<float> f((size_t)m), d((size_t)m), z;
        std::vector<int> v;
        for (int axis = 0; axis < 3; axis++) {
            int a1 = (axis + 1) % 3, a2 = (axis + 2) % 3, len_ = n[axis];
            for (int i = 0; i < n[a1]; i++)
                for (int j = 0; j < n[a2]; j++) {
                    auto idx = [&](int q) {
                        int c[3];
                        c[axis] = q;
                        c[a1] = i;
                        c[a2] = j;
                        return at(c[0], c[1], c[2]);
                    };
                    // with a wall just outside each end
                    f[0] = 0;
                    for (int q = 0; q < len_; q++) f[(size_t)q + 1] = dist[idx(q)];
                    f[(size_t)len_ + 1] = 0;
                    edt_line(f.data(), len_ + 2, d.data(), v, z);
                    for (int q = 0; q < len_; q++) dist[idx(q)] = d[(size_t)q + 1];
                }
        }
    }
    for (auto &x : dist) x = std::sqrt(x);

    // 3. Rooms: basins of that distance, around its peaks (the widest spots), flooded from the widest down. Where
    // two basins meet, they're one room unless the opening is at most `ratio` of the narrower one's peak.
    std::vector<int> order;
    order.reserve(cells);
    for (size_t i = 0; i < cells; i++)
        if (leaf[i] >= 0) order.push_back((int)i);
    std::sort(order.begin(), order.end(), [&](int a, int c) { return dist[(size_t)a] > dist[(size_t)c]; });
    std::vector<int> label(cells, -1);
    UnionFind uf;
    std::vector<float> peak;
    for (int c : order) {
        int z = c / (n[0] * n[1]), y = (c / n[0]) % n[1], x = c % n[0];
        int roots[6], nr = 0;
        auto look = [&](int xx, int yy, int zz) {
            if (xx < 0 || yy < 0 || zz < 0 || xx >= n[0] || yy >= n[1] || zz >= n[2]) return;
            int l = label[at(xx, yy, zz)];
            if (l < 0) return;
            l = uf.find(l);
            for (int k = 0; k < nr; k++)
                if (roots[k] == l) return;
            roots[nr++] = l;
        };
        look(x - 1, y, z); look(x + 1, y, z); look(x, y - 1, z); look(x, y + 1, z); look(x, y, z - 1); look(x, y, z + 1);
        if (nr == 0) {
            label[(size_t)c] = uf.add();
            peak.push_back(dist[(size_t)c]);
            continue;
        }
        int best = roots[0];
        for (int k = 1; k < nr; k++)
            if (peak[(size_t)roots[k]] > peak[(size_t)best]) best = roots[k];
        label[(size_t)c] = best;
        float s = dist[(size_t)c];
        for (int k = 0; k < nr; k++) {
            int a = uf.find(best), q = uf.find(roots[k]);
            if (a == q) continue;
            float ref = o.use_max ? std::max(peak[(size_t)a], peak[(size_t)q]) : std::min(peak[(size_t)a], peak[(size_t)q]);
            if (s > o.ratio * ref) {   // not a narrow opening: one room
                uf.up[(size_t)q] = a;
                peak[(size_t)a] = std::max(peak[(size_t)a], peak[(size_t)q]);
            }
        }
    }

    // 4. Each leaf goes to the room most of its cells are in; leaves too small for a cell, to the neighbour they
    // share the most opening with.
    std::vector<std::vector<std::pair<int, int>>> votes((size_t)L.count);
    for (size_t i = 0; i < cells; i++) {
        if (leaf[i] < 0) continue;
        int r = uf.find(label[i]);
        auto &v = votes[(size_t)leaf[i]];
        bool found = false;
        for (auto &[room, k] : v)
            if (room == r) { k++; found = true; break; }
        if (!found) v.push_back({r, 1});
    }
    std::vector<int> room((size_t)L.count, -1);
    std::vector<double> room_cells(peak.size(), 0);
    for (int i = 0; i < L.count; i++) {
        int best = -1, most = 0;
        for (auto &[r, k] : votes[(size_t)i]) {
            room_cells[(size_t)r] += k;
            if (k > most) { most = k; best = r; }
        }
        room[(size_t)i] = best;
    }
    std::vector<std::vector<std::pair<int, double>>> nb((size_t)L.count);   // leaf neighbours and shared area
    for (auto &p : L.portals)
        if (p.front >= 0 && p.back >= 0 && p.front != p.back) {
            double a = area(p.points);
            nb[(size_t)p.front].push_back({p.back, a});
            nb[(size_t)p.back].push_back({p.front, a});
        }
    for (bool changed = true; changed;) {
        changed = false;
        for (int i = 0; i < L.count; i++) {
            if (room[(size_t)i] >= 0) continue;
            int best = -1;
            double most = -1;
            for (auto &[j, a] : nb[(size_t)i])
                if (room[(size_t)j] >= 0 && a > most && (!o.keep_clusters || L.cluster[(size_t)j] == L.cluster[(size_t)i])) {
                    most = a;
                    best = room[(size_t)j];
                }
            if (best >= 0) { room[(size_t)i] = best; changed = true; }
        }
    }

    // 4b. Where two rooms meet, the boundary goes onto one plane if it can: a doorway's opening is usually on one of
    // the BSP's planes (the wall's), so the leaves near the boundary split cleanly along it, and one flat portal
    // covers the opening. Each plane the openings near the boundary are on is tried: cut along it (near the
    // boundary only), does it part the rooms? The one with the smallest opening wins. Else the boundary stays.
    std::vector<std::vector<std::pair<int, int>>> edges((size_t)L.count);   // leaf -> (neighbour, leaf portal)
    for (size_t k = 0; k < L.portals.size(); k++) {
        const LeafPortal &p = L.portals[k];
        if (p.front < 0 || p.back < 0 || p.front == p.back) continue;
        edges[(size_t)p.front].push_back({p.back, (int)k});
        edges[(size_t)p.back].push_back({p.front, (int)k});
    }
    int planar = 0, ragged_left = 0, two_planes = 0;
    if (o.refine) {
        auto started = std::chrono::steady_clock::now();
        int rooms_n = 0;
        for (int r : room) rooms_n = std::max(rooms_n, r + 1);
        std::vector<std::vector<int>> members((size_t)rooms_n);   // each room's leaves
        for (int i = 0; i < L.count; i++)
            if (room[(size_t)i] >= 0) members[(size_t)room[(size_t)i]].push_back(i);
        std::vector<int> best_mark((size_t)L.count, -1);
        std::map<std::pair<int, int>, char> pairs;
        for (int i = 0; i < L.count; i++)
            for (auto &[j, k] : edges[(size_t)i])
                if (room[(size_t)i] != room[(size_t)j] && (!o.keep_clusters || L.cluster[(size_t)i] == L.cluster[(size_t)j]))
                    pairs[{std::min(room[(size_t)i], room[(size_t)j]), std::max(room[(size_t)i], room[(size_t)j])}] = 1;
        const int reach = o.reach;   // how many leaves from the boundary the cut may be
        std::vector<int> hops((size_t)L.count), mark((size_t)L.count, -1);
        int stamp = 0;
        for (auto &[pr, _] : pairs) {
            // (a level with very many rooms: after a while the rest of the boundaries stay as they are)
            if (std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count() > o.refine_seconds) break;
            int A = pr.first, B = pr.second;
            auto in = [&](int i) {
                return (room[(size_t)i] == A || room[(size_t)i] == B);
            };
            std::vector<int> both = members[(size_t)A];
            both.insert(both.end(), members[(size_t)B].begin(), members[(size_t)B].end());
            // Steps from the boundary (within each room).
            for (int i : both) hops[(size_t)i] = -1;
            std::vector<int> q;
            for (int i : both) {
                for (auto &[j, k] : edges[(size_t)i])
                    if (in(j) && room[(size_t)j] != room[(size_t)i] && (!o.keep_clusters || L.cluster[(size_t)i] == L.cluster[(size_t)j])) {
                        hops[(size_t)i] = 0;
                        q.push_back(i);
                        break;
                    }
            }
            if (q.empty()) continue;
            for (size_t h2 = 0; h2 < q.size(); h2++)
                for (auto &[j, k] : edges[(size_t)q[h2]])
                    if (in(j) && hops[(size_t)j] < 0 && room[(size_t)j] == room[(size_t)q[h2]]) {
                        hops[(size_t)j] = hops[(size_t)q[h2]] + 1;
                        q.push_back(j);
                    }
            // The planes of the openings near the boundary, and each side's leaves away from it.
            std::map<int, double> planes_near;
            std::vector<int> core_a, core_b;
            int far_a = 0, far_b = 0;
            for (int i : q) (room[(size_t)i] == A ? far_a : far_b) = std::max(room[(size_t)i] == A ? far_a : far_b, hops[(size_t)i]);
            int ca = std::min(reach + 1, far_a), cb = std::min(reach + 1, far_b);
            for (int i : q) {
                if (room[(size_t)i] == A && hops[(size_t)i] >= ca) core_a.push_back(i);
                if (room[(size_t)i] == B && hops[(size_t)i] >= cb) core_b.push_back(i);
                if (hops[(size_t)i] > reach) continue;
                for (auto &[j, k] : edges[(size_t)i])
                    if (in(j) && hops[(size_t)j] >= 0 && hops[(size_t)j] <= reach) planes_near[L.portals[(size_t)k].plane] += 1;
            }
            if (core_a.empty() || core_b.empty()) continue;
            // (leaves of A and B not reached from the boundary keep their room)
            int best_plane = -1;
            double best_area = 1e30;
            int best_stamp = -1;
            // Try cutting along `cut` (one plane, or two): true when it parts the rooms; keeps the smallest.
            auto attempt = [&](int p1, int p2) {
                const int plane = p1;
                stamp++;
                std::vector<int> st = core_a;
                for (int i : st) mark[(size_t)i] = stamp;
                bool reached_b = false;
                for (size_t h2 = 0; h2 < st.size() && !reached_b; h2++) {
                    int a = st[h2];
                    for (auto &[j, k] : edges[(size_t)a]) {
                        if (!in(j) || mark[(size_t)j] == stamp) continue;
                        if (o.keep_clusters && L.cluster[(size_t)j] != L.cluster[(size_t)a]) continue;
                        bool near = hops[(size_t)a] >= 0 && hops[(size_t)a] <= reach && hops[(size_t)j] >= 0 && hops[(size_t)j] <= reach;
                        if (near && (L.portals[(size_t)k].plane == plane || L.portals[(size_t)k].plane == p2)) continue;   // cut here
                        if (room[(size_t)j] == B && hops[(size_t)j] >= cb) { reached_b = true; break; }
                        mark[(size_t)j] = stamp;
                        st.push_back(j);
                    }
                }
                if (reached_b) return false;
                // It parts them: the opening's area (what crosses from A's side to the rest).
                double cut = 0;
                bool core_b_reached = false;
                for (int b2 : core_b) core_b_reached = core_b_reached || mark[(size_t)b2] == stamp;
                if (core_b_reached) return false;
                for (int a : st)
                    for (auto &[j, k] : edges[(size_t)a])
                        if (in(j) && mark[(size_t)j] != stamp) cut += area(L.portals[(size_t)k].points);
                if (cut < best_area) {
                    best_area = cut;
                    best_plane = plane;
                    best_stamp = stamp;
                    for (int a : st) best_mark[(size_t)a] = stamp;
                }
                return true;
            };
            for (auto &[plane, count] : planes_near) attempt(plane, -1);
            if (best_plane < 0 && planes_near.size() <= 80) {   // two planes (an opening across two of them)
                std::vector<int> pl;
                for (auto &[plane, count] : planes_near) pl.push_back(plane);
                for (size_t x = 0; x < pl.size(); x++)
                    for (size_t y = x + 1; y < pl.size(); y++) attempt(pl[x], pl[y]);
                if (best_plane >= 0) two_planes++;
            }
            if (best_plane < 0) { ragged_left++; continue; }
            planar++;
            for (int i : q) room[(size_t)i] = best_mark[(size_t)i] == best_stamp ? A : B;
            members[(size_t)A].clear();
            members[(size_t)B].clear();
            for (int i : both) members[(size_t)room[(size_t)i]].push_back(i);
        }
    }

    // Leaves with no open neighbours (closed off: the camera can't be in them) go with the nearest leaf that has.
    {
        std::vector<V3> mid((size_t)L.count, V3{0, 0, 0});
        std::vector<int> pts((size_t)L.count, 0);
        for (auto &p : L.portals)
            for (int leaf_ : {p.front, p.back})
                if (leaf_ >= 0)
                    for (auto &x : p.points) { mid[(size_t)leaf_] = mid[(size_t)leaf_] + x; pts[(size_t)leaf_]++; }
        std::vector<int> open_leaves;
        for (int i = 0; i < L.count; i++) {
            if (pts[(size_t)i]) mid[(size_t)i] = mid[(size_t)i] * (1.0 / pts[(size_t)i]);
            if (!nb[(size_t)i].empty() && room[(size_t)i] >= 0) open_leaves.push_back(i);
        }
        for (int i = 0; i < L.count; i++) {
            if (!nb[(size_t)i].empty() && room[(size_t)i] >= 0) continue;
            int best = -1;
            double bd = 1e30;
            for (int j : open_leaves) {
                if (o.keep_clusters && L.cluster[(size_t)j] != L.cluster[(size_t)i]) continue;
                V3 d = mid[(size_t)j] - mid[(size_t)i];
                if (dot(d, d) < bd) { bd = dot(d, d); best = j; }
            }
            if (best >= 0) { room[(size_t)i] = room[(size_t)best]; nb[(size_t)i].push_back({best, 0.0}); nb[(size_t)best].push_back({i, 0.0}); }
            else if (room[(size_t)i] < 0) room[(size_t)i] = 0;
        }
    }

    // 5. Clusters: connected leaves of one room (and one of the map's own clusters, when keeping them).
    std::vector<int> cl((size_t)L.count, -1);
    int clusters = 0;
    for (int i = 0; i < L.count; i++) {
        if (cl[(size_t)i] >= 0) continue;
        int id = clusters++;
        std::vector<int> stack{i};
        cl[(size_t)i] = id;
        while (!stack.empty()) {
            int a = stack.back();
            stack.pop_back();
            for (auto &[j, ar] : nb[(size_t)a]) {
                if (cl[(size_t)j] >= 0 || room[(size_t)j] != room[(size_t)a]) continue;
                if (o.keep_clusters && L.cluster[(size_t)j] != L.cluster[(size_t)a]) continue;
                cl[(size_t)j] = id;
                stack.push_back(j);
            }
        }
    }
    // Small ones join the neighbour they share the most opening with.
    double cell_volume = h * h * h, min_room = o.min_room > 0 ? o.min_room : 4.0;
    for (int pass = 0; pass < 64; pass++) {
        std::vector<double> vol((size_t)clusters, 0);
        for (int i = 0; i < L.count; i++)
            for (auto &[r, k] : votes[(size_t)i]) vol[(size_t)cl[(size_t)i]] += k * cell_volume;
        std::vector<std::map<int, double>> shared((size_t)clusters);
        for (int i = 0; i < L.count; i++)
            for (auto &[j, a] : nb[(size_t)i])
                if (cl[(size_t)j] != cl[(size_t)i] && (!o.keep_clusters || L.cluster[(size_t)i] == L.cluster[(size_t)j]))
                    shared[(size_t)cl[(size_t)i]][cl[(size_t)j]] += a;
        int merged = 0;
        std::vector<int> to((size_t)clusters);
        for (int c = 0; c < clusters; c++) to[(size_t)c] = c;
        std::vector<int> by_size((size_t)clusters);
        for (int c = 0; c < clusters; c++) by_size[(size_t)c] = c;
        std::sort(by_size.begin(), by_size.end(), [&](int a, int c) { return vol[(size_t)a] < vol[(size_t)c]; });
        std::vector<char> touched((size_t)clusters, 0);
        for (int c : by_size) {
            if (vol[(size_t)c] >= min_room || touched[(size_t)c]) continue;
            int best = -1;
            double most = 0;
            for (auto &[d, a] : shared[(size_t)c])
                if (a > most && !touched[(size_t)d]) { most = a; best = d; }
            if (best < 0) continue;
            to[(size_t)c] = best;
            touched[(size_t)c] = touched[(size_t)best] = 1;
            merged++;
        }
        if (!merged) break;
        std::vector<int> renum((size_t)clusters, -1);
        int k = 0;
        for (int c = 0; c < clusters; c++)
            if (to[(size_t)c] == c) renum[(size_t)c] = k++;
        for (int i = 0; i < L.count; i++) cl[(size_t)i] = renum[(size_t)to[(size_t)cl[(size_t)i]]];
        clusters = k;
    }
    // 6. Openings that take many portals to cover (a ragged boundary through open space, not a doorway's flat
    // opening) aren't worth it: those clusters join. Then the engine's limits: 512 portals in all, 128 per cluster,
    // and 128 clusters drawn at once (more clusters than that in all could leave some of the level undrawn).
    int ragged = 0, limited = 0;
    for (int round = 0; round < 1000; round++) {
        std::vector<ClusterPortal> ps;
        cluster_portals(L, cl, ps);
        std::map<std::pair<int, int>, int> pieces;
        std::vector<int> per((size_t)clusters, 0);
        for (auto &p : ps) {
            pieces[{std::min(p.front, p.back), std::max(p.front, p.back)}]++;
            per[(size_t)p.front]++;
            per[(size_t)p.back]++;
        }
        // (both within one of the map's own clusters: each cluster here is within one, so its first leaf's says)
        std::vector<int> own((size_t)clusters, -1);
        for (int i = 0; i < L.count; i++)
            if (cl[(size_t)i] >= 0 && own[(size_t)cl[(size_t)i]] < 0) own[(size_t)cl[(size_t)i]] = L.cluster[(size_t)i];
        auto mergeable = [&](int a, int c) { return !o.keep_clusters || own[(size_t)a] == own[(size_t)c]; };
        std::vector<int> to((size_t)clusters);
        for (int c = 0; c < clusters; c++) to[(size_t)c] = c;
        std::function<int(int)> root = [&](int c) { return to[(size_t)c] == c ? c : to[(size_t)c] = root(to[(size_t)c]); };
        int merged = 0;
        for (auto &[k, n] : pieces)
            if (n > o.max_pieces && root(k.first) != root(k.second) && mergeable(k.first, k.second)) {
                to[(size_t)root(k.second)] = root(k.first);
                merged++;
                ragged++;
            }
        if (!merged) {
            int most = 0;
            for (int c = 0; c < clusters; c++) most = std::max(most, per[(size_t)c]);
            if (ps.size() <= 480 && most <= 120 && clusters <= 120) break;
            // Over a limit: the two clusters with the most portals between them join.
            std::pair<int, int> best{-1, -1};
            int bn = 0;
            for (auto &[k, n] : pieces)
                if (n > bn && mergeable(k.first, k.second)) { bn = n; best = k; }
            if (best.first < 0) break;
            to[(size_t)best.second] = best.first;
            merged++;
            limited++;
        }
        std::vector<int> renum((size_t)clusters, -1);
        int k = 0;
        for (int c = 0; c < clusters; c++)
            if (root(c) == c) renum[(size_t)c] = k++;
        for (int i = 0; i < L.count; i++) cl[(size_t)i] = renum[(size_t)root(cl[(size_t)i])];
        clusters = k;
    }
    cluster_of_leaf = cl;
    if (report) {
        char buf[256];
        snprintf(buf, sizeof buf, "grid %dx%dx%d (%.2f units), %zu rooms before merging, %d clusters (%d openings cut flat, %d "
                 "of them on two planes, %d not; %d joins for ragged openings, %d for limits)", n[0], n[1], n[2], h, peak.size(), clusters,
                 planar, two_planes, ragged_left, ragged, limited);
        *report = buf;
    }
    return true;
}


namespace {

// The level's triangles (structure surfaces), from the lightmaps' vertex buffers.
// (`not_senv`: each triangle's shader isn't an opaque environment shader: H1U always draws those facing away)
bool load_triangles(const tagfile::Elem &r, std::vector<std::array<V3, 3>> &tri, std::vector<char> *not_senv) {
    tagfile::Block surfaces = r.block("surfaces"), lightmaps = r.block("lightmaps");
    tri.assign(surfaces.size(), {V3{0, 0, 0}, V3{0, 0, 0}, V3{0, 0, 0}});
    if (not_senv) not_senv->assign(surfaces.size(), 0);
    bool any = false;
    for (size_t l = 0; l < lightmaps.size(); l++) {
        tagfile::Block mats = lightmaps[l].block("materials");
        for (size_t m = 0; m < mats.size(); m++) {
            size_t count = (size_t)mats[m].integer("rendered vertices count");
            std::string data = mats[m].data("uncompressed vertices");
            size_t stride = 56;
            if (data.size() < count * stride) { data = mats[m].data("compressed vertices"); stride = 32; }
            if (data.size() < count * stride) continue;
            auto pos = [&](size_t i) {
                float f[3];
                memcpy(f, data.data() + i * stride, 12);   // (little endian, as the GPU reads it)
                return V3{f[0], f[1], f[2]};
            };
            long long first = mats[m].integer("surfaces"), n = mats[m].integer("surface count");
            std::string group;
            if (not_senv) mats[m].ref("shader", &group);
            for (long long sfc = first; sfc < first + n && sfc >= 0 && sfc < (long long)surfaces.size(); sfc++) {
                size_t a = (size_t)surfaces[(size_t)sfc].integer("vertex0 index"), b = (size_t)surfaces[(size_t)sfc].integer("vertex1 index"),
                       c = (size_t)surfaces[(size_t)sfc].integer("vertex2 index");
                if (a >= count || b >= count || c >= count) continue;
                tri[(size_t)sfc] = {pos(a), pos(b), pos(c)};
                if (not_senv) (*not_senv)[(size_t)sfc] = group != "senv";
                any = true;
            }
        }
    }
    return any;
}

// Openings the collision BSP closes but the eye sees through: a seam of solid thinner than a hair between two
// pieces of the level, an invisible wall (collision only), glass, a grate. From each leaf's wall faces, probes go
// straight into the solid; one that comes out into another leaf within kSeeDepth with no solid-looking level triangle
// on the way is an opening, and the face becomes a portal between the two leaves as well. (A face bigger than its
// opening only means a bigger portal: more drawn, never less.)
const double kSeeDepth = 0.5;   // world units (5 feet)

// The leaves a segment passes through, near to far: `visit(leaf or kSolid, t where it enters)` (true: stop).
bool trace(const Bsp &b, int id, const V3 &a, const V3 &c, double ta, double tc, const std::function<bool(int, double)> &visit, int depth = 0) {
    if (id == kSolid || is_leaf(id) || depth > 4096) return visit(id == kSolid ? kSolid : leaf_of(id), ta);
    if (id < 0) return visit(kSolid, ta);
    const Bsp::Node &n = b.nodes[(size_t)id];
    const Plane &pl = b.planes[(size_t)n.plane];
    double da = dot(pl.n, a) - pl.d, dc = dot(pl.n, c) - pl.d;
    if (da >= 0 && dc >= 0) return trace(b, n.front, a, c, ta, tc, visit, depth + 1);
    if (da < 0 && dc < 0) return trace(b, n.back, a, c, ta, tc, visit, depth + 1);
    double t = da / (da - dc);
    V3 m = a + (c - a) * t;
    double tm = ta + (tc - ta) * t;
    int near = da >= 0 ? n.front : n.back, far = da >= 0 ? n.back : n.front;
    if (trace(b, near, a, m, ta, tm, visit, depth + 1)) return true;
    return trace(b, far, m, c, tm, tc, visit, depth + 1);
}

// Each level triangle: can it be seen through (its shader)?
std::vector<char> see_through_triangles(const tagfile::Elem &r, size_t count, const SeeThrough &see_through) {
    std::vector<char> st(count, 0);
    tagfile::Block lightmaps = r.block("lightmaps");
    std::map<std::pair<std::string, std::string>, bool> known;
    for (size_t l = 0; l < lightmaps.size(); l++) {
        tagfile::Block mats = lightmaps[l].block("materials");
        for (size_t m = 0; m < mats.size(); m++) {
            std::string group, shader = mats[m].ref("shader", &group);
            auto key = std::make_pair(shader, group);
            auto it = known.find(key);
            if (it == known.end())
                it = known.emplace(key, see_through ? see_through(shader, group) : group != "senv" && group != "soso").first;
            if (!it->second) continue;
            long long first = mats[m].integer("surfaces"), n = mats[m].integer("surface count");
            for (long long sfc = first; sfc < first + n && sfc >= 0 && sfc < (long long)count; sfc++) st[(size_t)sfc] = 1;
        }
    }
    return st;
}

// Does the segment a-c cross the triangle?
bool crosses(const V3 &a, const V3 &c, const std::array<V3, 3> &t) {
    V3 d = c - a, e1 = t[1] - t[0], e2 = t[2] - t[0];
    V3 p = cross(d, e2);
    double det = dot(e1, p);
    if (std::fabs(det) < 1e-12) return false;
    double inv = 1 / det;
    V3 s = a - t[0];
    double u = dot(s, p) * inv;
    if (u < 0 || u > 1) return false;
    V3 q = cross(s, e1);
    double v = dot(d, q) * inv;
    if (v < 0 || u + v > 1) return false;
    double k = dot(e2, q) * inv;
    return k >= 0 && k <= 1;
}

void hidden_openings(const Bsp &b, const tagfile::Elem &r, const SeeThrough &see_through, std::vector<LeafPortal> &portals) {
    std::vector<std::array<V3, 3>> tri;
    if (!load_triangles(r, tri)) return;
    std::vector<char> clear = see_through_triangles(r, tri.size(), see_through);
    // The solid-looking triangles in a tree of boxes (each box around its triangles; four triangles a leaf).
    struct Box { V3 lo, hi; int first = 0, count = 0, left = -1, right = -1; };
    std::vector<int> order;
    std::vector<V3> lo_of, hi_of;
    for (size_t i = 0; i < tri.size(); i++) {
        if (clear[i]) continue;
        V3 lo = tri[i][0], hi = tri[i][0];
        for (auto &p : tri[i])
            for (size_t k = 0; k < 3; k++) { lo[k] = std::min(lo[k], p[k]); hi[k] = std::max(hi[k], p[k]); }
        order.push_back((int)i);
        lo_of.push_back(lo);
        hi_of.push_back(hi);
    }
    std::vector<int> slot(tri.size(), -1);
    for (size_t k = 0; k < order.size(); k++) slot[(size_t)order[k]] = (int)k;
    std::vector<Box> boxes;
    std::function<int(int, int)> build = [&](int first, int count) {
        Box bx;
        bx.lo = {1e30, 1e30, 1e30};
        bx.hi = {-1e30, -1e30, -1e30};
        for (int k = first; k < first + count; k++) {
            int j = slot[(size_t)order[(size_t)k]];
            for (size_t a = 0; a < 3; a++) { bx.lo[a] = std::min(bx.lo[a], lo_of[(size_t)j][a]); bx.hi[a] = std::max(bx.hi[a], hi_of[(size_t)j][a]); }
        }
        bx.first = first;
        bx.count = count;
        int id = (int)boxes.size();
        boxes.push_back(bx);
        if (count <= 4) return id;
        size_t ax = 0;
        for (size_t a = 1; a < 3; a++)
            if (bx.hi[a] - bx.lo[a] > bx.hi[ax] - bx.lo[ax]) ax = a;
        auto mid = [&](int t) { int j = slot[(size_t)t]; return lo_of[(size_t)j][ax] + hi_of[(size_t)j][ax]; };
        int half = count / 2;
        std::nth_element(order.begin() + first, order.begin() + first + half, order.begin() + first + count,
                         [&](int x, int y) { return mid(x) < mid(y); });
        int l = build(first, half), r2 = build(first + half, count - half);
        boxes[(size_t)id].left = l;
        boxes[(size_t)id].right = r2;
        return id;
    };
    if (!order.empty()) build(0, (int)order.size());
    auto blocked = [&](const V3 &a, const V3 &c) {
        if (boxes.empty()) return false;
        V3 d = c - a;
        std::vector<int> todo{0};
        while (!todo.empty()) {
            const Box &bx = boxes[(size_t)todo.back()];
            todo.pop_back();
            double t0 = 0, t1 = 1;
            bool hit = true;
            for (size_t k = 0; k < 3 && hit; k++) {
                if (std::fabs(d[k]) < 1e-12) {
                    if (a[k] < bx.lo[k] - 1e-6 || a[k] > bx.hi[k] + 1e-6) hit = false;
                    continue;
                }
                double u = (bx.lo[k] - 1e-6 - a[k]) / d[k], v = (bx.hi[k] + 1e-6 - a[k]) / d[k];
                if (u > v) std::swap(u, v);
                t0 = std::max(t0, u);
                t1 = std::min(t1, v);
                if (t0 > t1) hit = false;
            }
            if (!hit) continue;
            if (bx.left < 0) {
                for (int k = bx.first; k < bx.first + bx.count; k++)
                    if (crosses(a, c, tri[(size_t)order[(size_t)k]])) return true;
                continue;
            }
            todo.push_back(bx.left);
            todo.push_back(bx.right);
        }
        return false;
    };
    std::vector<LeafPortal> found;
    size_t n = portals.size();
    for (size_t k = 0; k < n; k++) {
        const LeafPortal &lp = portals[k];
        if ((lp.front >= 0) == (lp.back >= 0) || lp.plane < 0 || lp.points.size() < 3) continue;   // a wall face only
        int leaf = lp.front >= 0 ? lp.front : lp.back;
        const Plane &pl = b.planes[(size_t)lp.plane];
        V3 into = lp.front >= 0 ? pl.n * -1.0 : pl.n;   // into the solid
        // Probe points: the face's middle and a grid over it (inset from its edges).
        V3 mid{0, 0, 0};
        for (auto &q : lp.points) mid = mid + q;
        mid = mid * (1.0 / lp.points.size());
        double a = area(lp.points);
        std::vector<V3> probes{mid};
        if (a > 0.01) {
            V3 u = lp.points[1] - lp.points[0];
            u = u * (1 / std::max(len(u), 1e-9));
            V3 v = cross(pl.n, u);
            double ulo = 1e30, uhi = -1e30, vlo = 1e30, vhi = -1e30;
            for (auto &q : lp.points) {
                ulo = std::min(ulo, dot(q - mid, u)); uhi = std::max(uhi, dot(q - mid, u));
                vlo = std::min(vlo, dot(q - mid, v)); vhi = std::max(vhi, dot(q - mid, v));
            }
            double step = std::max(0.1, std::sqrt(a / 16));
            for (double x = ulo + step / 2; x < uhi; x += step)
                for (double y = vlo + step / 2; y < vhi; y += step) {
                    V3 q = mid + u * x + v * y;
                    q = mid + (q - mid) * 0.97;   // (off the edges)
                    // inside the (convex) face?
                    bool in = true;
                    for (size_t i = 0; i < lp.points.size() && in; i++) {
                        const V3 &p0 = lp.points[i], &p1 = lp.points[(i + 1) % lp.points.size()];
                        double s1 = dot(cross(p1 - p0, q - p0), pl.n), s2 = dot(cross(p1 - p0, mid - p0), pl.n);
                        if ((s1 < 0) != (s2 < 0) && std::fabs(s1) > 1e-9) in = false;
                    }
                    if (in) probes.push_back(q);
                    if (probes.size() >= 24) break;
                }
        }
        std::vector<int> to;
        for (const V3 &s : probes) {
            V3 a0 = s + into * 0.001, c0 = s + into * kSeeDepth;
            bool solid = false;   // (passed through some)
            int other = -1;
            double at = 0;
            // (Open space right behind the face is another leaf the tree's numbers put next to this one: an opening
            // the portals between the leaves missed.)
            trace(b, 0, a0, c0, 0, 1, [&](int id, double t) {
                if (id == kSolid) { solid = true; return false; }
                if (id == leaf) return false;
                other = id;
                at = t;
                return true;
            });
            if (other < 0 || std::find(to.begin(), to.end(), other) != to.end()) continue;
            V3 e = a0 + (c0 - a0) * at;
            if (blocked(s - into * 0.02, e + into * 0.02)) continue;
            to.push_back(other);
        }
        for (int o : to) {
            LeafPortal x = lp;
            (x.front >= 0 ? x.back : x.front) = o;
            found.push_back(std::move(x));
        }
    }
    for (auto &x : found) portals.push_back(std::move(x));
}

using P2 = std::pair<double, double>;
using Hull = std::vector<P2>;

double signed_area(const Hull &h) {
    double a = 0;
    for (size_t i = 0; i < h.size(); i++) {
        const P2 &p = h[i], &q = h[(i + 1) % h.size()];
        a += p.first * q.second - q.first * p.second;
    }
    return a / 2;
}

// `subject` clipped by the convex, counterclockwise `clip`.
Hull clip_hull(Hull subject, const Hull &clip) {
    for (size_t i = 0; i < clip.size() && !subject.empty(); i++) {
        P2 a = clip[i], b = clip[(i + 1) % clip.size()];
        auto side = [&](const P2 &p) { return (b.first - a.first) * (p.second - a.second) - (b.second - a.second) * (p.first - a.first); };
        Hull out;
        for (size_t k = 0; k < subject.size(); k++) {
            const P2 &p = subject[k], &q = subject[(k + 1) % subject.size()];
            double sp = side(p), sq = side(q);
            if (sp >= 0) out.push_back(p);
            if ((sp >= 0) != (sq >= 0)) {
                double t = sp / (sp - sq);
                out.push_back({p.first + t * (q.first - p.first), p.second + t * (q.second - p.second)});
            }
        }
        subject = std::move(out);
        if (subject.size() < 3) subject.clear();
    }
    return subject;
}

struct View { V3 eye, right, up, fwd; int front = -1, kept = -1; };   // (when counted: drawn facing the camera; and those with the
                                                                    // facing-away ones H1U draws anyway, not an opaque environment shader's)

// The level's floors: triangles facing up (Halo winds a surface's corners clockwise seen from the front) with open
// space just above them; `cum`: their areas added up, for picking one at random by area.
void floor_triangles(const Bsp &b, const std::vector<std::array<V3, 3>> &tri, std::vector<int> &floors, std::vector<double> &cum,
                     const PlayArea &area = PlayArea()) {
    for (double facing : {-1.0, 1.0}) {   // (the other winding only if none face up: a level built some other way)
        floors.clear();
        cum.clear();
        double total = 0;
        for (size_t i = 0; i < tri.size(); i++) {
            V3 n = cross(tri[i][1] - tri[i][0], tri[i][2] - tri[i][0]);
            double a = len(n);
            if (a <= 1e-9 || facing * n[2] / a < 0.7) continue;
            V3 c = (tri[i][0] + tri[i][1] + tri[i][2]) * (1.0 / 3);
            if (area.set && (c[0] < area.lo[0] || c[0] > area.hi[0] || c[1] < area.lo[1] || c[1] > area.hi[1] || c[2] < area.lo[2] ||
                             c[2] > area.hi[2]))
                continue;
            if (area.killed(c + V3{0, 0, 0.3})) continue;   // (standing there kills you)
            if (b.leaf_at(c + V3{0, 0, 0.05}) < 0) continue;   // (solid above: not somewhere to stand)
            total += a;
            floors.push_back((int)i);
            cum.push_back(total);
        }
        if (!floors.empty()) return;
    }
}

// A cluster's surfaces in pieces (its subclusters) of up to `most` triangles near each other, halved across their
// longest side (height too) until they fit: the engine checks each piece's box against the view it has of the cluster
// (structure_visibility_traverse_subclusters), and a dynamic light takes the whole pieces its box touches.
struct Piece { V3 lo{}, hi{}; std::vector<int> s; };
const int kChunk = 16;   // (Options::chunk)
void pieces(std::vector<int> idx, const std::vector<std::array<V3, 3>> &tri, size_t most, std::vector<Piece> &out) {
    if (idx.empty()) return;
    Piece pc;
    pc.lo = {1e30, 1e30, 1e30};
    pc.hi = {-1e30, -1e30, -1e30};
    for (int sfc : idx)
        for (auto &p : tri[(size_t)sfc])
            for (int k = 0; k < 3; k++) { pc.lo[(size_t)k] = std::min(pc.lo[(size_t)k], p[(size_t)k]); pc.hi[(size_t)k] = std::max(pc.hi[(size_t)k], p[(size_t)k]); }
    if (idx.size() <= std::max<size_t>(1, most)) {
        pc.s = std::move(idx);
        out.push_back(std::move(pc));
        return;
    }
    int ax = 0;
    for (int k = 1; k < 3; k++)
        if (pc.hi[(size_t)k] - pc.lo[(size_t)k] > pc.hi[(size_t)ax] - pc.lo[(size_t)ax]) ax = k;
    auto mid = [&](int sfc) { return tri[(size_t)sfc][0][(size_t)ax] + tri[(size_t)sfc][1][(size_t)ax] + tri[(size_t)sfc][2][(size_t)ax]; };
    size_t h = idx.size() / 2;
    std::nth_element(idx.begin(), idx.begin() + (long)h, idx.end(), [&](int x, int y) { return mid(x) < mid(y); });
    pieces(std::vector<int>(idx.begin(), idx.begin() + (long)h), tri, most, out);
    pieces(std::vector<int>(idx.begin() + (long)h, idx.end()), tri, most, out);
}

// How the engine sees the level from one spot: from the camera's cluster on through the portals it can see, the
// view narrowed to each portal (structure_visibility_traverse_cluster), and of each reached cluster the pieces whose
// boxes are in that view (structure_visibility_traverse_subclusters). Returns the triangles drawn.
int drawn_from(const View &view, int start, const std::vector<std::vector<int>> &portals_of, const std::vector<ClusterPortal> &portals,
               const std::vector<std::vector<Piece>> &pieces_of, const std::vector<std::array<V3, 3>> &tri, std::vector<int> &stamp,
               int frame, const std::vector<std::vector<char>> *pvs = nullptr, const ViewShape *shape = nullptr, int *front = nullptr,
               int *kept = nullptr, const std::vector<char> *not_senv = nullptr) {
    const double tx = shape ? shape->tan_x : std::tan(35.0 * 3.14159265358979 / 180), ty = shape ? shape->tan_y : tx * 0.75;
    size_t nc = pieces_of.size();
    std::vector<char> on_path(nc, 0), seen(nc, 0);
    std::vector<std::array<double, 4>> rect(nc, {1e9, 1e9, -1e9, -1e9});
    int steps = 0;
    auto to_view = [&](const V3 &p) {
        V3 d = p - view.eye;
        return V3{dot(d, view.right), dot(d, view.up), dot(d, view.fwd)};
    };
    std::function<void(int, const Hull &)> visit = [&](int c, const Hull &h) {
        if (++steps > 20000) return;
        on_path[(size_t)c] = 1;
        seen[(size_t)c] = 1;
        for (auto &p : h) {
            rect[(size_t)c][0] = std::min(rect[(size_t)c][0], p.first);
            rect[(size_t)c][1] = std::min(rect[(size_t)c][1], p.second);
            rect[(size_t)c][2] = std::max(rect[(size_t)c][2], p.first);
            rect[(size_t)c][3] = std::max(rect[(size_t)c][3], p.second);
        }
        for (int pi : portals_of[(size_t)c]) {
            const ClusterPortal &pt = portals[(size_t)pi];
            int other = pt.front == c ? pt.back : pt.front;
            if (other < 0 || on_path[(size_t)other]) continue;
            if (pvs && !(*pvs)[(size_t)start][(size_t)other]) continue;   // (the visibility data says it can't be seen)
            // (its normal from all its corners: three of them can be in a line)
            V3 nrm{0, 0, 0}, mid{0, 0, 0};
            for (size_t i = 0; i < pt.points.size(); i++) {
                const V3 &p = pt.points[i], &q = pt.points[(i + 1) % pt.points.size()];
                nrm = nrm + V3{(p[1] - q[1]) * (p[2] + q[2]), (p[2] - q[2]) * (p[0] + q[0]), (p[0] - q[0]) * (p[1] + q[1])};
                mid = mid + p;
            }
            if (len(nrm) < 1e-12) continue;
            nrm = nrm * (1 / len(nrm));
            mid = mid * (1.0 / pt.points.size());
            double dist = dot(nrm, view.eye - mid);
            double facing = pt.front == c ? -dist : dist;   // (the front cluster is behind the plane)
            if (std::fabs(facing) < 0.1) { visit(other, h); continue; }
            if (facing < 0) continue;
            // The portal on screen: in view space, cut at the near plane, projected.
            Poly vp;
            for (auto &q : pt.points) vp.push_back(to_view(q));
            vp = clip(vp, Plane{{0, 0, 1}, 0.01}, true);
            if (vp.size() < 3) continue;
            Hull ph;
            for (auto &q : vp) ph.push_back({q[0] / q[2], q[1] / q[2]});
            if (signed_area(ph) < 0) std::reverse(ph.begin(), ph.end());
            Hull inter = clip_hull(ph, h);
            if (inter.size() >= 3 && std::fabs(signed_area(inter)) > 1e-9) visit(other, inter);
        }
        on_path[(size_t)c] = 0;
    };
    Hull screen{{-tx, -ty}, {tx, -ty}, {tx, ty}, {-tx, ty}};
    visit(start, screen);
    int count = 0;
    for (size_t c = 0; c < nc; c++) {
        if (!seen[c]) continue;
        auto &R = rect[c];
        double x0 = std::max(R[0], -tx), x1 = std::min(R[2], tx), y0 = std::max(R[1], -ty), y1 = std::min(R[3], ty);
        for (auto &pc : pieces_of[c]) {
            // Out of view when all of its box's corners are outside one side of the view (or behind the camera).
            bool out = false;
            V3 q[8];
            for (int k = 0; k < 8; k++)
                q[k] = to_view(V3{(k & 1) ? pc.hi[0] : pc.lo[0], (k & 2) ? pc.hi[1] : pc.lo[1], (k & 4) ? pc.hi[2] : pc.lo[2]});
            for (int side = 0; side < 5 && !out; side++) {
                bool all = true;
                for (int k = 0; k < 8 && all; k++) {
                    double f = side == 0 ? q[k][0] - x0 * q[k][2] : side == 1 ? x1 * q[k][2] - q[k][0] : side == 2 ? q[k][1] - y0 * q[k][2]
                             : side == 3 ? y1 * q[k][2] - q[k][1] : q[k][2] - 0.01;
                    if (f >= 0) all = false;
                }
                out = all;
            }
            if (out) continue;
            for (int sfc : pc.s)
                if (sfc >= 0 && sfc < (int)stamp.size() && stamp[(size_t)sfc] != frame) {
                    stamp[(size_t)sfc] = frame;
                    count++;
                    if (front) {   // (Halo winds a triangle's corners clockwise seen from its front)
                        const auto &T = tri[(size_t)sfc];
                        const bool facing = dot(cross(T[1] - T[0], T[2] - T[0]), view.eye - T[0]) < 0;
                        if (facing) ++*front;
                        if (kept && (facing || (not_senv && (size_t)sfc < not_senv->size() && (*not_senv)[(size_t)sfc]))) ++*kept;
                    }
                }
        }
    }
    return count;
}

}   // namespace

bool LevelTriangles::load(const fs::path &bsp) {
    centre.clear();
    radius.clear();
    tagfile::Tag t;
    std::vector<std::array<V3, 3>> tri;
    if (!t.load(bsp) || !load_triangles(t.root(), tri)) return false;
    for (auto &x : tri) {
        V3 c = (x[0] + x[1] + x[2]) * (1.0 / 3);
        centre.push_back(c);
        radius.push_back(std::max({len(x[0] - c), len(x[1] - c), len(x[2] - c)}));
    }
    return true;
}

int LevelTriangles::within(const V3 &p, double r) const {
    int n = 0;
    for (size_t i = 0; i < centre.size(); i++)
        if (len(centre[i] - p) - radius[i] <= r) n++;
    return n;
}

bool LevelChunks::load(const fs::path &bsp) {
    chunks.clear();
    if (!triangles.load(bsp)) return false;
    surface_count = (int)triangles.centre.size();
    tagfile::Tag t;
    if (!t.load(bsp)) return false;
    tagfile::Block clusters = t.root().block("clusters");
    for (size_t i = 0; i < clusters.size(); i++) {
        tagfile::Block sub = clusters[i].block("subclusters");
        for (size_t k = 0; k < sub.size(); k++) {
            Chunk c;
            const char *axes[3] = {"world bounds x", "world bounds y", "world bounds z"};
            for (int a = 0; a < 3; a++) {
                c.lo[(size_t)a] = sub[k].num(axes[a], 0);
                c.hi[(size_t)a] = sub[k].num(axes[a], 1);
            }
            tagfile::Block idx = sub[k].block("surface indices");
            for (size_t j = 0; j < idx.size(); j++) c.surfaces.push_back((int)idx[j].integer("index"));
            chunks.push_back(std::move(c));
        }
    }
    return true;
}

int LevelChunks::gathered(const V3 &p, double r) const {
    if (r < 2.0) return triangles.within(p, r);   // (structure_sphere_threshold: the BSP's leaves, near the light)
    std::vector<char> seen((size_t)surface_count, 0);
    int n = 0;
    for (auto &c : chunks) {
        bool touches = true;
        for (size_t a = 0; a < 3; a++) touches = touches && c.lo[a] <= p[a] + r && c.hi[a] >= p[a] - r;
        if (!touches) continue;
        for (int s : c.surfaces)
            if (s >= 0 && s < surface_count && !seen[(size_t)s]) { seen[(size_t)s] = 1; n++; }
    }
    return n;
}

bool PlayArea::killed(const V3 &p) const {
    for (auto &b : kill) {
        V3 d = p - b.corner;
        double x = dot(d, b.forward), y = dot(d, b.left), z = dot(d, b.up);
        if (x > 0 && y > 0 && z > 0 && x < b.extents[0] && y < b.extents[1] && z < b.extents[2]) return true;
    }
    return false;
}

PlayArea play_area(const fs::path &scenario) {
    PlayArea a;
    tagfile::Tag t;
    if (!t.load(scenario)) return a;
    tagfile::Elem r = t.root();
    tagfile::Block tv = r.block("trigger volumes");
    for (size_t i = 0; i < tv.size(); i++) {
        std::string name = tv[i].str("name");
        for (auto &ch : name) ch = (char)std::tolower((unsigned char)ch);
        if (name.find("kill") == std::string::npos && name.find("death") == std::string::npos) continue;
        PlayArea::Box b;
        for (size_t k = 0; k < 3; k++) {
            b.forward[k] = tv[i].num("rotation vector forward", (int)k);
            b.up[k] = tv[i].num("rotation vector up", (int)k);
            b.corner[k] = tv[i].num("starting corner", (int)k);
            b.extents[k] = tv[i].num("ending corner offset", (int)k);
        }
        if (len(b.forward) < 1e-6 || len(b.up) < 1e-6) { b.forward = {1, 0, 0}; b.up = {0, 0, 1}; }
        b.forward = b.forward * (1 / len(b.forward));
        b.up = b.up * (1 / len(b.up));
        b.left = cross(b.up, b.forward);
        a.kill.push_back(b);
    }
    V3 lo{1e30, 1e30, 1e30}, hi{-1e30, -1e30, -1e30};
    int n = 0;
    for (const char *block : {"player starting locations", "netgame flags", "netgame equipment", "vehicles"}) {
        tagfile::Block bl = r.block(block);
        for (size_t i = 0; i < bl.size(); i++) {
            V3 p{bl[i].num("position", 0), bl[i].num("position", 1), bl[i].num("position", 2)};
            for (size_t k = 0; k < 3; k++) { lo[k] = std::min(lo[k], p[k]); hi[k] = std::max(hi[k], p[k]); }
            n++;
        }
    }
    if (n < 2) return a;
    // Room around them: players go a little past the outermost spawn, and up and down from it.
    for (size_t k = 0; k < 2; k++) {
        double m = std::max(5.0, (hi[k] - lo[k]) * 0.15);
        lo[k] -= m;
        hi[k] += m;
    }
    lo[2] -= 3;
    hi[2] += 5;
    a.set = true;
    a.lo = lo;
    a.hi = hi;
    return a;
}

namespace {

// Views from where players play: `each(view, triangles drawn, stamp, frame)` for each (the surfaces drawn are the
// ones whose stamp is `frame`). `max_views`: how many (6 directions from each spot). `triangles`: the level's.
bool sample(const fs::path &bsp_file, Arrangement which, const std::vector<int> *cl_in, const std::vector<ClusterPortal> *portals_in,
            const PlayArea &area, int max_views, int *triangles,
            const std::function<void(const View &, int, const std::vector<int> &, int)> &each,
            const std::vector<std::vector<char>> *pvs_in = nullptr, int chunk = 0, const ViewShape *shape = nullptr) {
    tagfile::Tag t;
    if (!t.load(bsp_file)) return false;
    tagfile::Elem r = t.root();
    Bsp b;
    if (!load_bsp(r, b, nullptr)) return false;
    std::vector<std::array<V3, 3>> tri;
    std::vector<char> not_senv;
    if (!load_triangles(r, tri, shape && shape->count_front ? &not_senv : nullptr)) return false;
    tagfile::Block sl = r.block("leaves"), ls = r.block("leaf surfaces");
    std::vector<int> cl((size_t)b.leaves, 0);
    std::vector<ClusterPortal> portals;
    int nc = 1;
    if (which == Arrangement::Own) {
        tagfile::Block cp = r.block("cluster portals");
        nc = (int)r.block("clusters").size();
        for (int i = 0; i < b.leaves; i++) cl[(size_t)i] = (int)sl[(size_t)i].integer("cluster");
        for (size_t i = 0; i < cp.size(); i++) {
            ClusterPortal p;
            p.front = (int)cp[i].integer("front cluster");
            p.back = (int)cp[i].integer("back cluster");
            p.plane = (int)cp[i].integer("plane index");
            tagfile::Block vs = cp[i].block("vertices");
            for (size_t k = 0; k < vs.size(); k++) p.points.push_back({vs[k].num("point", 0), vs[k].num("point", 1), vs[k].num("point", 2)});
            if (p.points.size() >= 3 && p.front >= 0 && p.back >= 0 && p.front < nc && p.back < nc) portals.push_back(p);
        }
    } else if (which == Arrangement::Given && cl_in && portals_in) {
        cl = *cl_in;
        portals = *portals_in;
        for (int c : cl) nc = std::max(nc, c + 1);
    }
    std::vector<std::vector<int>> surfaces_of((size_t)nc), portals_of((size_t)nc);
    {
        std::vector<std::vector<char>> in((size_t)nc);
        for (int i = 0; i < b.leaves; i++) {
            int c = cl[(size_t)i];
            if (c < 0 || c >= nc) continue;
            if (in[(size_t)c].empty()) in[(size_t)c].assign(tri.size(), 0);
            long long first = sl[(size_t)i].integer("surface references"), n = sl[(size_t)i].integer("surface reference count");
            for (long long k = first; k < first + n && k >= 0 && k < (long long)ls.size(); k++) {
                long long sfc = ls[(size_t)k].integer("surface");
                if (sfc < 0 || sfc >= (long long)tri.size() || in[(size_t)c][(size_t)sfc]) continue;
                in[(size_t)c][(size_t)sfc] = 1;
                surfaces_of[(size_t)c].push_back((int)sfc);
            }
        }
    }
    // Each cluster's pieces: the tag's own subclusters (its own clusters, chunk 0), else its surfaces in pieces of up
    // to `chunk` (kChunk) triangles.
    std::vector<std::vector<Piece>> pieces_of((size_t)nc);
    if (which == Arrangement::Own && chunk <= 0) {
        tagfile::Block cls = r.block("clusters");
        for (size_t i = 0; i < cls.size() && (int)i < nc; i++) {
            tagfile::Block sub = cls[i].block("subclusters");
            const char *ax[3] = {"world bounds x", "world bounds y", "world bounds z"};
            for (size_t k = 0; k < sub.size(); k++) {
                Piece pc;
                for (int a = 0; a < 3; a++) { pc.lo[(size_t)a] = sub[k].num(ax[a], 0); pc.hi[(size_t)a] = sub[k].num(ax[a], 1); }
                tagfile::Block idx = sub[k].block("surface indices");
                for (size_t j = 0; j < idx.size(); j++) pc.s.push_back((int)idx[j].integer("index"));
                pieces_of[i].push_back(std::move(pc));
            }
        }
    } else {
        for (int c = 0; c < nc; c++) {
            std::sort(surfaces_of[(size_t)c].begin(), surfaces_of[(size_t)c].end());
            pieces(surfaces_of[(size_t)c], tri, (size_t)(chunk > 0 ? chunk : kChunk), pieces_of[(size_t)c]);
        }
    }
    for (size_t i = 0; i < portals.size(); i++) {
        portals_of[(size_t)portals[i].front].push_back((int)i);
        portals_of[(size_t)portals[i].back].push_back((int)i);
    }
    // The level's own visibility data: which clusters each one can see at all (the engine checks it too).
    std::vector<std::vector<char>> pvs;
    if (which == Arrangement::Own) {
        std::string d = r.data("cluster data");
        size_t row = ((size_t)nc + 31) / 32 * 4;
        if (d.size() >= row * (size_t)nc) {
            pvs.assign((size_t)nc, std::vector<char>((size_t)nc, 0));
            for (int a = 0; a < nc; a++)
                for (int c = 0; c < nc; c++) {
                    const unsigned char *p = (const unsigned char *)d.data() + (size_t)a * row + (size_t)c / 32 * 4;
                    uint32_t w = p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;   // (little-endian words)
                    pvs[(size_t)a][(size_t)c] = (char)((w >> (c % 32)) & 1);
                }
        }
    }
    if (which == Arrangement::Given && pvs_in && (int)pvs_in->size() == nc) pvs = *pvs_in;
    // Where a player's eyes can be: above floors (weighted by area).
    std::vector<int> floors;
    std::vector<double> cum;
    floor_triangles(b, tri, floors, cum, area);
    if (floors.empty() && area.set) floor_triangles(b, tri, floors, cum);   // (no floors where the spawns are: all of them)
    if (floors.empty()) return false;
    double total = cum.back();
    uint64_t seed = 0x9E3779B97F4A7C15ull;
    auto rnd = [&]() {
        seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17;
        return (double)(seed >> 11) / 9007199254740992.0;
    };
    if (triangles) *triangles = (int)tri.size();
    std::vector<int> stamp(tri.size(), -1);
    int frame = 0;
    for (int tries = 0; tries < max_views * 5 / 3 && frame < max_views; tries++) {
        size_t k = (size_t)(std::lower_bound(cum.begin(), cum.end(), rnd() * total) - cum.begin());
        const auto &T = tri[(size_t)floors[std::min(k, floors.size() - 1)]];
        double u = rnd(), v = rnd();
        if (u + v > 1) { u = 1 - u; v = 1 - v; }
        const V3 floor_at = T[0] + (T[1] - T[0]) * u + (T[2] - T[0]) * v;
        static const std::vector<double> standing{0.62};
        for (double up : shape && !shape->eye_heights.empty() ? shape->eye_heights : standing) {
        V3 eye = floor_at + V3{0, 0, up};
        int leaf = b.leaf_at(eye);
        if (leaf < 0 || cl[(size_t)leaf] < 0 || cl[(size_t)leaf] >= nc) continue;
        static const std::vector<double> level{0.0};
        const std::vector<double> &pitches = shape && !shape->pitches.empty() ? shape->pitches : level;
        for (int dir = 0; dir < 6; dir++) {
            double yaw = dir * 3.14159265358979 / 3 + rnd() * 0.5;
            for (double pitch : pitches) {
                const double pr = pitch * 3.14159265358979 / 180;
                View w;
                w.eye = eye;
                w.fwd = {std::cos(yaw) * std::cos(pr), std::sin(yaw) * std::cos(pr), std::sin(pr)};
                w.right = cross(w.fwd, V3{0, 0, 1});
                w.right = w.right * (1 / len(w.right));
                w.up = cross(w.right, w.fwd);
                if (shape && shape->count_front) w.front = w.kept = 0;
                int n = drawn_from(w, cl[(size_t)leaf], portals_of, portals, pieces_of, tri, stamp, frame, pvs.empty() ? nullptr : &pvs, shape,
                                   shape && shape->count_front ? &w.front : nullptr, shape && shape->count_front ? &w.kept : nullptr,
                                   &not_senv);
                each(w, n, stamp, frame);
                frame++;
            }
        }
        }
    }
    return frame > 0;
}

}   // namespace

int busiest_view(const fs::path &bsp_file, const PlayArea &area, int count, const ViewShape &shape, V3 *eye, double *yaw, double *pitch,
                 int *most_front, int *most_kept) {
    int most = -1;
    if (most_front) *most_front = -1;
    if (most_kept) *most_kept = -1;
    sample(bsp_file, Arrangement::Own, nullptr, nullptr, area, count, nullptr,
           [&](const View &w, int n, const std::vector<int> &, int) {
               if (most_front && w.front > *most_front) *most_front = w.front;
               if (most_kept && w.kept > *most_kept) *most_kept = w.kept;
               if (n <= most) return;
               most = n;
               if (eye) *eye = w.eye;
               if (yaw) *yaw = std::atan2(w.fwd[1], w.fwd[0]) * 180 / 3.14159265358979;
               if (pitch) *pitch = std::asin(std::max(-1.0, std::min(1.0, w.fwd[2]))) * 180 / 3.14159265358979;
           },
           nullptr, 0, &shape);
    return most;
}

bool estimate(const fs::path &bsp_file, Arrangement which, const std::vector<int> *cl_in, const std::vector<ClusterPortal> *portals_in,
              Drawn &out, const PlayArea &area, const std::vector<std::vector<char>> *pvs, int chunk) {
    out = Drawn();
    std::vector<int> counts;
    int triangles = 0;
    if (!sample(bsp_file, which, cl_in, portals_in, area, 2400, &triangles,
                [&](const View &, int n, const std::vector<int> &, int) { counts.push_back(n); }, pvs, chunk))
        return false;
    std::sort(counts.begin(), counts.end());
    out.samples = (int)counts.size();
    out.median = counts[counts.size() / 2];
    out.high = counts[counts.size() * 9 / 10];
    double sum = 0;
    for (int c : counts) sum += c;
    out.mean = sum / counts.size();
    out.triangles = triangles;
    return true;
}

bool sample_views(const fs::path &bsp, const PlayArea &area, int count, std::vector<SampleView> &out) {
    out.clear();
    return sample(bsp, Arrangement::Own, nullptr, nullptr, area, count, nullptr,
                  [&](const View &w, int, const std::vector<int> &stamp, int frame) {
                      SampleView v;
                      v.eye = w.eye;
                      v.yaw = std::atan2(w.fwd[1], w.fwd[0]);
                      for (size_t i = 0; i < stamp.size(); i++)
                          if (stamp[i] == frame) v.drawn.push_back((int)i);
                      out.push_back(std::move(v));
                  });
}

bool eye_points(const fs::path &bsp_file, const PlayArea &area, int count, std::vector<V3> &out) {
    out.clear();
    tagfile::Tag t;
    if (!t.load(bsp_file)) return false;
    tagfile::Elem r = t.root();
    Bsp b;
    if (!load_bsp(r, b, nullptr)) return false;
    std::vector<std::array<V3, 3>> tri;
    if (!load_triangles(r, tri)) return false;
    std::vector<int> floors;
    std::vector<double> cum;
    floor_triangles(b, tri, floors, cum, area);
    if (floors.empty() && area.set) floor_triangles(b, tri, floors, cum);
    if (floors.empty()) return false;
    double total = cum.back();
    uint64_t seed = 0x2545F4914F6CDD1Dull;
    auto rnd = [&]() {
        seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17;
        return (double)(seed >> 11) / 9007199254740992.0;
    };
    for (int tries = 0; tries < count * 3 && (int)out.size() < count; tries++) {
        size_t k = (size_t)(std::lower_bound(cum.begin(), cum.end(), rnd() * total) - cum.begin());
        const auto &T = tri[(size_t)floors[std::min(k, floors.size() - 1)]];
        double u = rnd(), v = rnd();
        if (u + v > 1) { u = 1 - u; v = 1 - v; }
        V3 eye = T[0] + (T[1] - T[0]) * u + (T[2] - T[0]) * v + V3{0, 0, 0.62};
        if (b.leaf_at(eye) >= 0) out.push_back(eye);
    }
    return !out.empty();
}

bool inside_level(const fs::path &bsp_file, const std::vector<V3> &points, std::vector<char> &inside) {
    inside.assign(points.size(), 0);
    tagfile::Tag t;
    if (!t.load(bsp_file)) return false;
    tagfile::Elem r = t.root();
    Bsp b;
    if (!load_bsp(r, b, nullptr)) return false;
    tagfile::Block sl = r.block("leaves");
    // (within its world bounds too: a BSP whose collision has no outside, b30_evolved's b30r_empty (a 2-unit box), puts
    // every point anywhere in its one cluster)
    const double lo[3] = {r.num("world bounds x", 0), r.num("world bounds y", 0), r.num("world bounds z", 0)},
                 hi[3] = {r.num("world bounds x", 1), r.num("world bounds y", 1), r.num("world bounds z", 1)};
    const bool bounded = hi[0] > lo[0] && hi[1] > lo[1] && hi[2] >= lo[2];
    for (size_t i = 0; i < points.size(); i++) {
        if (bounded) {
            bool in_box = true;
            for (int k = 0; k < 3; k++) in_box = in_box && points[i][k] >= lo[k] - 2 && points[i][k] <= hi[k] + 2;
            if (!in_box) continue;
        }
        int leaf = b.leaf_at(points[i]);
        inside[i] = leaf >= 0 && (size_t)leaf < sl.size() && sl[(size_t)leaf].integer("cluster") >= 0;
    }
    return true;
}

bool ground_spot(const fs::path &bsp_file, const V3 &near, double radius, double search, V3 &spot) {
    tagfile::Tag t;
    if (!t.load(bsp_file)) return false;
    Bsp b;
    if (!load_bsp(t.root(), b, nullptr)) return false;
    // The ground under a point (within 12 units down), or none.
    auto ground = [&](const V3 &p, double &z) {
        if (b.leaf_at(p) < 0) return false;
        double hit = -1;
        trace(b, 0, p, p - V3{0, 0, 12}, 0, 1, [&](int leaf, double tt) { if (leaf == kSolid) { hit = tt; return true; } return false; });
        if (hit < 0) return false;
        z = p[2] - 12 * hit;
        return true;
    };
    bool found = false;
    double best = 1e30;
    const double step = std::max(0.25, radius / 2);
    for (double dx = -search; dx <= search + 1e-9; dx += step)
        for (double dy = -search; dy <= search + 1e-9; dy += step) {
            const double d = std::hypot(dx, dy);
            if (d > search || d >= best) continue;
            // Start from up to 3 heights (a volume's middle can be under a ceiling or over a drop).
            for (double up : {0.0, 1.5, -1.5}) {
                V3 p{near[0] + dx, near[1] + dy, near[2] + up};
                double z0 = 0;
                if (!ground(p, z0)) continue;
                // Level, open ground: the ground around it within a few inches, nothing in the way up to 2.5 units.
                bool ok = true;
                for (int k = 0; k < 8 && ok; k++) {
                    const double a = k * 3.14159265358979 / 4;
                    for (double r : {radius * 0.5, radius}) {
                        V3 q{p[0] + std::cos(a) * r, p[1] + std::sin(a) * r, z0 + 1.2};
                        double z1 = 0;
                        if (!ground(q, z1) || std::fabs(z1 - z0) > 0.2 + 0.08 * r) { ok = false; break; }
                        for (double h : {0.3, 1.2, 2.5})
                            if (b.leaf_at(V3{q[0], q[1], z0 + h}) < 0) { ok = false; break; }
                        if (!ok) break;
                    }
                }
                if (!ok) continue;
                spot = V3{p[0], p[1], z0 + 0.1};
                best = d;
                found = true;
                break;
            }
        }
    return found;
}

namespace {

// Occlusion: which clusters can be seen at all from each one (the visibility data the engine checks before it goes
// through a portal, and before it draws, wakes or hears what's in a cluster). Rays from where an eye can be in one
// cluster (above floors, at heights a player, a vehicle's camera or a jump reaches; cutscene cameras; anywhere when
// something flies) to what can be seen of another (its surfaces, the open space objects can be in): a cluster is
// hidden only when every ray meets a drawn, solid-looking level triangle face on. Glass, grates, water and walls only
// the collision has don't hide anything; a triangle seen from behind (not drawn) doesn't either.
struct TriGrid {
    const std::vector<std::array<V3, 3>> *tri = nullptr;
    std::vector<V3> nf;      // each triangle's front normal (zero: not a blocker)
    V3 lo{}, hi{};
    double cell = 1;
    int n[3] = {1, 1, 1};
    std::vector<int> start, items;

    void build(const std::vector<std::array<V3, 3>> &t, const std::vector<V3> &front, const std::vector<char> &blocker) {
        tri = &t;
        nf = front;
        lo = {1e30, 1e30, 1e30};
        hi = {-1e30, -1e30, -1e30};
        size_t used = 0;
        for (size_t i = 0; i < t.size(); i++) {
            if (!blocker[i]) { nf[i] = {0, 0, 0}; continue; }
            used++;
            for (auto &p : t[i])
                for (int k = 0; k < 3; k++) { lo[k] = std::min(lo[k], p[k]); hi[k] = std::max(hi[k], p[k]); }
        }
        if (!used) { lo = hi = {0, 0, 0}; }
        for (int k = 0; k < 3; k++) { lo[k] -= 0.01; hi[k] += 0.01; }
        double vol = (hi[0] - lo[0]) * (hi[1] - lo[1]) * (hi[2] - lo[2]);
        cell = std::max(0.05, std::cbrt(vol / std::min(262144.0, std::max(64.0, (double)used * 2))));
        for (int k = 0; k < 3; k++) n[k] = std::clamp((int)std::ceil((hi[k] - lo[k]) / cell), 1, 512);
        size_t cells = (size_t)n[0] * n[1] * n[2];
        std::vector<std::vector<int>> per(cells);
        for (size_t i = 0; i < t.size(); i++) {
            if (len(nf[i]) == 0) continue;
            int a[3], b[3];
            for (int k = 0; k < 3; k++) {
                double mn = std::min({t[i][0][k], t[i][1][k], t[i][2][k]}), mx = std::max({t[i][0][k], t[i][1][k], t[i][2][k]});
                a[k] = std::clamp((int)((mn - lo[k]) / cell), 0, n[k] - 1);
                b[k] = std::clamp((int)((mx - lo[k]) / cell), 0, n[k] - 1);
            }
            for (int x = a[0]; x <= b[0]; x++)
                for (int y = a[1]; y <= b[1]; y++)
                    for (int z = a[2]; z <= b[2]; z++) per[((size_t)z * n[1] + y) * n[0] + x].push_back((int)i);
        }
        start.assign(cells + 1, 0);
        for (size_t c = 0; c < cells; c++) start[c + 1] = start[c] + (int)per[c].size();
        items.reserve((size_t)start[cells]);
        for (auto &v : per) items.insert(items.end(), v.begin(), v.end());
    }

    // Does a solid-looking triangle face `a` across the segment a-c? (`seen`/`stamp`: each triangle tested once.)
    bool blocked(const V3 &a, const V3 &c, std::vector<int> &seen, int stamp) const {
        V3 d = c - a;
        double L = len(d);
        if (L < 1e-6) return false;
        // The segment within the grid's box.
        double t0 = 0, t1 = 1;
        for (int k = 0; k < 3; k++) {
            if (std::fabs(d[k]) < 1e-12) {
                if (a[k] < lo[k] || a[k] > hi[k]) return false;
                continue;
            }
            double u = (lo[k] - a[k]) / d[k], v = (hi[k] - a[k]) / d[k];
            if (u > v) std::swap(u, v);
            t0 = std::max(t0, u);
            t1 = std::min(t1, v);
        }
        if (t0 > t1) return false;
        V3 p = a + d * t0;
        int ix[3], step[3];
        double tmax[3], tdelta[3];
        for (int k = 0; k < 3; k++) {
            ix[k] = std::clamp((int)((p[k] - lo[k]) / cell), 0, n[k] - 1);
            if (d[k] > 0) { step[k] = 1; tmax[k] = (lo[k] + (ix[k] + 1) * cell - a[k]) / d[k]; tdelta[k] = cell / d[k]; }
            else if (d[k] < 0) { step[k] = -1; tmax[k] = (lo[k] + ix[k] * cell - a[k]) / d[k]; tdelta[k] = -cell / d[k]; }
            else { step[k] = 0; tmax[k] = 1e30; tdelta[k] = 1e30; }
        }
        const double margin = 0.004 / L;   // (not the very ends: a target on a surface, an eye against a wall)
        for (int guard = 0; guard < 4096; guard++) {
            size_t c0 = ((size_t)ix[2] * n[1] + ix[1]) * n[0] + ix[0];
            for (int j = start[c0]; j < start[c0 + 1]; j++) {
                int i = items[(size_t)j];
                if (seen[(size_t)i] == stamp) continue;
                seen[(size_t)i] = stamp;
                const V3 &nrm = nf[(size_t)i];
                if (dot(nrm, d) >= 0) continue;   // (seen from behind: not drawn)
                const auto &T = (*tri)[(size_t)i];
                V3 e1 = T[1] - T[0], e2 = T[2] - T[0], pv = cross(d, e2);
                double det = dot(e1, pv);
                if (std::fabs(det) < 1e-14) continue;
                double inv = 1 / det;
                V3 s = a - T[0];
                double u = dot(s, pv) * inv;
                if (u < 1e-7 || u > 1 - 1e-7) continue;
                V3 q = cross(s, e1);
                double v = dot(d, q) * inv;
                if (v < 1e-7 || u + v > 1 - 1e-7) continue;   // (just inside the edges: a ray along a seam gets through)
                double t = dot(e2, q) * inv;
                if (t > margin && t < 1 - margin) return true;
            }
            int k = tmax[0] < tmax[1] ? (tmax[0] < tmax[2] ? 0 : 2) : (tmax[1] < tmax[2] ? 1 : 2);
            if (tmax[k] > t1) break;
            ix[k] += step[k];
            if (ix[k] < 0 || ix[k] >= n[k]) break;
            tmax[k] += tdelta[k];
        }
        return false;
    }
};

// Each leaf's box (from its portals' corners).
std::vector<std::pair<V3, V3>> leaf_boxes(const Leaves &L) {
    std::vector<std::pair<V3, V3>> box((size_t)L.count, {V3{1e30, 1e30, 1e30}, V3{-1e30, -1e30, -1e30}});
    for (auto &p : L.portals)
        for (int side : {p.front, p.back}) {
            if (side < 0 || side >= L.count) continue;
            for (auto &q : p.points)
                for (int k = 0; k < 3; k++) {
                    box[(size_t)side].first[k] = std::min(box[(size_t)side].first[k], q[k]);
                    box[(size_t)side].second[k] = std::max(box[(size_t)side].second[k], q[k]);
                }
        }
    return box;
}

// Each triangle's front normal: Halo winds them one way; which way, by where the open space is.
std::vector<V3> front_normals(const Bsp &b, const std::vector<std::array<V3, 3>> &tri) {
    std::vector<V3> n(tri.size(), V3{0, 0, 0});
    long long vote = 0;
    for (size_t i = 0; i < tri.size(); i++) {
        V3 c = cross(tri[i][1] - tri[i][0], tri[i][2] - tri[i][0]);
        double l = len(c);
        if (l < 1e-12) continue;
        n[i] = c * (1 / l);
        if (i % 7) continue;
        V3 m = (tri[i][0] + tri[i][1] + tri[i][2]) * (1.0 / 3);
        bool plus = b.leaf_at(m + n[i] * 0.02) >= 0, minus = b.leaf_at(m - n[i] * 0.02) >= 0;
        if (plus != minus) vote += plus ? 1 : -1;
    }
    if (vote < 0)
        for (auto &v : n) v = v * -1.0;
    return n;
}

struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed * 0x9E3779B97F4A7C15ull + 0x2545F4914F6CDD1Dull) {}
    double operator()() {
        s ^= s << 13; s ^= s >> 7; s ^= s << 17;
        return (double)(s >> 11) / 9007199254740992.0;
    }
};

V3 random_in_triangle(const std::array<V3, 3> &T, Rng &rnd) {
    double u = rnd(), v = rnd();
    if (u + v > 1) { u = 1 - u; v = 1 - v; }
    return T[0] + (T[1] - T[0]) * u + (T[2] - T[0]) * v;
}

// Does the segment stay in open space (no solid on the way)?
bool open_between(const Bsp &b, const V3 &a, const V3 &c) {
    bool solid = false;
    trace(b, 0, a, c, 0, 1, [&](int leaf, double) { if (leaf == kSolid) { solid = true; return true; } return false; });
    return !solid;
}

// The clusters a clear sight line goes through (`mark`), or false if it goes through more solid than a seen-through
// opening's (kSeeDepth: outside the level beyond its sky, into rock behind a wall only the collision has).
bool sight_line(const Bsp &b, const std::vector<int> &cl, const V3 &a, const V3 &c, const std::function<void(int)> &mark) {
    double L = len(c - a), solid_from = -1;
    bool ok = true;
    std::vector<int> through;
    trace(b, 0, a, c, 0, 1, [&](int leaf, double t) {
        if (solid_from >= 0 && (t - solid_from) * L > kSeeDepth) { ok = false; return true; }
        if (leaf == kSolid) {
            if (solid_from < 0) solid_from = t;
            return false;
        }
        solid_from = -1;
        if (leaf >= 0 && leaf < (int)cl.size()) through.push_back(cl[(size_t)leaf]);
        return false;
    });
    if (ok && solid_from >= 0 && (1 - solid_from) * L > kSeeDepth) ok = false;
    if (ok)
        for (int k : through) mark(k);
    return ok;
}

}   // namespace

std::vector<std::vector<char>> occlusion(const fs::path &bsp_file, const Leaves &L, const std::vector<int> &cl,
                                         const std::vector<ClusterPortal> &ps, const Occlusion &o, OcclusionStats *stats) {
    tagfile::Tag t;
    int nc = 0;
    for (int c : cl) nc = std::max(nc, c + 1);
    std::vector<std::vector<char>> sees((size_t)nc, std::vector<char>((size_t)nc, 1));
    if (nc < 2 || !t.load(bsp_file)) return sees;
    tagfile::Elem r = t.root();
    Bsp b;
    std::vector<std::array<V3, 3>> tri;
    if (!load_bsp(r, b, nullptr) || !load_triangles(r, tri) || (int)cl.size() < b.leaves) return sees;
    auto cluster_of = [&](const V3 &p) {
        int leaf = b.leaf_at(p);
        return leaf >= 0 && leaf < (int)cl.size() ? cl[(size_t)leaf] : -1;
    };
    std::vector<V3> nf = front_normals(b, tri);
    std::vector<char> st = see_through_triangles(r, tri.size(), o.see_through), blocker(tri.size(), 0);
    for (size_t i = 0; i < tri.size(); i++) blocker[i] = !st[i] && len(nf[i]) > 0;
    TriGrid grid;
    grid.build(tri, nf, blocker);

    // Each cluster's surfaces.
    std::vector<std::vector<int>> surfaces((size_t)nc);
    {
        tagfile::Block sl = r.block("leaves"), ls = r.block("leaf surfaces");
        std::vector<int> last(tri.size(), -1);
        for (int i = 0; i < b.leaves && (size_t)i < sl.size(); i++) {
            int c = cl[(size_t)i];
            if (c < 0 || c >= nc) continue;
            long long first = sl[(size_t)i].integer("surface references"), n = sl[(size_t)i].integer("surface reference count");
            for (long long k = first; k < first + n && k >= 0 && k < (long long)ls.size(); k++) {
                long long sfc = ls[(size_t)k].integer("surface");
                if (sfc < 0 || sfc >= (long long)tri.size()) continue;
                // (a surface in more than one cluster's leaves: listed by each)
                if (last[(size_t)sfc] == c) continue;
                last[(size_t)sfc] = c;
                surfaces[(size_t)c].push_back((int)sfc);
            }
        }
    }
    auto boxes = leaf_boxes(L);
    std::vector<std::vector<int>> leaves_of((size_t)nc);
    for (int i = 0; i < b.leaves; i++)
        if (cl[(size_t)i] >= 0 && cl[(size_t)i] < nc && boxes[(size_t)i].first[0] <= boxes[(size_t)i].second[0]) leaves_of[(size_t)cl[(size_t)i]].push_back(i);

    const int kEyes = 64, kTargets = 96;
    std::vector<std::vector<V3>> eyes((size_t)nc), targets((size_t)nc);
    Rng rnd(0x51ED);
    // Eyes above floors (anything a player or a vehicle could stand on), up to a jump's or a camera's height.
    {
        std::vector<std::vector<int>> floors((size_t)nc);
        for (size_t i = 0; i < tri.size(); i++) {
            if (nf[i][2] < 0.35) continue;
            V3 m = (tri[i][0] + tri[i][1] + tri[i][2]) * (1.0 / 3);
            int c = cluster_of(m + V3{0, 0, 0.3});
            if (c >= 0) floors[(size_t)c].push_back((int)i);
        }
        for (int c = 0; c < nc; c++) {
            auto &f = floors[(size_t)c];
            if (f.empty()) continue;
            std::vector<double> cum;
            double total = 0;
            for (int i : f) { total += len(cross(tri[(size_t)i][1] - tri[(size_t)i][0], tri[(size_t)i][2] - tri[(size_t)i][0])); cum.push_back(total); }
            for (int tries = 0; tries < kEyes * 6 && (int)eyes[(size_t)c].size() < kEyes; tries++) {
                size_t k = std::min((size_t)(std::lower_bound(cum.begin(), cum.end(), rnd() * total) - cum.begin()), f.size() - 1);
                V3 foot = random_in_triangle(tri[(size_t)f[k]], rnd) + V3{0, 0, 0.02};
                V3 eye = foot + V3{0, 0, 0.15 + rnd() * (o.eye_height - 0.15)};
                int ce = cluster_of(eye);
                if (ce < 0 || cluster_of(foot) < 0 || !open_between(b, foot, eye)) continue;
                if ((int)eyes[(size_t)ce].size() < kEyes * 2) eyes[(size_t)ce].push_back(eye);
            }
        }
    }
    // Eyes where a cluster meets another (just inside it), near a floor: the farthest a view into the next one reaches.
    for (auto &p : ps) {
        if (p.points.size() < 3) continue;
        V3 nrm = cross(p.points[1] - p.points[0], p.points[2] - p.points[0]);
        if (len(nrm) < 1e-12) continue;
        nrm = nrm * (1 / len(nrm));
        for (int k = 0; k < 24; k++) {
            size_t j = 1 + (size_t)(rnd() * (p.points.size() - 2));
            j = std::min(j, p.points.size() - 2);
            V3 q = random_in_triangle({p.points[0], p.points[j], p.points[j + 1]}, rnd);
            for (double side : {0.05, -0.05}) {
                V3 e = q + nrm * side;
                int c = cluster_of(e);
                if (c < 0 || (c != p.front && c != p.back)) continue;
                if (open_between(b, e, e - V3{0, 0, o.eye_height + 0.1})) continue;   // (no floor below)
                eyes[(size_t)c].push_back(e);
            }
        }
    }
    for (auto &e : o.cameras) {
        int c = cluster_of(e);
        if (c >= 0) eyes[(size_t)c].push_back(e);
    }
    // Open space (objects can be anywhere in it: flying, thrown, falling), and eyes there too when something flies.
    std::vector<std::vector<V3>> air((size_t)nc);
    for (int c = 0; c < nc; c++) {
        auto &lv = leaves_of[(size_t)c];
        if (lv.empty()) continue;
        std::vector<double> cum;
        double total = 0;
        for (int i : lv) {
            auto &bx = boxes[(size_t)i];
            double v = std::max(1e-6, (bx.second[0] - bx.first[0]) * (bx.second[1] - bx.first[1]) * (bx.second[2] - bx.first[2]));
            total += std::cbrt(v);   // (big leaves don't take every sample)
            cum.push_back(total);
        }
        for (int tries = 0; tries < 256 && (int)air[(size_t)c].size() < 32; tries++) {
            size_t k = std::min((size_t)(std::lower_bound(cum.begin(), cum.end(), rnd() * total) - cum.begin()), lv.size() - 1);
            auto &bx = boxes[(size_t)lv[k]];
            V3 p{bx.first[0] + rnd() * (bx.second[0] - bx.first[0]), bx.first[1] + rnd() * (bx.second[1] - bx.first[1]),
                 bx.first[2] + rnd() * (bx.second[2] - bx.first[2])};
            if (cluster_of(p) == c) air[(size_t)c].push_back(p);
        }
    }
    for (int c = 0; c < nc; c++) {
        auto &e = eyes[(size_t)c];
        if (o.flying) e.insert(e.end(), air[(size_t)c].begin(), air[(size_t)c].end());
        // (at most so many, spread: every other one dropped until they fit)
        while ((int)e.size() > kEyes * 2) {
            std::vector<V3> half;
            for (size_t i = 0; i < e.size(); i += 2) half.push_back(e[i]);
            e.swap(half);
        }
        // What can be seen: points on its surfaces (just in front of them), its eyes (players, what they stand on), its air.
        auto &tg = targets[(size_t)c];
        auto &sf = surfaces[(size_t)c];
        if (!sf.empty()) {
            std::vector<double> cum;
            double total = 0;
            for (int i : sf) { total += std::sqrt(len(cross(tri[(size_t)i][1] - tri[(size_t)i][0], tri[(size_t)i][2] - tri[(size_t)i][0]))) + 1e-6; cum.push_back(total); }
            for (int k = 0; k < kTargets; k++) {
                size_t j = std::min((size_t)(std::lower_bound(cum.begin(), cum.end(), rnd() * total) - cum.begin()), sf.size() - 1);
                int i = sf[j];
                V3 nrm = len(nf[(size_t)i]) > 0 ? nf[(size_t)i] : V3{0, 0, 1};
                tg.push_back(random_in_triangle(tri[(size_t)i], rnd) + nrm * 0.03);
            }
        }
        tg.insert(tg.end(), e.begin(), e.end());
        tg.insert(tg.end(), air[(size_t)c].begin(), air[(size_t)c].end());
    }
    // And its portals, just inside it: whatever of it is seen is seen through one of them (from a cluster not next to
    // it), so a ray to them finds a narrow opening that rays to points beyond it rarely line up with.
    std::vector<std::vector<V3>> gates((size_t)nc);
    for (auto &p : ps) {
        if (p.points.size() < 3) continue;
        V3 nrm{0, 0, 0}, mid{0, 0, 0};
        for (size_t i = 0; i < p.points.size(); i++) {
            const V3 &u = p.points[i], &v = p.points[(i + 1) % p.points.size()];
            nrm = nrm + V3{(u[1] - v[1]) * (u[2] + v[2]), (u[2] - v[2]) * (u[0] + v[0]), (u[0] - v[0]) * (u[1] + v[1])};
            mid = mid + u;
        }
        if (len(nrm) < 1e-12) continue;
        nrm = nrm * (1 / len(nrm));
        mid = mid * (1.0 / p.points.size());
        std::vector<V3> on;
        for (size_t i = 0; i < p.points.size(); i++) {
            const V3 &u = p.points[i], &v = p.points[(i + 1) % p.points.size()];
            for (double f : {0.02, 0.5}) on.push_back(u + (v - u) * f + (mid - u) * 0.02);   // (corners and edges, just in)
        }
        for (int k = 0; k < 40; k++) {
            size_t j = std::min(1 + (size_t)(rnd() * (p.points.size() - 2)), p.points.size() - 2);
            on.push_back(random_in_triangle({p.points[0], p.points[j], p.points[j + 1]}, rnd));
        }
        for (auto &q : on)
            for (double side : {0.03, -0.03}) {
                V3 x = q + nrm * side;
                int c = cluster_of(x);
                if (c >= 0 && (c == p.front || c == p.back)) gates[(size_t)c].push_back(x);
            }
    }

    std::vector<std::vector<char>> next((size_t)nc, std::vector<char>((size_t)nc, 0));
    for (auto &p : ps)
        if (p.front >= 0 && p.back >= 0 && p.front < nc && p.back < nc) next[(size_t)p.front][(size_t)p.back] = next[(size_t)p.back][(size_t)p.front] = 1;
    for (auto &row : sees) std::fill(row.begin(), row.end(), 0);
    std::atomic<int> row_next{0};
    std::atomic<long long> rays{0};
    auto work = [&]() {
        std::vector<int> seen(tri.size(), 0);
        int stamp = 0;
        for (int a; (a = row_next++) < nc;) {
            auto &row = sees[(size_t)a];
            row[(size_t)a] = 1;
            if (eyes[(size_t)a].empty()) {   // (nowhere an eye can be found: it may see anything)
                std::fill(row.begin(), row.end(), 1);
                continue;
            }
            for (int c = 0; c < nc; c++) {
                if (c == a || next[(size_t)a][(size_t)c]) { row[(size_t)c] = 1; continue; }
                if (row[(size_t)c]) continue;   // (on the way to another already)
                auto &E = eyes[(size_t)a], &T = targets[(size_t)c], &G = gates[(size_t)c];
                if (T.empty() && G.empty()) { row[(size_t)c] = 1; continue; }
                Rng pr((uint64_t)a * 131071 + (uint64_t)c);
                long long tries = std::min<long long>((long long)E.size() * (long long)(T.size() + G.size()), o.rays_per_pair);
                for (long long k = 0; k < tries; k++) {
                    // (every other ray to a portal)
                    const std::vector<V3> &to = G.empty() || (!T.empty() && (k & 1)) ? T : G;
                    const V3 &e = E[(size_t)(pr() * E.size()) % E.size()], &q = to[(size_t)(pr() * to.size()) % to.size()];
                    if (++stamp == 0x7FFFFFFF) { std::fill(seen.begin(), seen.end(), 0); stamp = 1; }
                    rays++;
                    if (grid.blocked(e, q, seen, stamp)) continue;
                    // Seen: so is every cluster on the way (the engine goes through each to get there).
                    if (!sight_line(b, cl, e, q, [&](int k) { if (k >= 0 && k < nc) row[(size_t)k] = 1; })) continue;
                    row[(size_t)c] = 1;
                    break;
                }
            }
        }
    };
    unsigned threads = std::max(1u, std::min(16u, std::thread::hardware_concurrency()));
    std::vector<std::thread> pool;
    for (unsigned i = 1; i < threads; i++) pool.emplace_back(work);
    work();
    for (auto &th : pool) th.join();
    // A margin: what's next to a seen cluster is seen too (a narrow line of sight the rays didn't find, at the edge
    // of what they did).
    for (int ring = 0; ring < o.margin; ring++) {
        std::vector<std::vector<char>> grown = sees;
        for (int a = 0; a < nc; a++)
            for (int c = 0; c < nc; c++)
                if (sees[(size_t)a][(size_t)c])
                    for (int d = 0; d < nc; d++)
                        if (next[(size_t)c][(size_t)d]) grown[(size_t)a][(size_t)d] = 1;
        sees.swap(grown);
    }
    if (getenv("HMP_OCC_CHECK")) {   // (test: fresh eyes and surface points; a clear ray between clusters marked hidden)
        Rng q(77);
        std::vector<int> seen(tri.size(), 0);
        int stamp = 0, clear = 0, bad = 0;
        std::set<std::pair<int, int>> badpairs;
        std::vector<int> floors;
        for (size_t i = 0; i < tri.size(); i++) if (nf[i][2] >= 0.35) floors.push_back((int)i);
        int checks = atoi(getenv("HMP_OCC_CHECK"));
        for (int k = 0; k < checks && !floors.empty(); k++) {
            V3 foot = random_in_triangle(tri[(size_t)floors[(size_t)(q() * floors.size()) % floors.size()]], q) + V3{0, 0, 0.02};
            V3 e = foot + V3{0, 0, 0.15 + q() * (o.eye_height - 0.15)};
            int ce = cluster_of(e);
            if (ce < 0 || !open_between(b, foot, e)) continue;
            size_t ti = (size_t)(q() * tri.size()) % tri.size();
            if (len(nf[ti]) == 0) continue;
            V3 t = random_in_triangle(tri[ti], q) + nf[ti] * 0.03;
            int ct = cluster_of(t);
            if (ct < 0 || ct == ce) continue;
            if (grid.blocked(e, t, seen, ++stamp) || !sight_line(b, cl, e, t, [](int) {})) continue;
            clear++;
            if (!sees[(size_t)ce][(size_t)ct]) {
                bad++; badpairs.insert({ce, ct});
                if (bad <= 12) fprintf(stderr, "  %d->%d eye (%.2f %.2f %.2f) to (%.2f %.2f %.2f) open %d len %.1f eyes %zu targets %zu gates %zu\n", ce, ct, e[0], e[1], e[2], t[0], t[1], t[2],
                                       (int)open_between(b, e, t), len(t - e), eyes[(size_t)ce].size(), targets[(size_t)ct].size(), gates[(size_t)ct].size());
            }
        }
        fprintf(stderr, "occlusion check: %d clear rays between clusters, %d to a hidden one (%zu pairs)\n", clear, bad, badpairs.size());
    }
    if (stats) {
        stats->pairs = nc * (nc - 1);
        stats->hidden = 0;
        for (int a = 0; a < nc; a++)
            for (int c = 0; c < nc; c++)
                if (a != c && !sees[(size_t)a][(size_t)c]) stats->hidden++;
        stats->rays = rays;
    }
    return sees;
}

// Grid portals for open space with no rooms to find: each leaf goes to the square of a grid over the ground its
// middle is in (within its own cluster with keep), the squares as big as they need to be to stay in the engine's
// limits. The boundaries are the leaves' own faces (the level's geometry and collision stay as they are).
static bool grid_clusters(const Leaves &L, const std::vector<std::array<V3, 3>> &tri, const std::vector<V3> &nf, bool keep, int want,
                   std::vector<int> &cl, double *cell_out) {
    std::vector<V3> mid((size_t)L.count, V3{0, 0, 0});
    std::vector<int> cnt((size_t)L.count, 0);
    for (auto &p : L.portals) {
        V3 m{0, 0, 0};
        for (auto &q : p.points) m = m + q;
        if (p.points.empty()) continue;
        m = m * (1.0 / p.points.size());
        for (int s : {p.front, p.back})
            if (s >= 0 && s < L.count) { mid[(size_t)s] = mid[(size_t)s] + m; cnt[(size_t)s]++; }
    }
    for (int i = 0; i < L.count; i++)
        if (cnt[(size_t)i]) mid[(size_t)i] = mid[(size_t)i] * (1.0 / cnt[(size_t)i]);
    // The ground: where the floors are.
    double lo[2] = {1e30, 1e30}, hi[2] = {-1e30, -1e30};
    for (size_t i = 0; i < tri.size(); i++) {
        if (nf[i][2] < 0.35) continue;
        for (auto &p : tri[i])
            for (int k = 0; k < 2; k++) { lo[k] = std::min(lo[k], p[k]); hi[k] = std::max(hi[k], p[k]); }
    }
    if (lo[0] >= hi[0] || lo[1] >= hi[1]) return false;
    double w = hi[0] - lo[0], h = hi[1] - lo[1];
    double cell = std::max(3.0, std::sqrt(w * h / std::max(2, want)));
    for (int round = 0; round < 40; round++, cell *= 1.2) {
        int nx = std::max(1, (int)std::ceil(w / cell)), ny = std::max(1, (int)std::ceil(h / cell));
        if (nx * ny < 2) return false;
        std::map<std::tuple<int, int, int>, int> id;
        cl.assign((size_t)L.count, -1);
        for (int i = 0; i < L.count; i++) {
            int own = i < (int)L.cluster.size() ? L.cluster[(size_t)i] : 0;
            if (own < 0) continue;
            int x = cnt[(size_t)i] ? std::clamp((int)((mid[(size_t)i][0] - lo[0]) / cell), 0, nx - 1) : 0;
            int y = cnt[(size_t)i] ? std::clamp((int)((mid[(size_t)i][1] - lo[1]) / cell), 0, ny - 1) : 0;
            auto key = std::make_tuple(keep ? own : 0, x, y);
            auto it = id.find(key);
            if (it == id.end()) it = id.emplace(key, (int)id.size()).first;
            cl[(size_t)i] = it->second;
        }
        int clusters = (int)id.size();
        if (clusters > 120) continue;
        std::vector<ClusterPortal> ps;
        cluster_portals(L, cl, ps);
        std::vector<int> per((size_t)clusters, 0);
        for (auto &p : ps) { per[(size_t)p.front]++; per[(size_t)p.back]++; }
        int most = 0;
        for (int c : per) most = std::max(most, c);
        if (ps.size() > 480 || most > 120) continue;
        if (clusters < 2 || ps.empty()) return false;
        if (cell_out) *cell_out = cell;
        return true;
    }
    return false;
}

// A cluster's subclusters, as `pcs`.
static void write_pieces(std::vector<tagfile::TagNode> &subs, int sub_sid, const std::vector<Piece> &pcs) {
    subs.clear();
    for (auto &pc : pcs) {
        tagfile::TagNode sn = tagfile::new_node(sub_sid);
        const char *ax[3] = {"world bounds x", "world bounds y", "world bounds z"};
        for (int a = 0; a < 3; a++) {
            tagfile::set_num(sn, ax[a], pc.lo[(size_t)a], 0);
            tagfile::set_num(sn, ax[a], pc.hi[(size_t)a], 1);
        }
        std::vector<tagfile::TagNode> *si = tagfile::block(sn, "surface indices");
        int isid = tagfile::block_struct(sn, "surface indices");
        for (int sfc : pc.s) {
            tagfile::TagNode x = tagfile::new_node(isid);
            tagfile::set_num(x, "index", sfc);
            si->push_back(std::move(x));
        }
        subs.push_back(std::move(sn));
    }
}

ChunkResult rechunk(const fs::path &file, int most, const PlayArea &area) {
    ChunkResult r;
    std::string before_bytes;
    {
        std::ifstream f(file, std::ios::binary);
        before_bytes.assign(std::istreambuf_iterator<char>(f), {});
    }
    tagfile::EditTag et;
    tagfile::Tag rt;
    std::vector<std::array<V3, 3>> tri;
    if (!et.load(file) || !rt.load(file) || !load_triangles(rt.root(), tri)) { r.why = "couldn't be read"; return r; }
    std::vector<tagfile::TagNode> *clusters = tagfile::block(et.root(), "clusters");
    if (!clusters || clusters->empty()) { r.why = "has no clusters"; return r; }
    int sub_sid = tagfile::block_struct((*clusters)[0], "subclusters");
    for (auto &cn : *clusters) {
        std::vector<tagfile::TagNode> *subs = tagfile::block(cn, "subclusters");
        if (!subs || subs->empty()) continue;
        r.before += (int)subs->size();
        // (its surfaces: each once, as the subclusters have them)
        std::vector<int> mine;
        std::set<int> have;
        for (auto &sn : *subs)
            if (std::vector<tagfile::TagNode> *si = tagfile::block(sn, "surface indices"))
                for (auto &x : *si) {
                    long long v = (long long)tagfile::get_num(x, "index");
                    if (v >= 0 && v < (long long)tri.size() && have.insert((int)v).second) mine.push_back((int)v);
                }
        std::sort(mine.begin(), mine.end());
        std::vector<Piece> pcs;
        pieces(mine, tri, (size_t)most, pcs);
        if (pcs.size() > 4096) { r.after += (int)subs->size(); continue; }   // (the engine's most per cluster)
        write_pieces(*subs, sub_sid, pcs);
        r.after += (int)pcs.size();
    }
    if (r.after <= r.before) { r.why = "is in small enough pieces already"; return r; }
    Drawn d0, d1;
    if (!estimate(file, Arrangement::Own, nullptr, nullptr, d0, area)) { r.why = "couldn't be measured"; return r; }
    if (!et.save(file)) { r.why = "couldn't be saved"; return r; }
    if (!estimate(file, Arrangement::Own, nullptr, nullptr, d1, area) || d1.mean >= d0.mean) {
        std::ofstream(file, std::ios::binary | std::ios::trunc) << before_bytes;
        r.why = "draws no less in smaller pieces";
        return r;
    }
    r.changed = true;
    r.drawn_before = d0.mean;
    r.drawn_after = d1.mean;
    r.high_before = d0.high;
    r.high_after = d1.high;
    r.bytes = (long long)(r.after - r.before) * 0x24;
    r.original = std::move(before_bytes);
    return r;
}

Result add_portals(const fs::path &file, const Options &options) {
    using tagfile::TagNode;
    Result r;
    // A level with one cluster; or, with options.replan, one with clusters of its own: those are divided further
    // (each new cluster keeps its own cluster's sky, fog, sound and weather), when that draws less than its portals.
    tagfile::EditTag et;
    if (!et.load(file)) { r.why = "couldn't be read"; return r; }
    TagNode &root = et.root();
    std::vector<TagNode> *clusters = tagfile::block(root, "clusters"), *cportals = tagfile::block(root, "cluster portals"),
                         *leaves = tagfile::block(root, "leaves"), *leaf_surfaces = tagfile::block(root, "leaf surfaces"),
                         *markers = tagfile::block(root, "lens flare markers");
    if (!clusters || !cportals || !leaves || !leaf_surfaces || !markers) { r.why = "couldn't be read"; return r; }
    r.clusters_before = (int)clusters->size();
    r.portals_before = (int)cportals->size();
    if (clusters->empty()) { r.why = "has no clusters"; return r; }
    const bool replan = clusters->size() > 1;
    Options o = options;
    o.keep_clusters = replan;
    tagfile::Tag rt;
    Bsp b;
    std::vector<std::array<V3, 3>> tri;
    if (!rt.load(file) || !load_bsp(rt.root(), b, nullptr) || !load_triangles(rt.root(), tri)) { r.why = "couldn't be read"; return r; }
    std::vector<V3> pn;
    std::vector<double> pd;
    for (auto &p : b.planes) { pn.push_back(p.n); pd.push_back(p.d); }
    // What the map's own visibility data says (divided clusters: a new one sees what its own cluster saw).
    std::string old_pvs = tagfile::data(root, "cluster data") ? *tagfile::data(root, "cluster data") : std::string();
    size_t old_n = clusters->size(), old_row = (old_n + 31) / 32 * 4;
    auto old_sees = [&](int a, int c) {
        if (!replan || old_pvs.size() < old_n * old_row) return true;
        return ((unsigned char)old_pvs[(size_t)a * old_row + (size_t)c / 8] >> (c % 8) & 1) != 0;
    };
    Occlusion occ;
    occ.see_through = options.see_through;
    occ.cameras = options.cameras;
    occ.flying = options.flying;
    // Worth it? What the engine would draw from where players are, as it is and with.
    Drawn before, after;
    if (!estimate(file, replan ? Arrangement::Own : Arrangement::None, nullptr, nullptr, before, options.area, nullptr, options.chunk)) {
        r.why = "couldn't be measured";
        return r;
    }
    r.drawn_before = before.median;
    r.drawn_high_before = before.high;

    Leaves L;
    std::vector<int> cl;
    std::vector<ClusterPortal> ps;
    std::vector<int> parent;
    std::vector<std::vector<char>> sees;
    int nc = 0;
    // One arrangement (each leaf's cluster): its portals, visibility and what it draws. "": it's worth it.
    auto attempt = [&](const Leaves &LL, const std::vector<int> &c_in) -> std::string {
        int n = 0;
        for (int c : c_in) n = std::max(n, c + 1);
        if (n < 2) return "has no rooms worth keeping apart";
        if (replan && n <= (int)old_n) return "has no clusters worth dividing further";
        if (n > 120) return "would need more clusters than the engine draws";
        // Each new cluster's own (the map's) cluster: its settings, and which clusters it can see.
        std::vector<int> par((size_t)n, 0);
        for (size_t i = 0; i < c_in.size() && i < LL.cluster.size(); i++)
            if (c_in[i] >= 0 && c_in[i] < n) par[(size_t)c_in[i]] = std::clamp(LL.cluster[i], 0, (int)old_n - 1);
        std::vector<ClusterPortal> pl;
        cluster_portals(LL, c_in, pl, &pn, &pd);
        if (pl.empty()) return "has no rooms worth keeping apart";
        // Each portal's sides as the tree has them just off its middle (a sliver of a portal can come out turned around).
        for (auto &p : pl) {
            if (p.plane < 0 || p.plane >= (int)b.planes.size() || p.points.empty()) continue;
            V3 c{0, 0, 0};
            for (auto &q : p.points) c = c + q;
            c = c * (1.0 / p.points.size());
            const V3 &nn = b.planes[(size_t)p.plane].n;
            for (double e : {0.01, 0.03, 0.1}) {
                int lm = b.leaf_at(c - nn * e), lp = b.leaf_at(c + nn * e);
                int cm = lm >= 0 && lm < (int)c_in.size() ? c_in[(size_t)lm] : -1, cp = lp >= 0 && lp < (int)c_in.size() ? c_in[(size_t)lp] : -1;
                if (cm == p.front && cp == p.back) break;
                if (cm == p.back && cp == p.front) { std::swap(p.front, p.back); break; }
            }
        }
        std::vector<std::vector<char>> sv((size_t)n, std::vector<char>((size_t)n, 1));
        OcclusionStats stats;
        if (options.occlude) sv = occlusion(file, LL, c_in, pl, occ, &stats);
        int hidden = 0;
        for (int a = 0; a < n; a++)
            for (int c = 0; c < n; c++) {
                if (!old_sees(par[(size_t)a], par[(size_t)c])) sv[(size_t)a][(size_t)c] = 0;
                if (a != c && !sv[(size_t)a][(size_t)c]) hidden++;
            }
        Drawn d;
        if (!estimate(file, Arrangement::Given, &c_in, &pl, d, options.area, &sv, options.chunk)) return "couldn't be measured";
        if (getenv("HMP_PORTALS_DEBUG"))
            fprintf(stderr, "arrangement: %d clusters, %zu portals, %d of %d pairs hidden; drawn %.0f (mean %.0f, high %.0f) against %.0f (%.0f, %.0f)\n", n,
                    pl.size(), hidden, n * (n - 1), d.median, d.mean, d.high, before.median, before.mean, before.high);
        r.drawn_after = d.median;
        r.drawn_high_after = d.high;
        if (d.median > before.median * (1 - options.min_gain) && d.mean > before.mean * (1 - options.min_gain))
            return replan ? "draws about as little with its own portals" : "is open enough that portals wouldn't save much";
        L = LL;
        cl = c_in;
        ps = std::move(pl);
        parent = std::move(par);
        sees = std::move(sv);
        nc = n;
        after = d;
        r.pairs = n * (n - 1);
        r.hidden = hidden;
        return "";
    };
    std::string why = "already has portals";
    if (!replan || options.replan) {
        Leaves LL;
        std::vector<int> c_in;
        std::string rep;
        why = plan(file, o, LL, c_in, &rep) ? attempt(LL, c_in) : rep;
    }
    // No rooms (or none worth it): a grid.
    if (!why.empty() && options.grid && (!replan || old_n <= 8 || options.replan)) {   // (a level of many clusters: portaled already)
        Leaves LL;
        std::vector<int> g;
        double cell = 0;
        std::string w;
        if (!leaf_portals(file, LL, &w, options.see_through)) w = "couldn't be read";
        else if (!grid_clusters(LL, tri, front_normals(b, tri), replan, options.grid_cells + (replan ? (int)old_n : 0), g, &cell))
            w = "would need more clusters or portals than the engine draws (or has no ground)";
        else w = attempt(LL, g);
        if (w.empty()) {
            r.grid = true;
            r.grid_cell = cell;
            r.rooms_why = why;
            why.clear();
        } else {
            why += "; nor squares of open ground: it " + w;
        }
    }
    if (!why.empty()) { r.why = why; return r; }

    // Each cluster's surfaces: those its leaves list.
    std::vector<std::vector<int>> surf((size_t)nc);
    {
        std::vector<std::vector<char>> in((size_t)nc, std::vector<char>(tri.size(), 0));
        for (size_t i = 0; i < leaves->size() && i < cl.size(); i++) {
            int c = cl[i];
            long long first = (long long)tagfile::get_num((*leaves)[i], "surface references"),
                      n = (long long)tagfile::get_num((*leaves)[i], "surface reference count");
            for (long long k = first; k < first + n && k >= 0 && k < (long long)leaf_surfaces->size(); k++) {
                long long sfc = (long long)tagfile::get_num((*leaf_surfaces)[(size_t)k], "surface");
                if (sfc < 0 || sfc >= (long long)tri.size() || in[(size_t)c][(size_t)sfc]) continue;
                in[(size_t)c][(size_t)sfc] = 1;
                surf[(size_t)c].push_back((int)sfc);
            }
        }
    }
    // Lens flare markers, by the cluster they're in (each cluster's are one run).
    // (A point on a wall may be just inside it: then a little way out, toward where it faces, or any way.)
    auto cluster_at = [&](V3 p, V3 dir) {
        double dl = len(dir);
        if (dl > 1e-9) dir = dir * (1.0 / dl);
        std::vector<V3> tries{p, p + dir * 0.05, p + dir * 0.25};
        for (double e : {0.05, 0.25})
            for (int k = 0; k < 3; k++)
                for (double sg : {1.0, -1.0}) {
                    V3 q = p;
                    q[(size_t)k] += e * sg;
                    tries.push_back(q);
                }
        for (auto &q : tries) {
            int leaf = b.leaf_at(q);
            if (leaf >= 0 && leaf < (int)cl.size()) return cl[(size_t)leaf];
        }
        return 0;
    };
    std::vector<int> marker_cluster(markers->size(), 0);
    for (size_t i = 0; i < markers->size(); i++) {
        TagNode &m = (*markers)[i];
        V3 p{tagfile::get_num(m, "position", 0), tagfile::get_num(m, "position", 1), tagfile::get_num(m, "position", 2)};
        V3 d{tagfile::get_num(m, "direction i component"), tagfile::get_num(m, "direction j component"),
             tagfile::get_num(m, "direction k component")};
        marker_cluster[i] = cluster_at(p, d);
    }
    std::vector<size_t> marker_order(markers->size());
    for (size_t i = 0; i < marker_order.size(); i++) marker_order[i] = i;
    std::stable_sort(marker_order.begin(), marker_order.end(), [&](size_t x, size_t y) { return marker_cluster[x] < marker_cluster[y]; });
    std::vector<TagNode> new_markers;
    for (size_t i : marker_order) new_markers.push_back((*markers)[i]);

    // The clusters: their own (the map's) cluster's settings (sky, fog, sound, weather...) for each.
    const std::vector<TagNode> old_clusters = *clusters;
    int sub_sid = tagfile::block_struct(old_clusters[0], "subclusters");
    std::vector<TagNode> new_clusters;
    for (int c = 0; c < nc; c++) {
        TagNode cn = old_clusters[(size_t)parent[(size_t)c]];
        std::vector<TagNode> *subs = tagfile::block(cn, "subclusters");
        if (!subs) { r.why = "couldn't be read"; return r; }
        subs->clear();
        // Subclusters: the cluster's surfaces in pieces near each other (pieces()).
        std::vector<int> mine = surf[(size_t)c];
        std::sort(mine.begin(), mine.end());
        std::vector<Piece> pcs;
        pieces(mine, tri, (size_t)options.chunk, pcs);
        write_pieces(*subs, sub_sid, pcs);
        if (std::vector<TagNode> *csi = tagfile::block(cn, "surface indices")) csi->clear();
        // Mirrors: each in the cluster it's in.
        if (std::vector<TagNode> *mir = tagfile::block(cn, "mirrors")) {
            std::vector<TagNode> keep;
            for (TagNode &m : *mir) {
                std::vector<TagNode> *mv = tagfile::block(m, "vertices");
                V3 mc{0, 0, 0};
                int k = 0;
                if (mv)
                    for (TagNode &v : *mv) {
                        for (int j = 0; j < 3; j++) mc[(size_t)j] += tagfile::get_num(v, "point", j);
                        k++;
                    }
                if (k) mc = mc * (1.0 / k);
                V3 mn{tagfile::get_num(m, "plane", 0), tagfile::get_num(m, "plane", 1), tagfile::get_num(m, "plane", 2)};
                if (cluster_at(mc, mn) == c) keep.push_back(m);
            }
            *mir = std::move(keep);
        }
        std::vector<TagNode> *cpi = tagfile::block(cn, "portals");
        int pisid = tagfile::block_struct(cn, "portals");
        if (!cpi) { r.why = "couldn't be read"; return r; }
        cpi->clear();
        for (size_t k = 0; k < ps.size(); k++)
            if (ps[k].front == c || ps[k].back == c) {
                TagNode x = tagfile::new_node(pisid);
                tagfile::set_num(x, "portal", (double)k);
                cpi->push_back(std::move(x));
            }
        int first = -1, count = 0;
        for (size_t i = 0; i < marker_order.size(); i++)
            if (marker_cluster[marker_order[i]] == c) { if (first < 0) first = (int)i; count++; }
        tagfile::set_num(cn, "first lens flare marker index", first < 0 ? 0 : first);
        tagfile::set_num(cn, "lens flare marker count", count);
        new_clusters.push_back(std::move(cn));
    }

    // The portals.
    int cp_sid = tagfile::block_struct(root, "cluster portals");
    std::vector<TagNode> new_portals;
    for (auto &p : ps) {
        TagNode x = tagfile::new_node(cp_sid);
        tagfile::set_num(x, "front cluster", p.front);
        tagfile::set_num(x, "back cluster", p.back);
        tagfile::set_num(x, "plane index", p.plane);
        V3 c{0, 0, 0};
        for (auto &q : p.points) c = c + q;
        c = c * (1.0 / p.points.size());
        double rad = 0;
        for (auto &q : p.points) rad = std::max(rad, len(q - c));
        for (int k = 0; k < 3; k++) tagfile::set_num(x, "centroid", c[(size_t)k], k);
        tagfile::set_num(x, "bounding radius", rad);
        std::vector<TagNode> *vs = tagfile::block(x, "vertices");
        int vsid = tagfile::block_struct(x, "vertices");
        for (auto &q : p.points) {
            TagNode v = tagfile::new_node(vsid);
            for (int k = 0; k < 3; k++) tagfile::set_num(v, "point", q[(size_t)k], k);
            vs->push_back(std::move(v));
        }
        new_portals.push_back(std::move(x));
    }

    // Leaves, visibility (which clusters each can see at all: occlusion(), and its own cluster's say), and sound:
    // how far apart two clusters are through the portals (a byte each pair: 1/127 of 256 units a step; 0xFF can't be
    // reached).
    for (size_t i = 0; i < leaves->size() && i < cl.size(); i++) tagfile::set_num((*leaves)[i], "cluster", cl[i]);
    size_t row = ((size_t)nc + 31) / 32 * 4;
    std::string pvs((size_t)nc * row, '\0');
    for (int a = 0; a < nc; a++)
        for (int c = 0; c < nc; c++)
            if (sees[(size_t)a][(size_t)c])
                pvs[(size_t)a * row + (size_t)c / 8] |= (char)(1 << (c % 8));   // (little-endian words)
    std::vector<std::vector<int>> of((size_t)nc);
    for (size_t k = 0; k < ps.size(); k++) { of[(size_t)ps[k].front].push_back((int)k); of[(size_t)ps[k].back].push_back((int)k); }
    std::vector<V3> pc;
    for (auto &p : ps) {
        V3 c{0, 0, 0};
        for (auto &q : p.points) c = c + q;
        pc.push_back(c * (1.0 / p.points.size()));
    }
    std::string pas((size_t)nc * (nc - 1) / 2, '\0');
    for (int a = 0; a < nc; a++) {
        std::vector<double> d(ps.size(), 1e30);
        std::vector<std::pair<double, int>> heap;
        for (int k : of[(size_t)a]) { d[(size_t)k] = 0; heap.push_back({0.0, k}); }
        std::make_heap(heap.begin(), heap.end(), std::greater<>());
        while (!heap.empty()) {
            std::pop_heap(heap.begin(), heap.end(), std::greater<>());
            auto [dd, k] = heap.back();
            heap.pop_back();
            if (dd > d[(size_t)k]) continue;
            for (int c2 : {ps[(size_t)k].front, ps[(size_t)k].back})
                for (int j : of[(size_t)c2]) {
                    double nd = dd + len(pc[(size_t)k] - pc[(size_t)j]);
                    if (nd < d[(size_t)j]) { d[(size_t)j] = nd; heap.push_back({nd, j}); std::push_heap(heap.begin(), heap.end(), std::greater<>()); }
                }
        }
        for (int c = a + 1; c < nc; c++) {
            double best = 1e30;
            for (int k : of[(size_t)c]) best = std::min(best, d[(size_t)k]);
            unsigned char e = best >= 1e29 ? 0xFF : (unsigned char)std::min(127.0, std::round(best * 127.0 / 256.0));
            pas[(size_t)a * (nc - 1) - (size_t)a * (a + 1) / 2 + (size_t)c - 1] = (char)e;
        }
    }
    std::string *cd = tagfile::data(root, "cluster data"), *sd = tagfile::data(root, "sound pas data");
    if (!cd || !sd) { r.why = "couldn't be read"; return r; }
    *cd = pvs;
    *sd = pas;
    *clusters = std::move(new_clusters);
    *cportals = std::move(new_portals);
    *markers = std::move(new_markers);
    if (!et.save(file)) { r.why = "couldn't be saved"; return r; }
    r.changed = true;
    r.clusters_after = nc;
    r.portals_after = (int)ps.size();
    return r;
}

Result merge_clusters(const fs::path &file, int mode) {
    using tagfile::TagNode;
    Result r;
    tagfile::EditTag et;
    if (!et.load(file)) { r.why = "couldn't be read"; return r; }
    TagNode &root = et.root();
    std::vector<TagNode> *clusters = tagfile::block(root, "clusters"), *cportals = tagfile::block(root, "cluster portals"),
                         *leaves = tagfile::block(root, "leaves"), *markers = tagfile::block(root, "lens flare markers");
    std::string *cd = tagfile::data(root, "cluster data"), *sd = tagfile::data(root, "sound pas data");
    if (!clusters || !cportals || !leaves || !markers || !cd || !sd) { r.why = "couldn't be read"; return r; }
    const int on = (int)clusters->size();
    r.clusters_before = on;
    r.portals_before = (int)cportals->size();
    if (on < 2) { r.why = "has one cluster"; return r; }
    // Which old clusters become one (union-find; the lowest old index is each new cluster's settings).
    std::vector<int> par((size_t)on);
    for (int i = 0; i < on; i++) par[(size_t)i] = i;
    std::function<int(int)> find = [&](int x) { return par[(size_t)x] == x ? x : par[(size_t)x] = find(par[(size_t)x]); };
    auto unite = [&](int a, int b) {
        a = find(a), b = find(b);
        if (a != b) par[(size_t)std::max(a, b)] = std::min(a, b);
    };
    auto same = [&](int a, int b) {
        for (const char *f : {"sky", "fog", "background sound", "sound environment", "weather"})
            if (tagfile::get_num((*clusters)[(size_t)a], f) != tagfile::get_num((*clusters)[(size_t)b], f)) return false;
        return true;
    };
    for (auto &p : *cportals) {
        int a = (int)tagfile::get_num(p, "front cluster"), b = (int)tagfile::get_num(p, "back cluster");
        if (a < 0 || b < 0 || a >= on || b >= on) continue;
        if (mode == 2 || same(a, b)) unite(a, b);
    }
    if (mode == 2)
        for (int i = 1; i < on; i++) unite(0, i);   // (one not reached by a portal too)
    std::vector<int> to((size_t)on, -1), rep;
    for (int i = 0; i < on; i++)
        if (find(i) == i) { to[(size_t)i] = (int)rep.size(); rep.push_back(i); }
    for (int i = 0; i < on; i++) to[(size_t)i] = to[(size_t)find(i)];
    const int nc = (int)rep.size();
    if (nc == on) { r.why = "has no neighbouring clusters alike"; return r; }
    // The portals left: the level's own between two new clusters.
    std::vector<TagNode> new_portals;
    std::vector<int> pf, pb;
    std::vector<V3> pc;
    for (auto &p : *cportals) {
        int a = (int)tagfile::get_num(p, "front cluster"), b = (int)tagfile::get_num(p, "back cluster");
        if (a < 0 || b < 0 || a >= on || b >= on || to[(size_t)a] == to[(size_t)b]) continue;
        TagNode x = p;
        tagfile::set_num(x, "front cluster", to[(size_t)a]);
        tagfile::set_num(x, "back cluster", to[(size_t)b]);
        pf.push_back(to[(size_t)a]);
        pb.push_back(to[(size_t)b]);
        pc.push_back({tagfile::get_num(p, "centroid", 0), tagfile::get_num(p, "centroid", 1), tagfile::get_num(p, "centroid", 2)});
        new_portals.push_back(std::move(x));
    }
    // Lens flare markers: each cluster's are one run.
    std::vector<int> marker_cluster(markers->size(), 0);
    for (int c = 0; c < on; c++) {
        long long first = (long long)tagfile::get_num((*clusters)[(size_t)c], "first lens flare marker index"),
                  count = (long long)tagfile::get_num((*clusters)[(size_t)c], "lens flare marker count");
        for (long long k = first; k < first + count && k >= 0 && k < (long long)markers->size(); k++) marker_cluster[(size_t)k] = to[(size_t)c];
    }
    std::vector<size_t> order(markers->size());
    for (size_t i = 0; i < order.size(); i++) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](size_t x, size_t y) { return marker_cluster[x] < marker_cluster[y]; });
    std::vector<TagNode> new_markers;
    for (size_t i : order) new_markers.push_back((*markers)[i]);
    // The clusters: each its first old one's settings, with all of its old ones' subclusters, surfaces, mirrors and
    // predicted resources, and the portals left that touch it.
    const std::vector<TagNode> old = *clusters;
    std::vector<TagNode> out;
    for (int c = 0; c < nc; c++) {
        TagNode cn = old[(size_t)rep[(size_t)c]];
        for (const char *blk : {"subclusters", "surface indices", "mirrors", "predicted resources"}) {
            std::vector<TagNode> *dst = tagfile::block(cn, blk);
            if (!dst) continue;
            dst->clear();
            for (int o = 0; o < on; o++)
                if (to[(size_t)o] == c)
                    if (const std::vector<TagNode> *src = tagfile::block(const_cast<TagNode &>(old[(size_t)o]), blk))
                        dst->insert(dst->end(), src->begin(), src->end());
        }
        std::vector<TagNode> *cpi = tagfile::block(cn, "portals");
        int pisid = tagfile::block_struct(cn, "portals");
        if (!cpi) { r.why = "couldn't be read"; return r; }
        cpi->clear();
        for (size_t k = 0; k < pf.size(); k++)
            if (pf[k] == c || pb[k] == c) {
                TagNode x = tagfile::new_node(pisid);
                tagfile::set_num(x, "portal", (double)k);
                cpi->push_back(std::move(x));
            }
        int first = -1, count = 0;
        for (size_t i = 0; i < order.size(); i++)
            if (marker_cluster[order[i]] == c) { if (first < 0) first = (int)i; count++; }
        tagfile::set_num(cn, "first lens flare marker index", first < 0 ? 0 : first);
        tagfile::set_num(cn, "lens flare marker count", count);
        out.push_back(std::move(cn));
    }
    // Leaves; visibility (a new cluster sees what any of its old ones saw); sound: how far apart two clusters are
    // through the portals (a byte a pair: 1/127 of 256 units a step; 0xFF unreachable).
    for (auto &l : *leaves) {
        int c = (int)tagfile::get_num(l, "cluster");
        if (c >= 0 && c < on) tagfile::set_num(l, "cluster", to[(size_t)c]);
    }
    const size_t orow = ((size_t)on + 31) / 32 * 4, row = ((size_t)nc + 31) / 32 * 4;
    std::string pvs((size_t)nc * row, '\0');
    for (int a = 0; a < on; a++)
        for (int c = 0; c < on; c++) {
            bool sees = cd->size() < (size_t)on * orow || ((unsigned char)(*cd)[(size_t)a * orow + (size_t)c / 8] >> (c % 8) & 1);
            int na = to[(size_t)a], ncl = to[(size_t)c];
            if (sees || na == ncl) pvs[(size_t)na * row + (size_t)ncl / 8] |= (char)(1 << (ncl % 8));
        }
    std::vector<std::vector<int>> of((size_t)nc);
    for (size_t k = 0; k < pf.size(); k++) { of[(size_t)pf[k]].push_back((int)k); of[(size_t)pb[k]].push_back((int)k); }
    std::string pas((size_t)nc * (nc - 1) / 2, '\0');
    for (int a = 0; a < nc; a++) {
        std::vector<double> d(pf.size(), 1e30);
        std::vector<std::pair<double, int>> heap;
        for (int k : of[(size_t)a]) { d[(size_t)k] = 0; heap.push_back({0.0, k}); }
        std::make_heap(heap.begin(), heap.end(), std::greater<>());
        while (!heap.empty()) {
            std::pop_heap(heap.begin(), heap.end(), std::greater<>());
            auto [dd, k] = heap.back();
            heap.pop_back();
            if (dd > d[(size_t)k]) continue;
            for (int c2 : {pf[(size_t)k], pb[(size_t)k]})
                for (int j : of[(size_t)c2]) {
                    double nd = dd + len(pc[(size_t)k] - pc[(size_t)j]);
                    if (nd < d[(size_t)j]) { d[(size_t)j] = nd; heap.push_back({nd, j}); std::push_heap(heap.begin(), heap.end(), std::greater<>()); }
                }
        }
        for (int c = a + 1; c < nc; c++) {
            double best = 1e30;
            for (int k : of[(size_t)c]) best = std::min(best, d[(size_t)k]);
            unsigned char e = best >= 1e29 ? 0xFF : (unsigned char)std::min(127.0, std::round(best * 127.0 / 256.0));
            pas[(size_t)a * (nc - 1) - (size_t)a * (a + 1) / 2 + (size_t)c - 1] = (char)e;
        }
    }
    *cd = pvs;
    *sd = pas;
    *clusters = std::move(out);
    *cportals = std::move(new_portals);
    *markers = std::move(new_markers);
    if (!et.save(file)) { r.why = "couldn't be saved"; return r; }
    r.changed = true;
    r.clusters_after = nc;
    r.portals_after = (int)pf.size();
    return r;
}

WaterResult water_volumes(const fs::path &bsp_file, const fs::path &scenario,
                          const std::function<bool(const std::string &)> &is_water, bool write) {
    WaterResult res;
    // The volumes (as the engine tests a trigger volume: PlayArea::Box).
    struct Vol { std::string name, suffix; PlayArea::Box box; V3 lo{}, hi{}, mid{}; };
    std::vector<Vol> vols;
    {
        tagfile::Tag t;
        if (!t.load(scenario)) { res.why = "its scenario can't be read"; return res; }
        tagfile::Block tv = t.root().block("trigger volumes");
        for (size_t i = 0; i < tv.size(); i++) {
            std::string name = tv[i].str("name"), low = name;
            for (auto &ch : low) ch = (char)std::tolower((unsigned char)ch);
            if (low.compare(0, 5, "water") != 0) continue;
            Vol v;
            v.name = name;
            v.suffix = low.substr(5);
            while (!v.suffix.empty() && (v.suffix[0] == '_' || v.suffix[0] == ' ' || v.suffix[0] == '-')) v.suffix.erase(0, 1);
            PlayArea::Box &b = v.box;
            for (size_t k = 0; k < 3; k++) {
                b.forward[k] = tv[i].num("rotation vector forward", (int)k);
                b.up[k] = tv[i].num("rotation vector up", (int)k);
                b.corner[k] = tv[i].num("starting corner", (int)k);
                b.extents[k] = tv[i].num("ending corner offset", (int)k);
            }
            if (len(b.forward) < 1e-6 || len(b.up) < 1e-6) { b.forward = {1, 0, 0}; b.up = {0, 0, 1}; }
            b.forward = b.forward * (1 / len(b.forward));
            b.up = b.up * (1 / len(b.up));
            b.left = cross(b.up, b.forward);
            v.lo = {1e30, 1e30, 1e30};
            v.hi = {-1e30, -1e30, -1e30};
            for (int c = 0; c < 8; c++) {
                V3 p = b.corner + b.forward * ((c & 1) ? b.extents[0] : 0) + b.left * ((c & 2) ? b.extents[1] : 0) +
                       b.up * ((c & 4) ? b.extents[2] : 0);
                for (size_t k = 0; k < 3; k++) { v.lo[k] = std::min(v.lo[k], p[k]); v.hi[k] = std::max(v.hi[k], p[k]); }
            }
            v.mid = (v.lo + v.hi) * 0.5;
            vols.push_back(v);
        }
    }
    if (vols.empty()) return res;
    res.any = true;
    auto in_box = [](const PlayArea::Box &b, const V3 &p) {
        V3 d = p - b.corner;
        double x = dot(d, b.forward), y = dot(d, b.left), z = dot(d, b.up);
        return x > 0 && y > 0 && z > 0 && x < b.extents[0] && y < b.extents[1] && z < b.extents[2];
    };

    tagfile::Tag t;
    if (!t.load(bsp_file)) { res.why = "its level can't be read"; return res; }
    tagfile::Elem r = t.root();
    Bsp b;
    if (!load_bsp(r, b, &res.why)) return res;
    tagfile::Block sl = r.block("leaves"), cls = r.block("clusters");
    const int nc = (int)cls.size();
    if (nc == 0) { res.why = "has no clusters"; return res; }
    std::vector<int> leaf_cluster((size_t)b.leaves, -1);
    for (int i = 0; i < b.leaves; i++) {
        int c = (int)sl[(size_t)i].integer("cluster");
        leaf_cluster[(size_t)i] = c >= 0 && c < nc ? c : -1;
    }
    auto cluster_at = [&](const V3 &p) {
        int l = b.leaf_at(p);
        return l < 0 ? -1 : leaf_cluster[(size_t)l];
    };

    // The level's fog: which fog regions are water.
    tagfile::Block fpal = r.block("fog palette"), freg = r.block("fog regions"), fpl = r.block("fog planes");
    std::vector<char> pal_water(fpal.size(), 0);
    for (size_t i = 0; i < fpal.size(); i++) {
        std::string f = fpal[i].ref("fog");
        if (!f.empty() && fs::path(f).extension().empty()) f += ".fog";   // (a group it has no extension for)
        pal_water[i] = !f.empty() && is_water && is_water(f);
    }
    auto region_water = [&](long long reg) {
        if (reg < 0 || reg >= (long long)freg.size()) return false;
        long long p = freg[(size_t)reg].integer("fog");
        return p >= 0 && p < (long long)fpal.size() && pal_water[(size_t)p];
    };
    auto cluster_water = [&](int c) {
        long long f = cls[(size_t)c].integer("fog");
        if (f == 0xFFFF) return false;
        if (f & 0x8000) {
            long long k = f & 0x7FFF;
            return k < (long long)fpl.size() && region_water(fpl[(size_t)k].integer("front region"));
        }
        return region_water(f);
    };
    int add_region_pal = -1;   // no water region, but a water fog in the palette: a region for it is added
    std::vector<int> water_regions;
    for (size_t i = 0; i < freg.size(); i++)
        if (region_water((long long)i)) water_regions.push_back((int)i);
    if (water_regions.empty())
        for (size_t i = 0; i < fpal.size(); i++)
            if (pal_water[i]) { add_region_pal = (int)i; break; }
    if (water_regions.empty() && add_region_pal < 0) {
        res.why = "has no water fog (a fog tag with \"is water\" in its fog palette): give a lake or the river a water "
                  "fog plane in the level first, so there's a water fog to use";
        for (auto &v : vols) res.untouched.push_back(v.name);
        return res;
    }

    // Each volume's open space in each cluster (a grid over the volume), then each cluster it touches as a whole (a
    // grid over the box around its surfaces and portals, up to the level's top: open sky above a floor is in it).
    std::vector<double> total((size_t)nc, 0);
    struct Rest { double w = 0; V3 sum{}; double lo = 1e30, hi = -1e30; };
    std::vector<std::map<int, Rest>> rest(vols.size());   // per volume: each touched cluster's part outside it
    std::vector<std::vector<double>> inside(vols.size(), std::vector<double>((size_t)nc, 0));
    std::vector<char> touched((size_t)nc, 0);
    for (size_t vi = 0; vi < vols.size(); vi++) {
        Vol &v = vols[vi];
        V3 lo = v.lo, hi = v.hi;
        for (size_t k = 0; k < 3; k++) { lo[k] = std::max(lo[k], b.lo[k]); hi[k] = std::min(hi[k], b.hi[k]); }
        if (lo[0] >= hi[0] || lo[1] >= hi[1] || lo[2] >= hi[2]) continue;
        V3 s = hi - lo;
        double hv = std::max(0.05, std::cbrt(s[0] * s[1] * s[2] / 1.5e6));
        double cell = hv * hv * hv;
        for (double x = lo[0] + hv / 2; x < hi[0]; x += hv)
            for (double y = lo[1] + hv / 2; y < hi[1]; y += hv)
                for (double z = lo[2] + hv / 2; z < hi[2]; z += hv) {
                    V3 p{x, y, z};
                    if (!in_box(v.box, p)) continue;
                    int c = cluster_at(p);
                    if (c >= 0) inside[vi][(size_t)c] += cell;
                }
        for (int c = 0; c < nc; c++)
            if (inside[vi][(size_t)c] > 0) { rest[vi][c]; touched[(size_t)c] = 1; }
    }
    tagfile::Block cps = r.block("cluster portals");
    for (int c = 0; c < nc; c++) {
        if (!touched[(size_t)c]) continue;
        V3 lo{1e30, 1e30, 1e30}, hi{-1e30, -1e30, -1e30};
        auto grow = [&](const V3 &p) { for (size_t k = 0; k < 3; k++) { lo[k] = std::min(lo[k], p[k]); hi[k] = std::max(hi[k], p[k]); } };
        tagfile::Block subs = cls[(size_t)c].block("subclusters");
        for (size_t i = 0; i < subs.size(); i++) {
            grow({subs[i].num("world bounds x", 0), subs[i].num("world bounds y", 0), subs[i].num("world bounds z", 0)});
            grow({subs[i].num("world bounds x", 1), subs[i].num("world bounds y", 1), subs[i].num("world bounds z", 1)});
        }
        for (size_t i = 0; i < cps.size(); i++) {
            if (cps[i].integer("front cluster") != c && cps[i].integer("back cluster") != c) continue;
            tagfile::Block vs = cps[i].block("vertices");
            for (size_t k = 0; k < vs.size(); k++) grow({vs[k].num("point", 0), vs[k].num("point", 1), vs[k].num("point", 2)});
        }
        for (size_t vi = 0; vi < vols.size(); vi++)
            if (inside[vi][(size_t)c] > 0) { grow(vols[vi].lo); grow(vols[vi].hi); }
        for (size_t k = 0; k < 3; k++) { lo[k] = std::max(lo[k] - 1, b.lo[k]); hi[k] = std::min(hi[k] + 1, b.hi[k]); }
        hi[2] = b.hi[2];
        if (lo[0] >= hi[0] || lo[1] >= hi[1] || lo[2] >= hi[2]) continue;
        V3 s = hi - lo;
        double h = std::max(0.05, std::cbrt(s[0] * s[1] * s[2] / 3e6));
        double cell = h * h * h;
        for (double x = lo[0] + h / 2; x < hi[0]; x += h)
            for (double y = lo[1] + h / 2; y < hi[1]; y += h)
                for (double z = lo[2] + h / 2; z < hi[2]; z += h) {
                    V3 p{x, y, z};
                    if (cluster_at(p) != c) continue;
                    total[(size_t)c] += cell;
                    for (size_t vi = 0; vi < vols.size(); vi++) {
                        auto it = rest[vi].find(c);
                        if (it == rest[vi].end() || in_box(vols[vi].box, p)) continue;
                        Rest &q = it->second;
                        q.w += 1;
                        q.sum = q.sum + p;
                        q.lo = std::min(q.lo, z);
                        q.hi = std::max(q.hi, z);
                    }
                }
    }

    // Which fog region each volume uses: a water fog whose palette name has the volume's name in it ("water_lake":
    // "lake"), else the one whose fog plane is nearest, else the first.
    auto pick_region = [&](const Vol &v) {
        if (water_regions.empty()) return -1;
        if (!v.suffix.empty())
            for (int reg : water_regions) {
                std::string n = fpal[(size_t)freg[(size_t)reg].integer("fog")].str("name");
                for (auto &ch : n) ch = (char)std::tolower((unsigned char)ch);
                if (n.find(v.suffix) != std::string::npos) return reg;
            }
        int best = water_regions[0];
        double bd = 1e30;
        for (size_t i = 0; i < fpl.size(); i++) {
            int reg = (int)fpl[i].integer("front region");
            if (std::find(water_regions.begin(), water_regions.end(), reg) == water_regions.end()) continue;
            tagfile::Block vs = fpl[i].block("vertices");
            for (size_t k = 0; k < vs.size(); k++) {
                V3 p{vs[k].num("point", 0), vs[k].num("point", 1), vs[k].num("point", 2)};
                double d = len(p - v.mid);
                if (d < bd) { bd = d; best = reg; }
            }
        }
        return best;
    };

    std::vector<int> set_to((size_t)nc, -1);
    int new_region = add_region_pal >= 0 ? (int)freg.size() : -1;
    for (size_t vi = 0; vi < vols.size(); vi++) {
        WaterVolume wv;
        wv.name = vols[vi].name;
        wv.region = new_region >= 0 ? new_region : pick_region(vols[vi]);
        int pal = new_region >= 0 ? add_region_pal : (int)freg[(size_t)wv.region].integer("fog");
        wv.fog = fpal[(size_t)pal].ref("fog");
        if (!wv.fog.empty() && fs::path(wv.fog).extension().empty()) wv.fog += ".fog";
        for (int c = 0; c < nc; c++) {
            double in = inside[vi][(size_t)c];
            if (in <= 0) continue;
            WaterCluster w;
            w.cluster = c;
            w.inside = total[(size_t)c] > 0 ? std::min(1.0, in / total[(size_t)c]) : 1.0;
            w.was_water = cluster_water(c);
            const Rest &q = rest[vi][c];
            if (q.w > 0) {
                w.rest = q.sum * (1 / q.w);
                w.rest_lo = q.lo;
                w.rest_hi = q.hi;
            }
            // (a sliver in the volume, under a grid cell of the level: the volume's edge just reaching it)
            if (in < std::min(1.0, 0.02 * total[(size_t)c]) && w.inside < 0.02) continue;
            if (w.inside >= 0.5) {
                wv.water.push_back(w);
                set_to[(size_t)c] = wv.region;
            }
            if (w.inside < 0.9 && w.inside >= 0.05) wv.partly.push_back(w);
        }
        if (wv.water.empty() && wv.partly.empty()) res.untouched.push_back(wv.name);
        else res.volumes.push_back(wv);
    }
    for (int c = 0; c < nc; c++)
        if (set_to[(size_t)c] >= 0 && cls[(size_t)c].integer("fog") != set_to[(size_t)c]) res.needs = true;
    if (!write || !res.needs) return res;
    tagfile::EditTag et;
    if (!et.load(bsp_file)) { res.why = "its level can't be edited"; return res; }
    tagfile::TagNode &root = et.root();
    std::vector<tagfile::TagNode> *clusters = tagfile::block(root, "clusters");
    if (!clusters || (int)clusters->size() != nc) { res.why = "its level can't be edited"; return res; }
    if (new_region >= 0) {
        std::vector<tagfile::TagNode> *regs = tagfile::block(root, "fog regions");
        if (!regs) { res.why = "its level can't be edited"; return res; }
        tagfile::TagNode n = tagfile::new_node(tagfile::block_struct(root, "fog regions"));
        tagfile::set_num(n, "fog", add_region_pal);
        tagfile::set_num(n, "weather palette", 0xFFFF);
        regs->push_back(n);
        res.region_added = true;
    }
    for (int c = 0; c < nc; c++)
        if (set_to[(size_t)c] >= 0) tagfile::set_num((*clusters)[(size_t)c], "fog", set_to[(size_t)c]);
    if (!et.save(bsp_file)) { res.why = "its level can't be saved"; return res; }
    res.changed = true;
    return res;
}

}   // namespace portals
