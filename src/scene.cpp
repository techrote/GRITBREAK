#include "scene.h"
#include "gritbreak.h"
#include "cancel.h"
#include "catalog.h"
#include "flesh.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <functional>
#include <random>
#include <stdexcept>
#include <sstream>
#include <locale>
#include <limits>

namespace {
constexpr float R = 0.01f;                 // grain radius in meters
constexpr float D = 2.0f * R;
enum { SAND = 0, JELLY = 1, CLOTH = 2, BRICK = 3, BALL = 4 };
enum { FLESH = 1, TISSUE = 2, FAT = 3, CLAMP = 4 };   // in the scene with flesh

struct BondGroup {
    std::vector<BondBlock> blocks;
    unsigned next = 32;
    void append(uint32_t a, uint32_t b, uint32_t mat, uint16_t length) {
        const uint32_t tagged = a | (mat << 29);
        if (next == 32 || tagged - blocks.back().a > 255 ||
            tagged - blocks.back().a != b - blocks.back().b) {
            blocks.push_back({tagged, b, {}});
            next = 0;
        }
        auto& block = blocks.back();
        block.code[next++] = uint16_t((length << 8) | (tagged - block.a));
    }
};

struct Builder {
    Scene s;
    std::mt19937 rng{7};
    std::vector<uint64_t> used;
    std::vector<std::array<std::vector<Link>, 16>> groups; // color, then direction
    std::vector<BondGroup> compact;
    uint16_t lengthCount[kMaxMaterials]{};
    // The small differences from rounding lattice coordinates matter at
    // fracture thresholds. Intern the exact floats rather than quantizing.
    uint16_t lengthId(uint32_t mat, float rest) {
        auto* table = s.wall.lengths.data() + mat * 128;
        auto& count = lengthCount[mat];
        for (uint16_t i = 1; i <= count; ++i) if (table[i] == rest) return i;
        if (count == 127) throw std::runtime_error("Too many different wall bond lengths. Try another grain count.");
        table[++count] = rest;
        return count;
    }
    size_t linkCount = 0;
    bool wholeLayers = true;
    float rnd() { return std::uniform_real_distribution<float>(0, 1)(rng); }

    uint32_t add(Vec3 p, float r, uint32_t mat, uint32_t flags = 0, Vec3 v = {0, 0, 0}) {
        s.pos.push_back({p.x, p.y, p.z, r});
        s.vel.push_back({v.x, v.y, v.z, 0});
        s.phase.push_back(makePhase(mat, flags, rng() & 0xffff));
        if (!(s.pos.size() & 0xfffff)) stopIfCancelled();
        return (uint32_t)s.pos.size() - 1;
    }

    // Loose grains filling the footprint from lo.y upward. Every other layer sits over the
    // gaps of the one below, so grains do not start out balanced in vertical columns.
    void sand(uint32_t count, Vec3 lo, float hiX, float hiZ) {
        const float step = D * 1.12f, rise = D * 0.72f;
        int nx = std::max(1, (int)((hiX - lo.x) / step - 0.5f)), nz = std::max(1, (int)((hiZ - lo.z) / step - 0.5f));
        const uint32_t layer = nx * nz;
        if (wholeLayers && count > layer) count -= count % layer;
        const size_t first = s.pos.size();
        for (uint32_t i = 0; i < count; ++i) {
            int x = i % nx, z = (i / nx) % nz, y = i / (nx * nz);
            auto j = [&] { return (rnd() - 0.5f) * 0.1f * D; };
            float shift = y % 2 ? 1.0f : 0.5f;
            add({lo.x + (x + shift) * step + j(), lo.y + R + y * rise + 0.5f * j(), lo.z + (z + shift) * step + j()},
                R * (0.8f + 0.2f * rnd()), SAND);
            if (!wholeLayers || !y) continue;
            // The shifts push a few grains into one of the four below, and they would shoot apart as
            // soon as the scene starts. Those get smaller, by a seventh at most.
            Vec4& p = s.pos.back();
            const int side = y % 2 ? 1 : -1;
            for (int Z : {z, z + side}) for (int X : {x, x + side}) {
                if (X < 0 || Z < 0 || X >= nx || Z >= nz) continue;
                const Vec4& q = s.pos[first + ((size_t)(y - 1) * nz + Z) * nx + X];
                p.w = std::min(p.w, std::hypot(p.x - q.x, p.y - q.y, p.z - q.z) - q.w - 0.01f * R);
            }
        }
    }

    // Grains filling the footprint from lo.y upward, packed as randomly and as densely as they
    // settle. Neat layers would slide over each other, and loose ones sink, before mud yields.
    void packed(uint32_t count, Vec3 lo, float hiX, float hiZ) {
        // Push grains apart in a cube whose opposite faces meet, so it repeats without seams.
        constexpr int n = 2048, passes = 120;
        constexpr float solid = 0.625f;                          // part of the space taken by grains
        std::vector<Vec4> cell(n);
        float volume = 0;
        for (auto& p : cell) { p.w = R * (0.8f + 0.2f * rnd()); volume += 4.18879f * p.w * p.w * p.w; }
        const float side = std::cbrt(volume / solid);
        for (auto& p : cell) p = {side * rnd(), side * rnd(), side * rnd(), p.w};
        const int bins = int(side / D);
        auto bin = [&](float a) { return std::min(int(a / side * bins), bins - 1); };
        auto wrap = [&](float a) { return a - side * std::floor(a / side); };
        auto nearest = [&](float a) { return a - side * std::round(a / side); };
        std::vector<std::vector<int>> grid(bins * bins * bins);
        for (int pass = 0; pass < passes; ++pass) {
            for (auto& g : grid) g.clear();
            for (int i = 0; i < n; ++i) grid[(bin(cell[i].y) * bins + bin(cell[i].z)) * bins + bin(cell[i].x)].push_back(i);
            for (int i = 0; i < n; ++i) {
                Vec4& p = cell[i];
                const int cx = bin(p.x), cy = bin(p.y), cz = bin(p.z);
                for (int y = cy + bins - 1; y <= cy + bins + 1; ++y) for (int z = cz + bins - 1; z <= cz + bins + 1; ++z)
                    for (int x = cx + bins - 1; x <= cx + bins + 1; ++x)
                        for (int j : grid[(y % bins * bins + z % bins) * bins + x % bins]) {
                            if (j <= i) continue;
                            Vec4& q = cell[j];
                            const float dx = nearest(p.x - q.x), dy = nearest(p.y - q.y), dz = nearest(p.z - q.z);
                            const float d2 = dx * dx + dy * dy + dz * dz, r = p.w + q.w;
                            if (d2 >= r * r || d2 < 1e-16f) continue;
                            const float k = 0.8f * (r / std::sqrt(d2) - 1);   // a bit too far settles sooner
                            p = {wrap(p.x + k * dx), wrap(p.y + k * dy), wrap(p.z + k * dz), p.w};
                            q = {wrap(q.x - k * dx), wrap(q.y - k * dy), wrap(q.z - k * dz), q.w};
                        }
            }
        }
        std::sort(cell.begin(), cell.end(), [](const Vec4& a, const Vec4& b) { return a.y < b.y; });
        // From the bottom up, so the last grains end in a flat top
        for (int y = 0; ; ++y) for (const Vec4& p : cell)
            for (float z = lo.z + p.z; z < hiZ; z += side) for (float x = lo.x + p.x; x < hiX; x += side) {
                if (x - lo.x < p.w || hiX - x < p.w || z - lo.z < p.w || hiZ - z < p.w) continue;
                if (!count--) return;
                add({x, lo.y + R + y * side + p.y, z}, p.w, SAND);
            }
    }

