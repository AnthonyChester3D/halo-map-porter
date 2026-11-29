// Halo Map Porter - foliage study: how much leaf-card fill a level asks of the Xbox, measured the way it's drawn.
//
//   foliage_study <tags dir> <label> <scenario> [<scenario> ...]
//
// For each level (its scenario's BSPs, each read by lshade::analyze: the level, the objects placed in it, and
// the spots players see it from), and each model drawn cut out (alpha-tested parts: leaf cards, grates, vines):
//  - per model: its cards (cut-out pieces sharing no vertex), their triangles and area, its size, and how deep its
//    cards stack (overdraw): drawn orthographically from 8 sides, every cut-out fragment counted, over the pixels
//    they cover;
//  - per view (from where players stand, at eye height, 640x480 at Halo's 70 degree field of view, the fog's far end
//    where the fog is opaque): every cut-out fragment in front of the level's and objects' opaque surfaces (an
//    alpha-tested pixel costs its fill whether its texel is kept or not), each object at the level of detail the
//    engine picks for it (render_objects.c: (screen scale / distance) x bounding radius x 2 pixels, against its
//    model's cutoffs), the level's own cut-out surfaces apart; how much of the screen they cover, how many layers deep,
//    how far away.
// Prints a report per level, tab-separated tables for collecting into one study.
#include "levelshaders.hpp"
#include "preview.hpp"
#include "tagfile.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <map>
#include <numeric>
#include <set>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static fs::path g_tags;
static fs::path find_tag(const std::string &t) {
    fs::path p = g_tags / fs::u8path(t);
    std::error_code ec;
    if (fs::exists(p, ec)) return p;
    // (a reference to a .model where the tags have the .gbxmodel, or the other way round: HEK tags of either game)
    for (auto [a, b] : {std::pair<const char *, const char *>{".model", ".gbxmodel"}, {".gbxmodel", ".model"}})
        if (t.size() > strlen(a) && t.compare(t.size() - strlen(a), strlen(a), a) == 0) {
            fs::path q = g_tags / fs::u8path(t.substr(0, t.size() - strlen(a)) + b);
            if (fs::exists(q, ec)) return q;
        }
    return fs::path();
}

// ---------------------------------------------------------------- a counting rasterizer
struct Raster {
    int w, h;
    std::vector<float> depth;     // nearest opaque distance (view depth)
    std::vector<uint16_t> count;  // cut-out fragments in front of it
    std::vector<float> dist;      // their distances, summed
    Raster(int w_, int h_) : w(w_), h(h_), depth((size_t)w_ * h_, 1e30f), count((size_t)w_ * h_, 0), dist((size_t)w_ * h_, 0) {}
    // a triangle in screen space (x, y pixels, z view depth); opaque: writes depth; else counts where in front
    long tri(const float a[3], const float b[3], const float c[3], bool opaque) {
        long n = 0;
        float minx = std::max(0.f, std::floor(std::min({a[0], b[0], c[0]}))), maxx = std::min((float)w - 1, std::ceil(std::max({a[0], b[0], c[0]})));
        float miny = std::max(0.f, std::floor(std::min({a[1], b[1], c[1]}))), maxy = std::min((float)h - 1, std::ceil(std::max({a[1], b[1], c[1]})));
        if (minx > maxx || miny > maxy) return 0;
        const float area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
        if (std::fabs(area) < 1e-12f) return 0;
        // depth interpolated as 1/z (perspective-correct)
        const float iza = 1 / a[2], izb = 1 / b[2], izc = 1 / c[2];
        for (int y = (int)miny; y <= (int)maxy; y++)
            for (int x = (int)minx; x <= (int)maxx; x++) {
                const float px = x + 0.5f, py = y + 0.5f;
                float w0 = (b[0] - px) * (c[1] - py) - (b[1] - py) * (c[0] - px);
                float w1 = (c[0] - px) * (a[1] - py) - (c[1] - py) * (a[0] - px);
                float w2 = (a[0] - px) * (b[1] - py) - (a[1] - py) * (b[0] - px);
                if (area < 0) { w0 = -w0; w1 = -w1; w2 = -w2; }
                if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                const float s = std::fabs(area);
                const float iz = (w0 * iza + w1 * izb + w2 * izc) / s;
                const float z = 1 / iz;
                const size_t i = (size_t)y * w + x;
                if (opaque) {
                    if (z < depth[i]) depth[i] = z;
                } else if (z < depth[i]) {
                    if (count[i] < 65535) count[i]++;
                    dist[i] += z;
                    n++;
                }
            }
        return n;
    }
};