    // A solid lattice of linked particles. inside() gets cell coordinates scaled to -1..1.
    // flags() and bond() get the cells themselves, for objects that aren't the same everywhere.
    struct Bond { uint32_t mat; float strength = 1; };
    void solid(Vec3 center, int nx, int ny, int nz, uint32_t mat, Vec3 v,
               const std::function<bool(float, float, float)>& inside,
               const std::function<uint32_t(int, int, int)>& flags = {},
               const std::function<Bond(int, int, int, int, int, int)>& bond = {}) {
        s.solids.push_back({{center.x - 0.5f * (nx - 1) * D, center.y - 0.5f * (ny - 1) * D, center.z - 0.5f * (nz - 1) * D}, D, nx, ny, nz, {}, mat});
        auto& id = s.solids.back().grain;
        id.assign((size_t)nx * ny * nz, -1);
        auto at = [&](int x, int y, int z) -> int& { return id[((size_t)y * nz + z) * nx + x]; };
        for (int y = 0; y < ny; ++y) for (int z = 0; z < nz; ++z) for (int x = 0; x < nx; ++x) {
            float fx = nx > 1 ? 2.0f * x / (nx - 1) - 1 : 0, fy = ny > 1 ? 2.0f * y / (ny - 1) - 1 : 0,
                  fz = nz > 1 ? 2.0f * z / (nz - 1) - 1 : 0;
            if (inside && !inside(fx, fy, fz)) continue;
            at(x, y, z) = (int)add({center.x + (x - 0.5f * (nx - 1)) * D, center.y + (y - 0.5f * (ny - 1)) * D,
                                    center.z + (z - 0.5f * (nz - 1)) * D}, R, mat, flags ? flags(x, y, z) : 0, v);
        }
        // Half of the 18 nearest lattice directions: faces and edges.
        used.resize(s.pos.size());
        static const int dir[9][3] = {{1,0,0},{0,1,0},{0,0,1},{1,1,0},{1,-1,0},{1,0,1},{1,0,-1},{0,1,1},{0,1,-1}};
        for (int k = 0; k < 9; ++k)
            for (int y = 0; y < ny; ++y) for (int z = 0; z < nz; ++z) for (int x = 0; x < nx; ++x) {
                int a = at(x, y, z), X = x + dir[k][0], Y = y + dir[k][1], Z = z + dir[k][2];
                if (a < 0 || X < 0 || Y < 0 || Z < 0 || X >= nx || Y >= ny || Z >= nz) continue;
                const int b = at(X, Y, Z);
                if (b < 0) continue;
                const Bond how = bond ? bond(x, y, z, X, Y, Z) : Bond{mat};
                link(k, a, b, how.mat, how.strength);
            }
    }

    // The corners between the cells of the last solid, in cells from its center. shape() moves them
    void reshape(const std::function<Vec3(Vec3, bool)>& shape) {   // is it on the outside?
        Solid& o = s.solids.back();
        auto filled = [&](int x, int y, int z) {
            return x >= 0 && y >= 0 && z >= 0 && x < o.nx && y < o.ny && z < o.nz && o.grain[((size_t)y * o.nz + z) * o.nx + x] >= 0;
        };
        o.shift.reserve((size_t)(o.nx + 1) * (o.ny + 1) * (o.nz + 1));
        for (int y = 0; y <= o.ny; ++y) for (int z = 0; z <= o.nz; ++z) for (int x = 0; x <= o.nx; ++x) {
            int around = 0;
            for (int k = 0; k < 8; ++k) around += filled(x - (k & 1), y - (k >> 1 & 1), z - (k >> 2));
            const Vec3 at = {x - 0.5f * o.nx, y - 0.5f * o.ny, z - 0.5f * o.nz}, to = around ? shape(at, around < 8) : at;
            o.shift.push_back({to.x - at.x, to.y - at.y, to.z - at.z});
        }
    }
    void round() {                         // a sphere instead of its steps
        const float r = 0.5f * s.solids.back().nx;
        reshape([r](Vec3 p, bool outside) {
            const float k = outside ? r / std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z) : 1;
            return Vec3{k * p.x, k * p.y, k * p.z};
        });
    }
    void rough() {                         // uneven inside, for solids that break
        const Vec3 half = {0.5f * s.solids.back().nx, 0.5f * s.solids.back().ny, 0.5f * s.solids.back().nz};
        std::mt19937 own{11};
        auto move = [&](float at, float edge) { return std::abs(at) >= edge ? at : at + 0.7f * (float(own() >> 8) / 16777216.0f - 0.5f); };
        reshape([&](Vec3 p, bool) { return Vec3{move(p.x, half.x), move(p.y, half.y), move(p.z, half.z)}; });
    }

    // Horizontal sheet, corners pinned.
    void cloth(Vec3 center, int nx, int nz, uint32_t mat) {
        std::vector<uint32_t> id((size_t)nx * nz);
        for (int z = 0; z < nz; ++z) for (int x = 0; x < nx; ++x) {
            bool pin = std::min(x, nx - 1 - x) < 4 && std::min(z, nz - 1 - z) < 4;
            id[z * nx + x] = add({center.x + (x - 0.5f * (nx - 1)) * D, center.y, center.z + (z - 0.5f * (nz - 1)) * D},
                                 R, mat, pin ? kFlagPinned : 0);
        }
        s.solids.push_back({{center.x - 0.5f * (nx - 1) * D, center.y, center.z - 0.5f * (nz - 1) * D}, D, nx, 1, nz, {id.begin(), id.end()}, mat});
        s.solids.back().thick = 0.5f;
        used.resize(s.pos.size());
        static const int dir[6][2] = {{1,0},{0,1},{1,1},{1,-1},{2,0},{0,2}};   // stretch, shear, bend
        for (int k = 0; k < 6; ++k)
            for (int z = 0; z < nz; ++z) for (int x = 0; x < nx; ++x) {
                int X = x + dir[k][0], Z = z + dir[k][1];
                if (X >= 0 && X < nx && Z >= 0 && Z < nz) link(10 + k, id[z * nx + x], id[Z * nx + X], mat);
            }
    }

    void link(int dirIndex, uint32_t a, uint32_t b, uint32_t mat, float strength = 1) {
        // Each object generates its links in direction order. Objects have
        // disjoint particles, so we can color them as we go. Bucketing by
        // direction retains the original stable order within each color.
        const uint64_t free = ~(used[a] | used[b]);
        if (!free) return;
        const int g = std::countr_zero(free);
        used[a] |= 1ull << g;
        used[b] |= 1ull << g;
        const Vec4 &p = s.pos[a], &q = s.pos[b];
        float dx = p.x - q.x, dy = p.y - q.y, dz = p.z - q.z;
        float rest = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (!s.wall.lengths.empty()) {
            if ((int)compact.size() <= g) compact.resize(g + 1);
            compact[g].append(a, b, mat, lengthId(mat, rest));
            s.wall.materials |= 1u << mat;
        } else {
            if ((int)groups.size() <= g) groups.resize(g + 1);
            groups[g][dirIndex].push_back({a, b, rest, uint16_t(mat), uint16_t((1 - strength) * 65535)});
        }
        if (!(++linkCount & 0xfffff)) stopIfCancelled();
    }

    // Greedy coloring: within a group no particle appears twice, so the GPU can solve
    // a whole group at once. Going direction by direction needs close to two groups each.
    void finishLinks() {
        if (!compact.empty()) {
            size_t total = 0;
            for (auto& g : compact) total += g.blocks.size();
            s.wall.count = uint32_t(linkCount);
            s.wall.blocks.reserve(total);
            s.wall.groups.push_back(0);
            for (auto& g : compact) {
                s.wall.blocks.insert(s.wall.blocks.end(), g.blocks.begin(), g.blocks.end());
                s.wall.groups.push_back(uint32_t(s.wall.blocks.size()));
            }
            return;
        }
        s.links.reserve(linkCount);
        s.groupStart = {0};
        for (auto& g : groups) {
            for (const auto& bucket : g) s.links.insert(s.links.end(), bucket.begin(), bucket.end());
            s.groupStart.push_back((uint32_t)s.links.size());
        }
    }
};

void setMaterials(Scene& s, bool fasterSand) {
    s.matCount = 5;
    for(int i=0;i<s.matCount;i++) {
        s.mat[i]=catalog[i].value(fasterSand);
        s.matName[i]=i==SAND?"Sand":i==CLOTH?"Cloth":catalog[i].name;
    }
}
bool sphere(float x, float y, float z) { return x * x + y * y + z * z <= 1.0f; }

// Box footprint that keeps about the same fill depth at any grain count.
float halfWidth(uint32_t grains, float depthToWidth) {
    float volume = grains * D * D * D;
    return std::max(0.4f, 0.5f * std::cbrt(volume / depthToWidth));
}

struct WallSize { int nx, ny, nz, ball; };
WallSize wallSize(uint32_t grains) {
    float k = std::cbrt(grains / 7.5f);
    return {std::max(10, int(5 * k)), std::max(6, int(3 * k)),
            std::max(3, int(0.5f * k)), std::max(12, int(0.9f * k))};
}
// A slab of flesh, 4 : 1 : 2. The clamps at its ends are two bars each and reach a bit over its sides
struct SlabSize { int nx, ny, nz, grip, bar, over; };
SlabSize slabSize(uint32_t grains) {
    const float k = std::cbrt(grains / 8.0f);
    const int nx = std::max(24, int(4 * k)), ny = std::max(6, int(k));
    return {nx, ny, std::max(12, int(2 * k)), std::max(3, nx / 14), std::max(2, ny / 7), std::max(1, ny / 10)};
}
int clothSide(uint32_t grains) {
    return int(1.5f * std::max(1.2f, halfWidth(grains, 0.12f)) / D);
}
}  // namespace

SceneSize sceneBounds(Preset preset, uint32_t grains, bool trimCorners) {
    if (preset == Preset::Shatter) {
        auto [x, y, z, b] = wallSize(grains);
        // Bound the sphere with the volume of the occupied cells. A cell
        // extends at most half its diagonal beyond the radius (b-1)/2.
        uint32_t ball = uint32_t(524ull * (b+1) * (b+1) * (b+1) / 1000 + 1);
        uint32_t sites = x * y * z + (trimCorners ? ball : b * b * b);
        return {sites, 9 * sites};
    }
    if (preset == Preset::Flesh) {
        const auto [nx, ny, nz, grip, bar, over] = slabSize(grains);
        const uint32_t sites = nx * ny * nz + 4 * (grip + 2 * over) * bar * (nz + 2 * over);
        return {sites, 9 * sites};
    }
    if (preset == Preset::ClothCatch) {
        uint32_t side = clothSide(grains);
        return {grains + side * side, 6 * side * side};
    }
    if (preset == Preset::JellyInSand) {
        constexpr uint32_t sites = 24 * 24 * 24 + 30 * 30 * 30;
        return {grains + sites, 9 * sites};
    }
    return {grains, 0};
}

const char* presetName(Preset p) {
    static const char* n[] = {"Sand drop", "Sand column collapse", "Wet sand (sticky links)",
                              "Jelly in sand", "Cloth catches sand", "Wall shatter", "Mud", "Flesh ripping"};
    return n[(int)p];
}

bool hasDrySand(Preset p) { return p != Preset::WetSand && p != Preset::Shatter && p != Preset::Mud && p != Preset::Flesh; }

Pose gripAt(const Scene& s, size_t grip, float part) {
    Pose p = s.grips[grip];
    const auto& way = s.pulls[grip];
    const float half = 0.5f * way.turn * part;
    p.center = {p.center.x + way.travel.x * part, p.center.y + way.travel.y * part, p.center.z + way.travel.z * part};
    const Vec4 q = p.rotation;
    const float c = std::cos(half), a = std::sin(half);
    p.rotation = {c * q.x - a * q.y, c * q.y + a * q.x, c * q.z + a * q.w, c * q.w - a * q.z};
    return p;
}

Scene buildScene(Preset preset, uint32_t grains, uint32_t seed, bool packWall, bool fasterSand, bool wholeLayers) {
    Builder b;
    b.wholeLayers = wholeLayers;
    if (packWall && preset == Preset::Shatter) b.s.wall.lengths.resize(kMaxMaterials * 128);
    b.rng.seed(seed);
    const auto size = sceneBounds(preset, grains, packWall);
    b.s.pos.reserve(size.particles);
    b.s.vel.reserve(size.particles);
    b.s.phase.reserve(size.particles);
    setMaterials(b.s, fasterSand);
    float h = 1.5f, top = 3.0f;
    switch (preset) {
        case Preset::SandDrop: {
            h = halfWidth(grains, 0.12f);
            top = 2.4f * h;
            float f = 0.55f * h;
            b.sand(grains, {-f, 0.35f * h, -f}, f, f);
            break;
        }
        case Preset::SandColumn:
        case Preset::WetSand:
        case Preset::Mud: {
            h = halfWidth(grains, 0.05f);
            top = 2.0f * h;
            float f = 0.5f * std::cbrt(grains * D * D * D * 0.6f);
            if (preset == Preset::Mud) b.packed(grains, {-f, 0.0f, -f}, f, f);
            else b.sand(grains, {-f, 0.0f, -f}, f, f);
            if (preset == Preset::WetSand) {
                b.s.mat[SAND] = presetByKey(6)->value();
            }
            if (preset == Preset::Mud) {
                b.s.mat[SAND] = presetByKey(13)->value();
                b.s.matName[SAND] = presetByKey(13)->name;
            }
            break;
        }
        case Preset::JellyInSand: {
            h = halfWidth(grains, 0.12f);
            top = 2.4f * h;
            b.sand(grains, {-h + R, 0.0f, -h + R}, h - R, h - R);
            float y = grains * D * D * D * 1.2f / (4 * h * h) + 0.5f;
            b.solid({-0.45f * h, y, 0.0f}, 24, 24, 24, JELLY, {0, 0, 0}, nullptr);
            b.solid({0.45f * h, y + 0.2f, 0.15f * h}, 30, 30, 30, JELLY, {0, 0, 0}, sphere);
            b.round();
            break;
        }
        case Preset::ClothCatch: {
            h = std::max(1.2f, halfWidth(grains, 0.12f));
            top = 2.4f * h;
            int n = clothSide(grains);
            b.cloth({0, 0.9f * h, 0}, n, n, CLOTH);
            float f = 0.35f * h;
            b.sand(grains, {-f, 1.0f * h, -f}, f, f);
            top = std::max(top, 1.1f * h + grains * D * D * D * 1.3f / (4 * f * f));
            break;
        }
        case Preset::Shatter: {
            // Here the count sets the size of the wall: 5 : 3 : 0.5
            auto [nx, ny, nz, bd] = wallSize(grains);
            h = std::max(1.0f, 0.8f * nx * D);
            top = 1.5f * ny * D + 0.5f;
            b.solid({0, 0.5f * ny * D, 0}, nx, ny, nz, BRICK, {0, 0, 0}, nullptr);
            b.rough();
            b.solid({0.1f * h, 0.55f * ny * D, -0.75f * h}, bd, bd, bd, BALL, {0, 1.0f, 7.0f}, sphere);
            b.round();
            break;
        }
        case Preset::Flesh: {
            // The count sets the size of the slab. Its fibers run from one clamp to the other
            const auto [nx, ny, nz, grip, bar, over] = slabSize(grains);
            const float length = nx * D, y = 0.52f * length + 0.1f;
            h = 1.1f * length;
            top = y + length;
            Flesh flesh{nx, ny, nz};
            flesh.bundle = std::clamp(ny / 6.0f, 3.5f, 9.0f);
            flesh.skin = std::max(1.0f, ny / 16.0f);
            flesh.fat = ny / 8.0f;
            flesh.build();
            stopIfCancelled();
            // The catalog is for a slab of 1.6 m. A longer one weighs more on each fiber, and would sag further
            Material whole = presetByKey(16)->value();
            whole.linkStiffness *= length / 1.6f;
            for (int slot : {FLESH, TISSUE, FAT}) b.s.mat[slot] = whole;
            for (int slot : {TISSUE, FAT}) {
                b.s.mat[slot].linkStiffness *= Flesh::between;
                b.s.mat[slot].linkBreak *= Flesh::weaker;
                b.s.partOf[slot] = FLESH;
            }
            b.s.mat[CLAMP].look = Look::Metal;
            b.s.gripped = 1u << CLAMP;
            b.s.matName[FLESH] = presetByKey(16)->name;
            b.s.matName[TISSUE] = "Tissue";
            b.s.matName[FAT] = "Fat";
            b.s.matName[CLAMP] = "Clamps";
            auto cell = [nx = nx, nz = nz](int x, int y, int z) { return ((size_t)y * nz + z) * nx + x; };
            b.solid({0, y, 0}, nx, ny, nz, FLESH, {0, 0, 0}, nullptr,
                    [&, nx = nx, grip = grip](int x, int, int) { return x < grip ? heldBy(0) : x >= nx - grip ? heldBy(1) : 0; },
                    [&](int x, int y, int z, int X, int Y, int Z) -> Builder::Bond {
                        const auto [kind, strength] = flesh.bond(cell(x, y, z), cell(X, Y, Z));
                        return {uint32_t(kind == Flesh::Fiber ? FLESH : kind == Flesh::Between ? TISSUE : FAT), strength};
                    });
            Solid& slab = b.s.solids.back();
            slab.pattern = flesh.bundle;
            slab.paint.resize(flesh.cells.size());
            for (size_t i = 0; i < flesh.cells.size(); ++i) slab.paint[i] = flesh.paint(flesh.cells[i]);
            for (int side : {-1, 1}) {
                const float x = side * 0.5f * (length - grip * D);
                for (int up : {-1, 1})
                    b.solid({x, y + up * 0.5f * (ny + bar) * D, 0}, grip + 2 * over, bar, nz + 2 * over, CLAMP, {0, 0, 0}, nullptr,
                            [&](int, int, int) { return heldBy(side > 0); });
                b.s.grips.push_back({{x, y, 0}, {0, 0, 0, 1}});
                b.s.pulls.push_back({{side * 0.6f * length, 0, 0}, side * -0.4f});
            }
            b.s.focus = {0, 0.8f * y, 0};
            b.s.distance = 2.0f * length;
            break;
        }
        default: break;
    }
    b.s.boxMin = {-h, 0.0f, -h};
    b.s.boxMax = {h, top, h};
    b.finishLinks();
    b.s.substeps = hasDrySand(preset) ? presetByKey(1)->stepsFor(R, fasterSand) :
        preset == Preset::Mud ? presetByKey(13)->stepsFor(R) :
        preset == Preset::Flesh ? presetByKey(16)->stepsFor(R) : 20;
    return std::move(b.s);
}