// A camera: eye, yaw (z up, x forward at yaw 0), Halo's 70 degrees across at 640x480.
struct Cam {
    double e[3], f[3], l[3], u[3];
    double sx, sy;      // pixels per unit at depth 1
    double nearz = 0.0625, farz = 1e9;
    int w, h;
    Cam(const double eye[3], double yaw, int w_, int h_) : w(w_), h(h_) {
        memcpy(e, eye, sizeof e);
        f[0] = std::cos(yaw); f[1] = std::sin(yaw); f[2] = 0;
        l[0] = -f[1]; l[1] = f[0]; l[2] = 0;
        u[0] = 0; u[1] = 0; u[2] = 1;
        const double hfov = 70.0 * M_PI / 180;
        sx = (w / 2.0) / std::tan(hfov / 2);
        sy = sx;   // (square pixels: 4:3)
    }
    // view space: x right, y up, z forward
    void view(const double p[3], double v[3]) const {
        const double d[3] = {p[0] - e[0], p[1] - e[1], p[2] - e[2]};
        v[0] = -(d[0] * l[0] + d[1] * l[1] + d[2] * l[2]);
        v[1] = d[0] * u[0] + d[1] * u[1] + d[2] * u[2];
        v[2] = d[0] * f[0] + d[1] * f[1] + d[2] * f[2];
    }
    // a world triangle drawn: clipped against the near plane, culled past the far one
    long draw(Raster &r, const double a[3], const double b[3], const double c[3], bool opaque) const {
        double v[3][3];
        view(a, v[0]);
        view(b, v[1]);
        view(c, v[2]);
        if (v[0][2] > farz && v[1][2] > farz && v[2][2] > farz) return 0;
        // near clip (Sutherland-Hodgman on z = nearz)
        std::vector<std::array<double, 3>> poly, out;
        for (auto &x : v) poly.push_back({x[0], x[1], x[2]});
        for (size_t i = 0; i < poly.size(); i++) {
            const auto &p = poly[i], &q = poly[(i + 1) % poly.size()];
            const bool pin = p[2] >= nearz, qin = q[2] >= nearz;
            if (pin) out.push_back(p);
            if (pin != qin) {
                const double t = (nearz - p[2]) / (q[2] - p[2]);
                out.push_back({p[0] + t * (q[0] - p[0]), p[1] + t * (q[1] - p[1]), nearz});
            }
        }
        if (out.size() < 3) return 0;
        std::vector<std::array<float, 3>> s;
        for (auto &p : out) s.push_back({(float)(w / 2.0 + p[0] / p[2] * sx), (float)(h / 2.0 - p[1] / p[2] * sy), (float)p[2]});
        long n = 0;
        for (size_t i = 1; i + 1 < s.size(); i++) n += r.tri(s[0].data(), s[i].data(), s[i + 1].data(), opaque);
        return n;
    }
};

// ---------------------------------------------------------------- a model's levels of detail, cut-out parts marked
struct Lod {
    std::vector<float> pos;          // object space
    std::vector<uint32_t> opaque, cut;   // triangle corner indices
};
struct FoliageModel {
    std::string tag;
    double cutoff[5] = {0, 0, 0, 0, 0};   // super high .. super low, pixels
    Lod lod[5];                            // 0 super high .. 4 super low (a level it doesn't have: the next more detailed)
    bool any_cut = false;
    // its most detailed version
    int cards = 0, card_tris = 0, tris = 0;
    double card_area = 0, size = 0, overdraw = 0, median_card = 0;
    int placed = 0;
    double fill = 0;   // its cut-out fragments over every view (640x480 pixels)
    bool foliage() const { return cards >= 24 && card_tris * 4 >= tris; }   // (lod.hpp Cards::foliage)
};

// A shader path without its extension, lower case, forward slashes (to match a model's shader references to the
// preview's, which name them with their extensions).
static std::string bare(std::string t) {
    for (auto &c : t) c = c == '\\' ? '/' : (char)tolower((unsigned char)c);
    const size_t d = t.rfind('.'), sl = t.rfind('/');
    if (d != std::string::npos && (sl == std::string::npos || d > sl)) t.resize(d);
    return t;
}

// The model at each level of detail (each region's first permutation's geometry for it), its parts drawn cut out or
// blended as the level preview has its shaders (lshade::read_model: alpha-tested shader_models whose base map has
// see-through texels, and alpha-blended transparent shaders; added or multiplied glows aren't cards).
static bool load_model(const std::string &tag, const lshade::Model &top, FoliageModel &m) {
    m.tag = tag;
    tagfile::Tag t;
    fs::path p = find_tag(tag);
    if (p.empty() || !t.load(p)) return false;
    const char *cf[5] = {"super high detail cutoff", "high detail cutoff", "medium detail cutoff", "low detail cutoff", "super low detail cutoff"};
    for (int k = 0; k < 5; k++) m.cutoff[k] = t.root().num(cf[k]);
    std::set<std::string> cut_shaders;
    for (auto &part : top.parts) {
        const bool blended = (part.flags & lshade::ModelPart::kSeeThrough) &&
                             !(part.flags & (lshade::ModelPart::kAdd | lshade::ModelPart::kMultiply | lshade::ModelPart::kDoubleMultiply));
        if (((part.flags & lshade::ModelPart::kCutout) || blended) && part.shader >= 0 && (size_t)part.shader < top.shaders.size())
            cut_shaders.insert(bare(top.shaders[(size_t)part.shader]));
    }
    if (getenv("DEBUG"))
        for (auto &part : top.parts)
            fprintf(stderr, "DBG %s part %d tris flags %d texture %d shader %s\n", tag.c_str(), part.count, part.flags, part.texture,
                    part.shader >= 0 && (size_t)part.shader < top.shaders.size() ? top.shaders[(size_t)part.shader].c_str() : "-");
    const tagfile::Block geos = t.root().block("geometries"), regions = t.root().block("regions"), shaders = t.root().block("shaders");
    std::vector<char> cut_of(shaders.size(), 0);
    for (size_t i = 0; i < shaders.size(); i++) cut_of[i] = cut_shaders.count(bare(shaders[i].ref("shader"))) > 0;
    const char *lf[5] = {"super high", "high", "medium", "low", "super low"};
    for (int k = 0; k < 5; k++) {
        Lod &L = m.lod[k];
        std::vector<long long> used;
        for (size_t r = 0; r < regions.size(); r++) {
            const tagfile::Block perms = regions[r].block("permutations");
            if (!perms.size()) continue;
            const long long g = perms[0].integer(lf[k]);
            if (g < 0 || g >= (long long)geos.size() || std::find(used.begin(), used.end(), g) != used.end()) continue;
            used.push_back(g);
            const tagfile::Block parts = geos[(size_t)g].block("parts");
            for (size_t q = 0; q < parts.size(); q++) {
                tagfile::Block V = parts[q].block("uncompressed vertices");
                if (!V.size()) V = parts[q].block("compressed vertices");
                const tagfile::Block T = parts[q].block("triangles");
                const long long si = parts[q].integer("shader index");
                const bool cut = si >= 0 && (size_t)si < cut_of.size() && cut_of[(size_t)si];
                const uint32_t base = (uint32_t)(L.pos.size() / 3);
                for (size_t v = 0; v < V.size(); v++)
                    for (int c = 0; c < 3; c++) L.pos.push_back((float)V[v].num("position", c));
                std::vector<int> st;   // (a triangle strip, three indices an element)
                const char *f[3] = {"vertex0 index", "vertex1 index", "vertex2 index"};
                for (size_t i = 0; i < T.size(); i++)
                    for (int c = 0; c < 3; c++) {
                        const int x = (int)T[i].num(f[c]);
                        if (x != 0xFFFF && x >= 0) st.push_back(x);
                    }
                for (size_t i = 2; i < st.size(); i++) {
                    int a = st[i - 2], b = st[i - 1], c = st[i];
                    if (a == b || b == c || a == c || a >= (int)V.size() || b >= (int)V.size() || c >= (int)V.size()) continue;
                    auto &dst = cut ? L.cut : L.opaque;
                    dst.push_back(base + (uint32_t)a);
                    dst.push_back(base + (uint32_t)b);
                    dst.push_back(base + (uint32_t)c);
                    m.any_cut |= cut;
                }
            }
        }
    }
    int have = -1;
    for (int k = 0; k < 5; k++)
        if (!m.lod[k].pos.empty()) { have = k; break; }
    if (have < 0) return false;
    for (int k = 1; k < 5; k++)
        if (m.lod[k].pos.empty()) m.lod[k] = m.lod[k - 1];   // (a level it doesn't have: the next more detailed)
    // its most detailed version's cards
    const Lod &T = m.lod[0];
    const size_t nt = T.cut.size() / 3;
    m.card_tris = (int)nt;
    m.tris = (int)((T.cut.size() + T.opaque.size()) / 3);
    std::vector<uint32_t> up(T.pos.size() / 3);
    std::iota(up.begin(), up.end(), 0);
    std::function<uint32_t(uint32_t)> root = [&](uint32_t x) { while (up[x] != x) x = up[x] = up[up[x]]; return x; };
    // (corners in the same place are one: a card's vertices are often split by their normals)
    std::map<std::array<int, 3>, uint32_t> at;
    std::vector<uint32_t> canon(T.pos.size() / 3);
    for (size_t v = 0; v < canon.size(); v++) {
        std::array<int, 3> k = {(int)std::lround(T.pos[v * 3] * 2000), (int)std::lround(T.pos[v * 3 + 1] * 2000), (int)std::lround(T.pos[v * 3 + 2] * 2000)};
        auto it = at.find(k);
        canon[v] = it == at.end() ? (at[k] = (uint32_t)v) : it->second;
    }
    std::vector<double> tri_area(nt);
    for (size_t i = 0; i < nt; i++) {
        uint32_t a = canon[T.cut[i * 3]], b = canon[T.cut[i * 3 + 1]], c = canon[T.cut[i * 3 + 2]];
        up[root(a)] = root(b);
        up[root(b)] = root(c);
        const float *A = &T.pos[T.cut[i * 3] * 3], *B = &T.pos[T.cut[i * 3 + 1] * 3], *C = &T.pos[T.cut[i * 3 + 2] * 3];
        const double u[3] = {B[0] - A[0], B[1] - A[1], B[2] - A[2]}, w[3] = {C[0] - A[0], C[1] - A[1], C[2] - A[2]};
        const double x = u[1] * w[2] - u[2] * w[1], y = u[2] * w[0] - u[0] * w[2], z = u[0] * w[1] - u[1] * w[0];
        tri_area[i] = 0.5 * std::sqrt(x * x + y * y + z * z);
        m.card_area += tri_area[i];
    }
    std::map<uint32_t, double> card;
    for (size_t i = 0; i < nt; i++) card[root(canon[T.cut[i * 3]])] += tri_area[i];
    m.cards = (int)card.size();
    if (!card.empty()) {
        std::vector<double> a;
        for (auto &[k, v] : card) a.push_back(v);
        std::nth_element(a.begin(), a.begin() + (long)a.size() / 2, a.end());
        m.median_card = a[a.size() / 2];
    }
    // size: the box around everything
    double lo[3] = {1e30, 1e30, 1e30}, hi[3] = {-1e30, -1e30, -1e30};
    for (size_t v = 0; v < T.pos.size() / 3; v++)
        for (int k = 0; k < 3; k++) { lo[k] = std::min(lo[k], (double)T.pos[v * 3 + k]); hi[k] = std::max(hi[k], (double)T.pos[v * 3 + k]); }
    m.size = std::hypot(hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]);
    // overdraw: orthographic from 8 sides, all cut-out fragments over the pixels they cover
    if (nt) {
        long frags = 0, covered = 0;
        const int R = 192;
        for (int s = 0; s < 8; s++) {
            const double yaw = s * M_PI / 4, cy = std::cos(yaw), sy = std::sin(yaw);
            const double mid[3] = {(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2};
            const double half = m.size / 2 + 1e-6, scale = R / (2 * half);
            Raster r(R, R);
            auto sp = [&](const float *P, float o[3]) {
                const double d[3] = {P[0] - mid[0], P[1] - mid[1], P[2] - mid[2]};
                const double right = -d[0] * sy + d[1] * cy, depth = d[0] * cy + d[1] * sy;
                o[0] = (float)(R / 2.0 + right * scale);
                o[1] = (float)(R / 2.0 - d[2] * scale);
                o[2] = (float)(depth + m.size + 1);
            };
            for (size_t i = 0; i < nt; i++) {
                float a[3], b[3], c[3];
                sp(&T.pos[T.cut[i * 3] * 3], a);
                sp(&T.pos[T.cut[i * 3 + 1] * 3], b);
                sp(&T.pos[T.cut[i * 3 + 2] * 3], c);
                r.tri(a, b, c, false);
            }
            for (auto n : r.count) { frags += n; covered += n > 0; }
        }
        m.overdraw = covered ? (double)frags / covered : 0;
    }
    return true;
}