// Sluice Vault uses the same lattice and colored native link passes as Shatter.
// A pinned outer jamb can hold the cold start without pinning the center.
Scene gritbreak::sluiceVault() {
    Builder b;
    b.s.boxMin=bayMin; b.s.boxMax=bayMax;
    b.s.ground=true; b.s.substeps=24;
    b.s.matCount=4;
    b.s.mat[0]=presetByKey(4)->value(); b.s.matName[0]="Sluice wall";
    b.s.mat[0].color[0]=.53f; b.s.mat[0].color[1]=.29f; b.s.mat[0].color[2]=.20f;
    b.s.mat[0].linkBreak=.047f;
    b.s.mat[1]=presetByKey(5)->value(); b.s.matName[1]="Cargo core";
    b.s.mat[1].color[0]=.98f; b.s.mat[1].color[1]=.66f; b.s.mat[1].color[2]=.20f;
    b.s.mat[1].density=1.45f; b.s.mat[1].friction=.21f;
    b.s.mat[2]=presetByKey(5)->value(); b.s.matName[2]="Iron rails";
    b.s.mat[2].color[0]=.12f; b.s.mat[2].color[1]=.48f; b.s.mat[2].color[2]=.49f;
    b.s.mat[3]=presetByKey(1)->value(); b.s.matName[3]="Scree";
    b.s.mat[3].color[0]=.37f; b.s.mat[3].color[1]=.32f; b.s.mat[3].color[2]=.27f;
    b.solid({0,.31f,0},5,31,65,0,{},nullptr,
        [](int,int y,int z)->uint32_t { return y==0 || z<2 || z>62 ? kFlagPinned : 0; },
        [](int,int y,int z,int,int Y,int Z) -> Builder::Bond {
            // Thin mortar planes create meaningful fracture lines, not pre-cut chunks.
            return {0, (y/7!=Y/7 || (z+(y/7%2)*5)/10!=(Z+(Y/7%2)*5)/10) ? .63f : 1.f};
        });
    b.rough();
    b.s.source.resize(b.s.pos.size(),1);
    b.solid({.55f,.132f,0},13,13,13,1,{},sphere);
    b.round();
    b.s.source.resize(b.s.pos.size(),cargoId);
    const auto pin=[](int,int,int)->uint32_t { return kFlagPinned; };
    for (float z : {-.665f,.665f})
        b.solid({.08f,.09f,z},145,9,2,2,{},nullptr,pin);
    for (float z : {-.36f,.36f})
        b.solid({1.285f,.075f,z},23,7,2,2,{},nullptr,pin);
    b.solid({1.505f,.115f,0},2,11,37,2,{},nullptr,pin);
    b.s.source.resize(b.s.pos.size(),3);
    // A shallow shoulder of loose stock leaves the centerline unobstructed.
    b.sand(300, {-.72f,0,-.60f},-.22f,-.32f);
    b.sand(300, {-.72f,0,.32f},-.22f,.60f);
    b.s.source.resize(b.s.pos.size(),4);
    b.finishLinks();
    return std::move(b.s);
}

// Catchhouse is a loading platform feeding a real suspended, corner-pinned fabric
// cradle. The same swept ram runs on its elevated service rail. No scripted cargo
// relocation or trigger-only collection.
Scene gritbreak::catchhouseVault(bool withNet) {
    Builder b;
    b.s.boxMin=bayMin; b.s.boxMax=bayMax;
    b.s.ground=true; b.s.substeps=24;
    b.s.matCount=4;
    b.s.mat[0]=presetByKey(4)->value(); b.s.matName[0]="Crushable stop";
    b.s.mat[0].color[0]=.66f; b.s.mat[0].color[1]=.29f; b.s.mat[0].color[2]=.14f;
    b.s.mat[0].linkBreak=.035f;
    b.s.mat[1]=presetByKey(5)->value(); b.s.matName[1]="Cargo core";
    b.s.mat[1].color[0]=.99f; b.s.mat[1].color[1]=.69f; b.s.mat[1].color[2]=.19f;
    b.s.mat[1].density=1.2f; b.s.mat[1].friction=.42f;
    b.s.mat[2]=presetByKey(5)->value(); b.s.matName[2]="Steel stage";
    b.s.mat[2].color[0]=.20f; b.s.mat[2].color[1]=.33f; b.s.mat[2].color[2]=.36f;
    b.s.mat[3]=presetByKey(3)->value(); b.s.matName[3]="Recovery fabric";
    b.s.mat[3].color[0]=.12f; b.s.mat[3].color[1]=.68f; b.s.mat[3].color[2]=.56f;
    b.s.mat[3].linkStiffness=1.1e7f; b.s.mat[3].linkBreak=.40f;
    b.s.mat[3].friction=.72f; b.s.mat[3].linkDamping=.72f;
    const auto pin=[](int,int,int)->uint32_t { return kFlagPinned; };
    // Physical shelf, rail posts and low side rails (not a hidden rigid floor under the net).
    b.solid({-.58f,.39f,0},61,3,35,2,{},nullptr,pin);
    for(float x:{-1.12f,-.12f})for(float z:{-.31f,.31f})
        b.solid({x,.20f,z},4,19,4,2,{},nullptr,pin);
    for(float x:{.06f,1.38f}) for(float z:{-.50f,.50f})
        b.solid({x,.15f,z},4,14,4,2,{},nullptr,pin);
    // Open-bottom crib: three elevated, narrow physical rim rails arrest runaway
    // cargo but cannot catch it if the suspended cloth is absent.
    // Low leading sill sits below the shelf: cargo clears it on the way down
    // but cannot roll backwards off the sagging fabric.
    b.solid({.06f,.27f,0},2,6,45,2,{},nullptr,pin);
    b.solid({1.28f,.38f,0},3,10,45,2,{},nullptr,pin);
    for(float z:{-.45f,.45f})
        b.solid({.72f,.38f,z},57,10,3,2,{},nullptr,pin);
    b.s.source.resize(b.s.pos.size(),3);
    // A light brittle lip makes the loading edge identifiable and physically disruptable.
    b.solid({.035f,.455f,0},2,3,13,0,{},nullptr,
        [](int,int y,int)->uint32_t{return y==0?kFlagPinned:0;});
    b.s.source.resize(b.s.pos.size(),1);
    b.solid({-.22f,.506f,0},9,9,9,1,{},sphere);
    b.round();
    b.s.source.resize(b.s.pos.size(),cargoId);
    if(withNet){
        b.cloth({.72f,netHeight,0},67,51,3);
        b.s.source.resize(b.s.pos.size(),netId);
    }
    b.finishLinks();
    return std::move(b.s);
}

// Same seed/identity in the material-law comparison. No fake sticky collision
// on the driver: the native Mud model acts between actual tailings particles.
Scene gritbreak::tailingsVault(bool wet) {
    Builder b;
    b.s.boxMin=bayMin; b.s.boxMax=bayMax;
    b.s.ground=true; b.s.substeps=24; b.s.matCount=4;
    b.s.mat[0]=presetByKey(4)->value(); b.s.matName[0]="Tailings stop";
    b.s.mat[0].linkBreak=.025f;
    b.s.mat[1]=presetByKey(5)->value(); b.s.matName[1]="Salvage";
    b.s.mat[1].color[0]=.99f; b.s.mat[1].color[1]=.69f; b.s.mat[1].color[2]=.19f;
    b.s.mat[1].density=1.2f; b.s.mat[1].friction=.32f;
    b.s.mat[2]=presetByKey(5)->value(); b.s.matName[2]="Steel lock";
    b.s.mat[2].color[0]=.18f; b.s.mat[2].color[1]=.46f; b.s.mat[2].color[2]=.46f;
    b.s.mat[3]=presetByKey(wet?13:1)->value(); b.s.matName[3]=wet?"Cohesive tailings":"Dry tailings";
    // Steel walls are pinned native grains, not colored diagram collision.
    const auto pin=[](int,int,int)->uint32_t {return kFlagPinned;};
    for(float z:{-.65f,.65f})b.solid({.08f,.10f,z},145,10,2,2,{},nullptr,pin);
    for(float z:{-.51f,.42f})b.solid({1.26f,.09f,z},24,9,2,2,{},nullptr,pin);
    b.solid({1.505f,.115f,-.04f},2,11,47,2,{},nullptr,pin);
    // Real guiding curb at the outside of the clean lane; leave open access to the brown bed.
    b.solid({.30f,.055f,-.53f},81,5,2,2,{},nullptr,pin);
    b.solid({.18f,.085f,-.16f},77,8,2,2,{},nullptr,pin);
    b.s.source.resize(b.s.pos.size(),3);
    b.solid({-.18f,.055f,-.32f},2,5,9,0,{},nullptr,
        [](int,int y,int)->uint32_t{return y==0?kFlagPinned:0;});
    b.s.source.resize(b.s.pos.size(),1);
    b.solid({-.50f,.102f,-.32f},9,9,9,1,{},sphere);b.round();
    b.s.source.resize(b.s.pos.size(),cargoId);
    const size_t first=b.s.pos.size();
    b.packed(1250,{.12f,0,-.14f},.72f,.14f);
    for(size_t i=first;i<b.s.phase.size();++i)b.s.phase[i]=(b.s.phase[i]&~255u)|3;
    b.s.source.resize(b.s.pos.size(),tailingsId);
    b.finishLinks();
    return std::move(b.s);
}

// Arcade Yard: three individually tagged native weak-seamed walls. Separate
// lattices meet debris only through ordinary contact; no hidden trigger kills.
Scene gritbreak::arcadeYard() {
    Builder b;
    b.s.boxMin=bayMin;b.s.boxMax=bayMax;b.s.ground=true;b.s.substeps=24;
    b.s.matCount=4;
    b.s.mat[0]=presetByKey(1)->value();b.s.matName[0]="Scree";
    b.s.mat[0].color[0]=.44f;b.s.mat[0].color[1]=.37f;b.s.mat[0].color[2]=.29f;
    b.s.mat[1]=presetByKey(4)->value();b.s.matName[1]="Brittle masonry";
    b.s.mat[1].linkBreak=.047f;
    b.s.mat[2]=presetByKey(10)->value();b.s.matName[2]="Concrete ribs";
    b.s.mat[2].linkBreak=.065f;
    b.s.mat[3]=presetByKey(5)->value();b.s.matName[3]="Pinned rail";
    b.s.mat[3].color[0]=.20f;b.s.mat[3].color[1]=.43f;b.s.mat[3].color[2]=.47f;
    const auto pin=[](int,int,int)->uint32_t{return kFlagPinned;};
    for(float z:{-.65f,.65f})b.solid({.08f,.045f,z},143,4,2,3,{},nullptr,pin);
    b.s.source.resize(b.s.pos.size(),3);
    // Ground-supported independent panels. Side lanes remain usable.
    // First two walls are broad and staggered, third is taller/narrower.
    for(unsigned lane=0;lane<arcadeTargetCount;++lane){
        const float x=lane==0?-.34f:lane==1?.25f:.89f;
        const int ny=lane==2?42:34;
        const int nz=lane==2?33:47;
        const float z=lane==0?-.10f:lane==1?.10f:0.f;
        const unsigned mat=lane==2?2:1;
        b.solid({x,.01f*(ny),z},5,ny,nz,mat,{},nullptr,
            [](int,int y,int)->uint32_t{return y==0?kFlagPinned:0;},
            [mat](int,int y,int z,int,int Y,int Z)->Builder::Bond{
                return {mat,(y/7!=Y/7||(z+(y/7%2)*5)/10!=(Z+(Y/7%2)*5)/10)?.65f:1.f};
            });
        b.rough();
        b.s.source.resize(b.s.pos.size(),arcadeTargetFirst+lane);
    }
    // Finite loose stock in the gaps: each physical hit can spill real debris
    // into an adjacent wall or heave the stock up. No scripted spawn or cull.
    b.wholeLayers=false;
    b.sand(2500,{-.24f,0,-.40f},.15f,.40f);
    b.sand(2500,{.35f,0,-.40f},.79f,.40f);
    b.sand(2500,{1.00f,0,-.53f},1.47f,.53f);
    b.s.source.resize(b.s.pos.size(),arcadeStockId);
    b.finishLinks();
    return std::move(b.s);
}