// ---------------------------------------------------------------- one level
struct ViewStat { double other_frags = 0, frags = 0, covered = 0, level_frags = 0, near10 = 0, mid30 = 0, far60 = 0, beyond = 0, dist_sum = 0; };

static double pct(std::vector<double> v, double q) {
    if (v.empty()) return 0;
    std::sort(v.begin(), v.end());
    return v[(size_t)std::min(v.size() - 1.0, std::floor(q * (v.size() - 1) + 0.5))];
}

int main(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "foliage_study <tags dir> <label> <scenario> [...]\n");
        return 1;
    }
    g_tags = argv[1];
    const std::string label = argv[2];
    std::map<std::string, FoliageModel> models;   // by model tag
    std::map<std::string, double> radius_of;      // object tag -> bounding radius
    for (int s = 3; s < argc; s++) {
        const std::string scen = argv[s];
        tagfile::Tag st;
        if (!st.load(g_tags / fs::u8path(scen))) { printf("LEVEL\t%s\t%s\tunreadable\n", label.c_str(), scen.c_str()); continue; }
        const tagfile::Block bsps = st.root().block("structure bsps");
        std::vector<ViewStat> views;
        for (auto &[k, m] : models) m.fill = 0;
        std::map<std::string, int> placed_here;   // model -> objects placed (each BSP counts its own)
        int bsp_count = 0, level_cut_tris = 0;
        for (size_t b = 0; b < bsps.size(); b++) {
            if (getenv("BSP") && (int)b != atoi(getenv("BSP"))) continue;
            const std::string bsp = bsps[b].ref("structure bsp");
            if (bsp.empty() || find_tag(bsp).empty()) continue;
            lshade::Analysis a;
            lshade::Preview p;
            std::string why;
            if (!lshade::analyze(find_tag(bsp), g_tags / fs::u8path(scen), find_tag, a, p, &why)) {
                printf("BSP\t%s\t%s\t%s\tunreadable: %s\n", label.c_str(), scen.c_str(), bsp.c_str(), why.c_str());
                continue;
            }
            bsp_count++;
            // the objects' models with cut-out parts
            struct Placed { FoliageModel *m; double p[3], ax[3][3], radius; bool cut, scenery; };
            std::vector<Placed> placed;
            for (auto &o : p.objects) {
                if (o.model < 0 || (size_t)o.model >= p.models.size()) continue;
                const std::string mt = p.models[(size_t)o.model].tag;
                auto it = models.find(mt);
                if (it == models.end()) {
                    FoliageModel fm;
                    if (!load_model(mt, p.models[(size_t)o.model], fm)) fm.tag = mt;
                    it = models.emplace(mt, std::move(fm)).first;
                }
                double r = 0;
                {
                    auto ri = radius_of.find(o.tag);
                    if (ri == radius_of.end()) {
                        tagfile::Tag ot;
                        fs::path op = find_tag(o.tag);
                        r = !op.empty() && ot.load(op) ? ot.root().num("bounding radius") : 1;
                        radius_of[o.tag] = r;
                    } else r = ri->second;
                }
                const bool scen = o.kind <= lshade::Object::kLightFixture;   // (scenery and devices: not vehicles, weapons, items)
                Placed pl{&it->second, {o.p[0], o.p[1], o.p[2]}, {}, r, it->second.any_cut, scen};
                for (int i = 0; i < 3; i++)
                    for (int j = 0; j < 3; j++) pl.ax[i][j] = o.axes[i][j];
                placed.push_back(pl);
                if (it->second.any_cut && it->second.foliage() && scen) placed_here[mt]++;
            }
            // the level's own cut-out surfaces
            std::vector<char> level_cut(p.triangles.size(), 0);
            for (size_t i = 0; i < p.triangles.size(); i++) {
                const int mi = p.triangles[i].material;
                if (mi >= 0 && (size_t)mi < p.materials.size() && p.materials[(size_t)mi].cutout >= 0) { level_cut[i] = 1; level_cut_tris++; }
            }
            const int W = 320, H = 240;   // (counted at a quarter of 640x480's pixels: x4)
            const int step = getenv("STEP") ? std::max(1, atoi(getenv("STEP"))) : 1;
            for (size_t vi = 0; vi < p.views.size(); vi += (size_t)step) {
                const auto &sv = p.views[vi];
                const double eye[3] = {sv.eye[0], sv.eye[1], sv.eye[2]};
                Cam cam(eye, sv.yaw, W, H);
                const std::array<double, 3> e3 = {eye[0], eye[1], eye[2]};
                const lshade::Fog fog = p.fog_at(e3);
                if (fog.cuts()) cam.farz = fog.opaque;
                Raster r(W, H), rl(W, H), ro(W, H);
                // opaque first: the level (not see-through, not cut out), then the objects' opaque parts
                for (size_t i = 0; i < p.triangles.size(); i++) {
                    const auto &t = p.triangles[i];
                    const int mi = t.material;
                    if (level_cut[i] || (mi >= 0 && (size_t)mi < p.materials.size() && p.materials[(size_t)mi].see_through)) continue;
                    double a[3] = {t.v[0].p[0], t.v[0].p[1], t.v[0].p[2]}, b[3] = {t.v[1].p[0], t.v[1].p[1], t.v[1].p[2]},
                           c[3] = {t.v[2].p[0], t.v[2].p[1], t.v[2].p[2]};
                    cam.draw(r, a, b, c, true);
                }
                auto place = [](const Placed &pl, const float *P, double o[3]) {
                    for (int k = 0; k < 3; k++) o[k] = pl.p[k] + pl.ax[0][k] * P[0] + pl.ax[1][k] * P[1] + pl.ax[2][k] * P[2];
                };
                std::vector<int> lod_of(placed.size(), -1);
                for (size_t k = 0; k < placed.size(); k++) {
                    const Placed &pl = placed[k];
                    const double d = std::hypot(pl.p[0] - eye[0], pl.p[1] - eye[1], pl.p[2] - eye[2]);
                    const double proj = (H / 2.0 * 2) / std::tan(std::atan(std::tan(35 * M_PI / 180) * 0.75));   // (480 lines)
                    const double pixels = proj / std::max(d, 0.1) * pl.radius * 2;
                    int lv = -1;   // (the most detailed level its size reaches; none: not drawn)
                    for (int q = 0; q < 5; q++)
                        if (pixels >= pl.m->cutoff[q]) { lv = q; break; }
                    if (lv < 0 && pl.m->cutoff[4] <= 0) lv = 4;
                    lod_of[k] = lv;
                    if (lv < 0 || pl.m->lod[lv].pos.empty()) continue;
                    const Lod &L = pl.m->lod[lv];
                    for (size_t i = 0; i + 2 < L.opaque.size(); i += 3) {
                        double a[3], b[3], c[3];
                        place(pl, &L.pos[L.opaque[i] * 3], a);
                        place(pl, &L.pos[L.opaque[i + 1] * 3], b);
                        place(pl, &L.pos[L.opaque[i + 2] * 3], c);
                        cam.draw(r, a, b, c, true);
                    }
                }
                rl.depth = r.depth;
                ro.depth = r.depth;
                // the cut-out parts: the objects' (r), the level's own (rl)
                for (size_t k = 0; k < placed.size(); k++) {
                    const Placed &pl = placed[k];
                    if (!pl.cut || lod_of[k] < 0) continue;
                    const Lod &L = pl.m->lod[lod_of[k]];
                    const bool fol = pl.m->foliage() && pl.scenery;
                    long n = 0;
                    for (size_t i = 0; i + 2 < L.cut.size(); i += 3) {
                        double a[3], b[3], c[3];
                        place(pl, &L.pos[L.cut[i] * 3], a);
                        place(pl, &L.pos[L.cut[i + 1] * 3], b);
                        place(pl, &L.pos[L.cut[i + 2] * 3], c);
                        n += cam.draw(fol ? r : ro, a, b, c, false);
                    }
                    if (fol) pl.m->fill += n * 4;
                }
                for (size_t i = 0; i < p.triangles.size(); i++) {
                    if (!level_cut[i]) continue;
                    const auto &t = p.triangles[i];
                    double a[3] = {t.v[0].p[0], t.v[0].p[1], t.v[0].p[2]}, b[3] = {t.v[1].p[0], t.v[1].p[1], t.v[1].p[2]},
                           c[3] = {t.v[2].p[0], t.v[2].p[1], t.v[2].p[2]};
                    cam.draw(rl, a, b, c, false);
                }
                ViewStat vs;
                for (size_t i = 0; i < r.count.size(); i++) {
                    const int n = r.count[i];
                    vs.level_frags += rl.count[i] * 4;
                    vs.other_frags += ro.count[i] * 4;
                    if (!n) continue;
                    vs.frags += n * 4;
                    vs.covered += 4;
                    const double avg = r.dist[i] / n;
                    vs.dist_sum += r.dist[i] * 4;
                    (avg < 10 ? vs.near10 : avg < 30 ? vs.mid30 : avg < 60 ? vs.far60 : vs.beyond) += n * 4;
                }
                views.push_back(vs);
            }
        }
        // the level's report
        std::vector<double> frags, covered, level_frags, other;
        double near = 0, mid = 0, far_ = 0, beyond = 0, all = 0, dsum = 0;
        for (auto &v : views) {
            frags.push_back(v.frags);
            covered.push_back(v.covered);
            level_frags.push_back(v.level_frags);
            other.push_back(v.other_frags);
            near += v.near10; mid += v.mid30; far_ += v.far60; beyond += v.beyond; all += v.frags; dsum += v.dist_sum;
        }
        double mean_layers = 0;
        {
            double f = 0, c = 0;
            for (auto &v : views) { f += v.frags; c += v.covered; }
            mean_layers = c > 0 ? f / c : 0;
        }
        long placed_cards = 0;
        double placed_area = 0;
        int foliage_models = 0;
        for (auto &[mt, n] : placed_here) {
            const FoliageModel &m = models[mt];
            placed_cards += (long)m.cards * n;
            placed_area += m.card_area * n;
            foliage_models++;
        }
        const double screen = 640.0 * 480;
        printf("LEVEL\t%s\t%s\tbsps %d\tviews %zu\tfoliage models %d\tplaced %d\tplaced cards %ld\tplaced card area %.0f\t"
               "foliage fill/view mean %.3f p50 %.3f p75 %.3f p90 %.3f p99 %.3f max %.3f (screens)\tscreen covered p50 %.1f%% p90 %.1f%%\t"
               "layers where covered %.2f\tdistance <10 %.0f%% 10-30 %.0f%% 30-60 %.0f%% 60+ %.0f%% (mean %.1f wu)\t"
               "level's own cut-out fill/view p50 %.3f p90 %.3f (screens), %d triangles\tother objects' cut-outs p90 %.3f\n",
               label.c_str(), scen.c_str(), bsp_count, views.size(), foliage_models,
               std::accumulate(placed_here.begin(), placed_here.end(), 0, [](int s, auto &kv) { return s + kv.second; }), placed_cards, placed_area,
               views.empty() ? 0 : all / views.size() / screen, pct(frags, 0.5) / screen, pct(frags, 0.75) / screen, pct(frags, 0.9) / screen,
               pct(frags, 0.99) / screen, pct(frags, 1.0) / screen, 100 * pct(covered, 0.5) / screen,
               100 * pct(covered, 0.9) / screen, mean_layers, all > 0 ? 100 * near / all : 0, all > 0 ? 100 * mid / all : 0,
               all > 0 ? 100 * far_ / all : 0, all > 0 ? 100 * beyond / all : 0, all > 0 ? dsum / all : 0, pct(level_frags, 0.5) / screen,
               pct(level_frags, 0.9) / screen, level_cut_tris, pct(other, 0.9) / screen);
        for (auto &[mt, n] : placed_here) {
            const FoliageModel &m = models[mt];
            printf("MODEL\t%s\t%s\t%s\tplaced %d\tcards %d\tcard tris %d\ttris %d\tcard area %.1f\tmedian card %.3f\tsize %.2f\toverdraw %.2f\t"
                   "lods %.0f/%.0f/%.0f/%.0f/%.0f px\tcut tris by lod %zu/%zu/%zu/%zu/%zu\tshare of the level's foliage fill %.0f%%\n",
                   label.c_str(), scen.c_str(), mt.c_str(), n, m.cards, m.card_tris, m.tris, m.card_area, m.median_card, m.size, m.overdraw,
                   m.cutoff[0], m.cutoff[1], m.cutoff[2], m.cutoff[3], m.cutoff[4], m.lod[0].cut.size() / 3, m.lod[1].cut.size() / 3,
                   m.lod[2].cut.size() / 3, m.lod[3].cut.size() / 3, m.lod[4].cut.size() / 3, all > 0 ? 100 * m.fill / all : 0);
        }
        fflush(stdout);
    }
    return 0;
}