// Transfer works: a weak suspended carrier above an independent brittle receiver.
// Falling native solids and stock, not a timed event, do the secondary work.
Scene gritbreak::transferWorks(bool downstream,bool heldCarrier){
    Builder b;b.s.boxMin=bayMin;b.s.boxMax=bayMax;b.s.ground=true;b.s.substeps=24;b.s.matCount=4;
    b.s.mat[0]=presetByKey(1)->value();b.s.matName[0]="Bulk shot";
    b.s.mat[0].color[0]=.61f;b.s.mat[0].color[1]=.42f;b.s.mat[0].color[2]=.21f;
    b.s.mat[1]=presetByKey(5)->value();b.s.matName[1]="Carrier steel";
    b.s.mat[1].linkBreak=.12f;
    b.s.mat[2]=presetByKey(4)->value();b.s.matName[2]="Brittle receiver";
    b.s.mat[2].linkBreak=.023f;b.s.mat[2].color[0]=.48f;b.s.mat[2].color[1]=.59f;b.s.mat[2].color[2]=.55f;
    b.s.mat[3]=presetByKey(5)->value();b.s.matName[3]="Fixed gantry";
    b.s.mat[3].color[0]=.20f;b.s.mat[3].color[1]=.33f;b.s.mat[3].color[2]=.40f;
    const auto pin=[](int,int,int)->uint32_t{return kFlagPinned;};
    // Side rails and support towers cannot be struck through the center lane.
    for(float z:{-.65f,.65f})b.solid({.08f,.045f,z},143,4,2,3,{},nullptr,pin);
    for(float z:{-.46f,.46f})b.solid({-.68f,.40f,z},5,39,5,3,{},nullptr,pin);
    b.s.source.resize(b.s.pos.size(),3);
    // Perimeter-supported breakaway slab with a weaker upstream seam.
    // The same solid lattice has pinned and unpinned grains; no detach script.
    // Align the Tripworks carrier and stock nearer the independent receiving tiles.
    const float feedOffset=downstream?.26f:0.f;
    b.solid({-.04f+feedOffset,.70f,0},57,7,43,1,{},nullptr,
        [heldCarrier](int x,int,int z)->uint32_t{return heldCarrier||x<8||x>49||z<5||z>37?kFlagPinned:0;},
        [](int x,int,int,int X,int,int)->Builder::Bond{
            return {1,(x<11)!=(X<11)?.75f:1.f};});
    b.s.source.resize(b.s.pos.size(),arcadeTargetFirst);
    // Two independent supported receiver trays below the carrier.
    // Their upper bounds are well below a fully raised striker.
    for(unsigned i=0;i<2;++i){
        if(downstream&&i){
            // Three short independently supported tiles catch the measured
            // descending stream. A centered sacrificial seam concentrates the load, with
            // no changed material coefficient or scripted support release.
            for(float z:{-.24f,0.f,.24f})
                b.solid({.70f,.30f,z},13,3,12,2,{},
                    [](float x,float y,float)->bool{return std::abs(x)>.51f||y<.5f;},
                    [](int x,int,int)->uint32_t{return x<2||x>10?kFlagPinned:0;},
                    [](int x,int,int,int X,int,int)->Builder::Bond{return {2,(x<6)!=(X<6)?.60f:1.f};});
        }else b.solid({i?.32f:-.23f,.30f,0},26,5,37,2,{},nullptr,
            [](int x,int,int z)->uint32_t{return x==0||x==25||z<3||z>33?kFlagPinned:0;},
            [](int,int y,int z,int,int Y,int Z)->Builder::Bond{
                return {2,(y/6!=Y/6||z/8!=Z/8)?.60f:1.f};});
        b.s.source.resize(b.s.pos.size(),arcadeTargetFirst+1+i);
    }
    b.wholeLayers=false;
    b.sand(6500,{-.50f+feedOffset,.785f,-.35f},.47f+feedOffset,.35f);
    b.sand(1000,{.78f,0,-.48f},1.37f,.48f);
    b.s.source.resize(b.s.pos.size(),arcadeStockId);
    b.finishLinks();return std::move(b.s);
}
Scene gritbreak::twinBins(bool heldSecond){
    Builder b;b.s.boxMin=bayMin;b.s.boxMax=bayMax;b.s.ground=true;b.s.substeps=24;b.s.matCount=4;
    b.s.mat[0]=presetByKey(1)->value();b.s.matName[0]="Bulk shot";
    b.s.mat[0].color[0]=.61f;b.s.mat[0].color[1]=.42f;b.s.mat[0].color[2]=.21f;
    b.s.mat[1]=presetByKey(5)->value();b.s.matName[1]="Carrier steel";b.s.mat[1].linkBreak=.12f;
    b.s.mat[2]=presetByKey(4)->value();b.s.matName[2]="Brittle receiver";
    b.s.mat[2].linkBreak=.023f;b.s.mat[2].color[0]=.48f;b.s.mat[2].color[1]=.59f;b.s.mat[2].color[2]=.55f;
    b.s.mat[3]=presetByKey(5)->value();b.s.matName[3]="Fixed gantry";
    b.s.mat[3].color[0]=.20f;b.s.mat[3].color[1]=.33f;b.s.mat[3].color[2]=.40f;
    const auto pin=[](int,int,int)->uint32_t{return kFlagPinned;};
    for(float z:{-.65f,.65f})b.solid({.08f,.045f,z},143,4,2,3,{},nullptr,pin);
    b.s.source.resize(b.s.pos.size(),3);
    // Separate elevated steel bins with identical geometry and two finite loose loads.
    // A central gap allows a controlled second charge, rather than an event trigger.
    for(int i=0;i<2;++i){
        const float cx=i?.82f:-.43f;
        b.solid({cx,.70f,0},57,7,43,1,{},nullptr,
            [i,heldSecond](int x,int,int z)->uint32_t{return (heldSecond&&i==1)||x<8||x>49||z<5||z>37?kFlagPinned:0;},
            [](int x,int,int,int X,int,int)->Builder::Bond{return {1,(x<11)!=(X<11)?.75f:1.f};});
        b.s.source.resize(b.s.pos.size(),arcadeTargetFirst+i);
    }
    // Actual separate lower contact tiles, with opposed shoulders and weak centre seam.
    for(float cx:{.31f,1.34f})for(float z:{-.24f,0.f,.24f})
        b.solid({cx,.30f,z},13,3,12,2,{} ,
            [](float x,float y,float)->bool{return std::abs(x)>.51f||y<.5f;},
            [](int x,int,int)->uint32_t{return x<2||x>10?kFlagPinned:0;},
            [](int x,int,int,int X,int,int)->Builder::Bond{return {2,(x<6)!=(X<6)?.60f:1.f};});
    b.s.source.resize(b.s.pos.size(),arcadeTargetFirst+2);
    b.wholeLayers=false;
    b.sand(6500,{-.89f,.785f,-.35f},.08f,.35f);
    b.sand(6500,{.36f,.785f,-.35f},1.33f,.35f);
    b.s.source.resize(b.s.pos.size(),arcadeStockId);
    b.finishLinks();return std::move(b.s);
}

 // Silo Spill: gravity-fed bulk release through a destructible vertical gate.
 // The receiver lane is below the raised bin. Only actual contact changes it.
Scene gritbreak::siloSpill(bool heldGate){
    Builder b;b.s.boxMin=bayMin;b.s.boxMax=bayMax;b.s.ground=true;b.s.substeps=24;b.s.matCount=4;
    b.s.mat[0]=presetByKey(1)->value(); b.s.matName[0]="Bulk sand";
    b.s.mat[0].color[0]=.72f;b.s.mat[0].color[1]=.48f;b.s.mat[0].color[2]=.22f;
    b.s.mat[1]=presetByKey(4)->value();b.s.matName[1]="Retainer";
    b.s.mat[1].linkBreak=.023f;
    b.s.mat[2]=presetByKey(4)->value();b.s.matName[2]="Apron tiles";
    b.s.mat[2].linkBreak=.023f;b.s.mat[2].color[0]=.38f;b.s.mat[2].color[1]=.65f;b.s.mat[2].color[2]=.52f;
    b.s.mat[3]=presetByKey(5)->value();b.s.matName[3]="Silo frame";
    b.s.mat[3].color[0]=.20f;b.s.mat[3].color[1]=.33f;b.s.mat[3].color[2]=.40f;
    const auto pin=[](int,int,int)->uint32_t{return kFlagPinned;};
    // Raised floor, rear wall and side walls physically contain the bulk.
    b.solid({-.74f,.24f,0},52,3,42,3,{},nullptr,pin);
    b.solid({-.86f,.53f,0},3,28,44,3,{},nullptr,pin);
    for(float z:{-.43f,.43f})b.solid({-.74f,.53f,z},52,28,3,3,{},nullptr,pin);
    b.s.source.resize(b.s.pos.size(),3);
    // Lower edge and outer jambs remain anchored; the inner panel fractures.
    b.solid({-.205f,.54f,0},3,27,40,1,{},nullptr,
        [heldGate](int,int y,int z)->uint32_t{return heldGate||y<2||z<2||z>37?kFlagPinned:0;},
        [](int,int y,int z,int,int Y,int Z)->Builder::Bond{
            return {1,(y/5!=Y/5||z/8!=Z/8)?.55f:1.f};});
    b.s.source.resize(b.s.pos.size(),arcadeTargetFirst);
    for(float x:{.03f,.29f}){
        b.solid({x,.12f,0},11,3,32,2,{},nullptr,
            [](int x,int,int)->uint32_t{return x==0||x==10?kFlagPinned:0;},
            [](int x,int,int,int X,int,int)->Builder::Bond{return {2,(x<5)!=(X<5)?.55f:1.f};});
        b.s.source.resize(b.s.pos.size(),arcadeTargetFirst+(x<.1f?1:2));
    }
    b.wholeLayers=false;
    b.sand(22000,{-.81f,.28f,-.37f},-.245f,.37f);
    b.s.source.resize(b.s.pos.size(),arcadeStockId);
    b.finishLinks();return std::move(b.s);
}
// Scrap Bank: traverse or plough a free-spreading, finite central mound. No gate.
Scene gritbreak::scrapBank(){
    Builder b;b.s.boxMin=bayMin;b.s.boxMax=bayMax;b.s.ground=true;b.s.substeps=24;b.s.matCount=4;
    b.s.mat[0]=presetByKey(1)->value();b.s.matName[0]="Loose scrap";
    b.s.mat[0].color[0]=.72f;b.s.mat[0].color[1]=.42f;b.s.mat[0].color[2]=.19f;
    b.s.mat[1]=presetByKey(4)->value();b.s.matName[1]="Brittle panels";b.s.mat[1].linkBreak=.047f;
    b.s.mat[2]=presetByKey(10)->value();b.s.matName[2]="Concrete ribs";b.s.mat[2].linkBreak=.065f;
    b.s.mat[3]=presetByKey(5)->value();b.s.matName[3]="Fixed boundary";
    const auto pin=[](int,int,int)->uint32_t{return kFlagPinned;};
    for(float z:{-.65f,.65f})b.solid({.08f,.045f,z},143,4,2,3,{},nullptr,pin);
    // Fixed low flanks keep a genuine narrow central stock channel and open side paths.
    for(float z:{-.235f,.235f})b.solid({.01f,.22f,z},38,22,2,3,{},nullptr,pin);
    b.s.source.resize(b.s.pos.size(),3);
    // Three targets well beyond the bank; side gaps are genuine alternative lines.
    for(unsigned i=0;i<3;++i){
        const float x=.56f+.40f*i;
        const float z=i==1?-.20f:.16f;
        b.solid({x,.25f,z},5,25,20,1,{},nullptr,
            [](int,int y,int)->uint32_t{return y==0?kFlagPinned:0;},
            [](int,int y,int z,int,int Y,int Z)->Builder::Bond{return {1,(y/6!=Y/6||z/6!=Z/6)?.60f:1.f};});
        b.s.source.resize(b.s.pos.size(),arcadeTargetFirst+i);
    }
    b.wholeLayers=false;
    b.sand(8000,{-.14f,0,-.13f},.24f,.13f);
    b.s.source.resize(b.s.pos.size(),arcadeStockId);
    b.finishLinks();return std::move(b.s);
}
// A linked cantilever over independent native receiver trays.
Scene gritbreak::cantileverHall(bool heldTower){
    Builder b;b.s.boxMin=bayMin;b.s.boxMax=bayMax;b.s.ground=true;b.s.substeps=24;b.s.matCount=4;
    b.s.mat[0]=presetByKey(1)->value();b.s.matName[0]="Loose ballast";
    b.s.mat[1]=presetByKey(5)->value();b.s.matName[1]="Tower lattice";b.s.mat[1].linkBreak=.16f;
    b.s.mat[1].color[0]=.65f;b.s.mat[1].color[1]=.52f;b.s.mat[1].color[2]=.31f;
    b.s.mat[2]=presetByKey(4)->value();b.s.matName[2]="Receiver trays";b.s.mat[2].linkBreak=.023f;
    b.s.mat[2].color[0]=.37f;b.s.mat[2].color[1]=.67f;b.s.mat[2].color[2]=.57f;
    b.s.mat[3]=presetByKey(5)->value();b.s.matName[3]="Fixed rails";
    const auto pin=[](int,int,int)->uint32_t{return kFlagPinned;};
    for(float z:{-.65f,.65f})b.solid({.08f,.045f,z},143,4,2,3,{},nullptr,pin);
    b.s.source.resize(b.s.pos.size(),3);
    b.solid({-.19f,.46f,0},39,46,22,1,{},
        [](float x,float y,float)->bool{return x<=-.33f||y>=.66f;},
        [heldTower](int,int y,int)->uint32_t{return heldTower||y<2?kFlagPinned:0;},
        [](int,int y,int,int,int Y,int)->Builder::Bond{return {1,(y<8)!=(Y<8)?.7f:1.f};});
    b.s.source.resize(b.s.pos.size(),arcadeTargetFirst);
    for(int i=0;i<2;++i){
        b.solid({.14f,i?.14f:.38f,0},18,3,22,2,{},nullptr,
            [](int x,int,int)->uint32_t{return x<2||x>15?kFlagPinned:0;},
            [](int x,int,int,int X,int,int)->Builder::Bond{return {2,(x<9)!=(X<9)?.55f:1.f};});
        b.s.source.resize(b.s.pos.size(),arcadeTargetFirst+1+i);
    }
    b.wholeLayers=false;b.sand(5000,{.62f,0,-.36f},1.40f,.36f);
    b.s.source.resize(b.s.pos.size(),arcadeStockId);
    b.finishLinks();return std::move(b.s);
}
// A real two-coupon hydraulic stand. The broad head is ONE existing native
// kinematic grip, not a sphere, and its contact grains do not score.
Scene gritbreak::pressHall(){
    Builder b;b.s.boxMin=bayMin;b.s.boxMax=bayMax;b.s.ground=true;b.s.substeps=24;b.s.matCount=3;
    b.s.mat[0]=presetByKey(1)->value();b.s.matName[0]="Loose scrap";
    b.s.mat[1]=presetByKey(4)->value();b.s.matName[1]="Brittle test beams";b.s.mat[1].linkBreak=.040f;
    b.s.mat[1].color[0]=.65f;b.s.mat[1].color[1]=.43f;b.s.mat[1].color[2]=.19f;
    b.s.mat[2]=presetByKey(5)->value();b.s.matName[2]="Press and fixed foundation";
    b.s.mat[2].color[0]=.32f;b.s.mat[2].color[1]=.62f;b.s.mat[2].color[2]=.62f;
    for(float z:{-.29f,.29f}) b.solid({0,.14f,z},52,14,4,2,{},nullptr,[](int,int,int)->uint32_t{return kFlagPinned;});
    b.s.source.resize(b.s.pos.size(),3);
    for(int i=0;i<2;++i){
        b.solid({i? .27f:-.27f,.31f,0},24,4,30,1,{},nullptr,
            [](int,int,int z)->uint32_t{return z<6||z>23?kFlagPinned:0;},
            [](int,int,int z,int,int,int Z)->Builder::Bond{return {1,(z<15)!=(Z<15)?.55f:1.f};});
        b.s.source.resize(b.s.pos.size(),arcadeTargetFirst+i);
    }
    // Every head grain is driven by the same grip transform. Head contacts
    // travel smoothly over the substeps; no target position or bond is edited.
    b.s.grips.push_back({{0,pressTop,0},{0,0,0,1}});
    b.solid({0,pressTop,0},51,4,12,2,{},nullptr,[](int,int,int)->uint32_t{return heldBy(0);});
    b.s.source.resize(b.s.pos.size(),pressHeadId);
    b.wholeLayers=false;b.sand(2400,{.63f,0,-.21f},1.38f,.21f);
    b.s.source.resize(b.s.pos.size(),arcadeStockId);
    b.finishLinks();return std::move(b.s);
}


// Editable Arcade layout v1. Units are whole centimetres, lattice dimensions
// are grain counts at the existing 2 cm pitch; no imported mesh or GPU code.
namespace {
void validateArena(const gritbreak::ArenaSpec& a) {
    using namespace gritbreak;
    if(a.solids.size()<2||a.solids.size()+a.stock.size()>64)
        throw std::runtime_error("Arena: expected 2-64 total objects");
    unsigned total=0,mask=0;
    std::array<unsigned,3> movable{};
    struct Bounds { float x,y,z,X,Y,Z; };
    std::vector<Bounds> boxes;
    auto place=[&](Bounds b){
        if(b.x<bayMin.x-.0001f||b.y<-.0001f||b.z<bayMin.z-.0001f||
           b.X>bayMax.x+.0001f||b.Y>bayMax.y+.0001f||b.Z>bayMax.z+.0001f)
            throw std::runtime_error("Arena: object outside playable bounds");
        for(const auto& c:boxes)
            if(b.x<c.X-.0001f&&b.X>c.x+.0001f&&b.y<c.Y-.0001f&&b.Y>c.y+.0001f&&b.z<c.Z-.0001f&&b.Z>c.z+.0001f)
                throw std::runtime_error("Arena: overlapping initial objects");
        // Keep the spawn clear for the widest roster collider.
        if(b.x<start.x+.255f&&b.X>start.x-.255f&&b.y<.51f&&b.z<.255f&&b.Z>-.255f)
            throw std::runtime_error("Arena: reserved starting lane obstructed");
        boxes.push_back(b);
    };
    for(const auto& o:a.solids){
        if(o.target< -1||o.target>2||o.material<1||o.material>3||o.support<0||o.support>3||
           o.seam<20||o.seam>100||o.nx<2||o.nx>145||o.ny<2||o.ny>55||o.nz<2||o.nz>68||
           o.x< -136||o.x>155||o.y<0||o.y>110||o.z< -68||o.z>68)
            throw std::runtime_error("Arena: invalid solid dimensions or role");
        if(o.target<0?(o.material!=3||o.support!=2):(o.material==3||o.support==2))
            throw std::runtime_error("Arena: fixed hardware vs breakable target role");
        if(o.support==3&&o.nz<5)throw std::runtime_error("Arena: shoulder support needs 5+ depth cells");
        if(o.target>=0){
            mask|=1u<<o.target;
            movable[o.target]+=unsigned(o.nx*(o.ny-(o.support==1?1:0))*(o.nz-(o.support==3?4:0)));
        }
        total+=unsigned(o.nx*o.ny*o.nz);
        if(total>60000)throw std::runtime_error("Arena: 60000-grain authoring budget exceeded");
        place({(o.x-o.nx)*.01f,(o.y-o.ny)*.01f,(o.z-o.nz)*.01f,(o.x+o.nx)*.01f,(o.y+o.ny)*.01f,(o.z+o.nz)*.01f});
    }
    if(std::popcount(mask)<2)throw std::runtime_error("Arena: at least two independent target groups required");
    const auto& c=a.contract;
    if(c.enabled<0||c.enabled>1||c.percent<1||c.percent>100||c.groups<2||c.groups>3||
       c.displaced<1||c.displaced>60000||c.seconds<5||c.seconds>300||c.protectedGroup<0||c.protectedGroup>3)
        throw std::runtime_error("Arena: invalid authored contract settings");
    if(c.enabled){
        unsigned eligible=mask, available=0;
        if(c.protectedGroup){
            const auto protectedBit=1u<<(c.protectedGroup-1);
            if(!(mask&protectedBit))throw std::runtime_error("Arena: protected group is absent");
            eligible&=~protectedBit;
        }
        for(unsigned i=0;i<3;++i)if(eligible&(1u<<i))available+=movable[i];
        if(c.groups>std::popcount(eligible)||unsigned(c.displaced)>available)
            throw std::runtime_error("Arena: contract requests unavailable demolition groups or movable grains");
    }
    for(const auto& o:a.stock){
        if(o.count<1||o.count>30000||o.x< -136||o.hiX>155||o.z< -68||o.hiZ>68||
           o.x>155||o.hiX< -136||o.z>68||o.hiZ< -68||o.hiX-o.x<8||o.hiZ-o.z<8||o.y<0||o.y>110)
            throw std::runtime_error("Arena: invalid stock bounds or count");
        total+=unsigned(o.count);
        if(total>60000)throw std::runtime_error("Arena: 60000-grain authoring budget exceeded");
        const float loX=o.x*.01f,loZ=o.z*.01f,hiX=o.hiX*.01f,hiZ=o.hiZ*.01f;
        const int nx=std::max(1,int((hiX-loX)/.0224f-.5f)),nz=std::max(1,int((hiZ-loZ)/.0224f-.5f));
        const float top=o.y*.01f+.0205f+float((o.count-1)/(nx*nz))*.0144f;
        place({loX,o.y*.01f,loZ,hiX,top,hiZ});
    }
}
}
gritbreak::ArenaSpec gritbreak::readArena(std::istream& in){
    ArenaSpec s;std::string line;unsigned lineno=0;bool header=false,seedSeen=false,done=false,contractSeen=false;int version=0;
    // A character-level bounded read avoids allocating attacker-sized lines.
    for(char ch;in.get(ch);){
        if(ch!='\n'){if(line.size()>=256)throw std::runtime_error("Arena: line too long");line+=ch;continue;}
        ++lineno;
        if(lineno>256)throw std::runtime_error("Arena: too many lines");
        std::istringstream row(line.substr(0,line.find('#')));row.imbue(std::locale::classic());line.clear();
        std::string key,extra;if(!(row>>key))continue;
        bool ok=true;
        if(!header){ok=key=="GRITARENA"&&bool(row>>version)&&(version==1||version==2||version==3);header=ok;}
        else if(done)ok=false;
        else if(key=="seed"&&!seedSeen){long long seed=-1;ok=bool(row>>seed)&&seed>=0&&seed<=4294967295LL;if(ok)s.seed=static_cast<unsigned>(seed);seedSeen=ok;}
        else if(key=="contract"&&version>=2&&!contractSeen){
            auto& c=s.contract;
            ok=bool(row>>c.enabled>>c.percent>>c.groups>>c.displaced>>c.seconds);
            if(ok&&version==3)ok=bool(row>>c.protectedGroup)&&c.protectedGroup!=0;
            contractSeen=ok;
        }
        else if(key=="solid"){ArenaSolid o{};ok=bool(row>>o.target>>o.material>>o.support>>o.seam>>o.x>>o.y>>o.z>>o.nx>>o.ny>>o.nz);if(ok)s.solids.push_back(o);}
        else if(key=="stock"){ArenaStock o{};ok=bool(row>>o.count>>o.x>>o.y>>o.z>>o.hiX>>o.hiZ);if(ok)s.stock.push_back(o);}
        else if(key=="end"){done=true;}
        else ok=false;
        if(!ok||row>>extra)throw std::runtime_error("Arena: malformed line "+std::to_string(lineno));
        if(s.solids.size()+s.stock.size()>64)throw std::runtime_error("Arena: too many objects");
    }
    if(in.bad()||!line.empty()||!header||!seedSeen||!done||(version>=2&&!contractSeen))throw std::runtime_error("Arena: incomplete file (final newline required)");
    validateArena(s);return s;
}
void gritbreak::writeArena(std::ostream& out,const ArenaSpec& s){
    validateArena(s);
    // Assemble in classic locale so save/reopen is independent of machine locale.
    std::ostringstream data;data.imbue(std::locale::classic());
    const bool custom=s.contract!=ArenaContract{};
    data<<"GRITARENA "<<(s.contract.protectedGroup?3:custom?2:1)<<"\nseed "<<s.seed<<'\n';
    if(custom){const auto& c=s.contract;data<<"contract "<<c.enabled<<' '<<c.percent<<' '<<c.groups<<' '<<c.displaced<<' '<<c.seconds;
        if(c.protectedGroup)data<<' '<<c.protectedGroup;
        data<<'\n';}
    for(const auto& o:s.solids)data<<"solid "<<o.target<<' '<<o.material<<' '<<o.support<<' '<<o.seam<<' '<<o.x<<' '<<o.y<<' '<<o.z<<' '<<o.nx<<' '<<o.ny<<' '<<o.nz<<'\n';
    for(const auto& o:s.stock)data<<"stock "<<o.count<<' '<<o.x<<' '<<o.y<<' '<<o.z<<' '<<o.hiX<<' '<<o.hiZ<<'\n';
    data<<"end\n";out<<data.str();
    if(!out)throw std::runtime_error("Arena: write failed");
}
Scene gritbreak::authoredArena(const ArenaSpec& a){
    validateArena(a);Builder b;b.rng.seed(a.seed);
    b.s.boxMin=bayMin;b.s.boxMax=bayMax;b.s.ground=true;b.s.substeps=24;b.s.matCount=4;
    b.s.mat[0]=presetByKey(1)->value();b.s.matName[0]="Loose stock";
    b.s.mat[1]=presetByKey(4)->value();b.s.matName[1]="Brittle masonry";b.s.mat[1].linkBreak=.047f;
    b.s.mat[2]=presetByKey(10)->value();b.s.matName[2]="Concrete ribs";b.s.mat[2].linkBreak=.065f;
    b.s.mat[3]=presetByKey(5)->value();b.s.matName[3]="Pinned rail";b.s.mat[3].color[0]=.2f;b.s.mat[3].color[1]=.43f;b.s.mat[3].color[2]=.47f;
    for(const auto& o:a.solids){
        b.solid({o.x*.01f,o.y*.01f,o.z*.01f},o.nx,o.ny,o.nz,o.material,{},nullptr,
            [o](int,int y,int z)->uint32_t{return o.support==2||(o.support==1&&y==0)||(o.support==3&&(z<2||z>=o.nz-2))?kFlagPinned:0;},
            [o](int,int y,int z,int,int Y,int Z)->Builder::Bond{
                return {unsigned(o.material),(y/7!=Y/7||z/10!=Z/10)?o.seam*.01f:1.f};});
        b.s.source.resize(b.s.pos.size(),o.target<0?3:arcadeTargetFirst+o.target);
    }
    b.wholeLayers=false;
    for(const auto& o:a.stock){b.sand(o.count,{o.x*.01f,o.y*.01f,o.z*.01f},o.hiX*.01f,o.hiZ*.01f);b.s.source.resize(b.s.pos.size(),arcadeStockId);}
    b.finishLinks();
    return std::move(b.s);
}

// GPL-3.0-only. Isolation Works uses the ordinary authoring builder;
// no scoreboard-only geometry, scripted fractures, or invisible protection.
Scene gritbreak::isolationWorks(){
    ArenaSpec a;
    a.seed=137;
    a.solids={
        {0,1,1,45,-24,26,-40,5,26,21},
        {1,1,1,50,85,29,40,5,29,21},
        {2,2,1,100,39,27,0,11,27,13},
        {-1,3,2,100,14,4,-64,38,4,2},
        {-1,3,2,100,24,4,64,38,4,2}};
    a.stock={{1800,68,0,-56,133,-23},{1600,-13,0,25,50,54}};
    Scene scene=authoredArena(a);
    scene.matName[2]="Protected service core";
    scene.mat[2].color[0]=.18f; scene.mat[2].color[1]=.68f; scene.mat[2].color[2]=.56f;
    return scene;
}
