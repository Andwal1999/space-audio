#include "space/geometry/RoomShape.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace space::geometry {

namespace {
constexpr double kPi = 3.14159265358979323846;

struct Named { ShapeKind kind; const char* name; };
constexpr Named kNames[] = {
    {ShapeKind::Box, "shoebox"}, {ShapeKind::Cube, "cube"}, {ShapeKind::Irregular, "irregular"},
    {ShapeKind::RoundedBox, "rounded"}, {ShapeKind::VaultedHall, "vaulted"}, {ShapeKind::Tunnel, "tunnel"},
    {ShapeKind::Cathedral, "cathedral"}, {ShapeKind::ConcertHall, "concert_hall"}, {ShapeKind::IndustrialHall, "industrial_hall"},
    {ShapeKind::Cylinder, "cylinder"}, {ShapeKind::Dome, "dome"}, {ShapeKind::Ellipsoid, "ellipsoid"}, {ShapeKind::Sphere, "sphere"},
};

/** 2D point with a flag telling whether the edge from this point to the next one is part of a curve. */
struct P2 { double u, z; bool curvedNext = false; };

/** Superellipse quarter arc exponent from the curvature parameter: 1 = straight line, 2 = ellipse. */
double exponentFrom(double curvature) { return 1.0 + std::clamp(curvature, 0.0, 1.0); }

/**
 * Arch over a span [u0, u1] springing at height z0 with rise h: superellipse |x|^p + |z/h|^p = 1.
 * Appends the points from u1 (right springing) to u0 (left springing), excluding the springing points.
 * When p == 1 the result is a gable (two straight slopes, apex point only).
 */
void appendArch(std::vector<P2>& out, double u0, double u1, double z0, double h, double p, int segments) {
    const double c = 0.5 * (u0 + u1), half = 0.5 * (u1 - u0);
    if (h <= 1e-9) return;
    if (p <= 1.0001) { // straight slopes: a planar gable, no curved faces
        out.push_back({c, z0 + h, false});
        return;
    }
    // Parametrise by angle; points from right springing (t = 0) over the apex to the left (t = pi).
    for (int i = 1; i < segments; ++i) {
        const double t = kPi * i / segments;
        const double ct = std::cos(t), st = std::sin(t);
        const double x = (ct >= 0 ? 1 : -1) * std::pow(std::abs(ct), 2.0 / p);
        const double z = std::pow(std::abs(st), 2.0 / p);
        out.push_back({c + half * x, z0 + h * z, true});
    }
}

/** Extrude a closed profile (u, z) along the length axis. axis 0: u = y, extruded along x; axis 1: u = x, along y. */
void extrudeProfile(RoomMesh& m, std::vector<P2> prof, int axis, double length) {
    // Orientation does not matter (finalize() orients the triangles), but the profile must be simple.
    auto P = [&](double u, double z, double s) { return axis == 0 ? Vec3{s, u, z} : Vec3{u, s, z}; };
    const std::size_t n = prof.size();
    // Straight edges -> one planar face each; runs of curved edges -> one smooth face sharing vertices.
    std::size_t start = 0;
    // Start at a vertex whose previous edge is straight so curved runs are not split at the seam.
    for (std::size_t i = 0; i < n; ++i)
        if (!prof[(i + n - 1) % n].curvedNext) { start = i; break; }
    std::size_t i = 0;
    while (i < n) {
        const std::size_t a = (start + i) % n;
        if (!prof[a].curvedNext) {
            const std::size_t b = (a + 1) % n;
            const int f = m.addFace(false);
            const auto v0 = m.addVertex(P(prof[a].u, prof[a].z, 0)), v1 = m.addVertex(P(prof[b].u, prof[b].z, 0));
            const auto v2 = m.addVertex(P(prof[b].u, prof[b].z, length)), v3 = m.addVertex(P(prof[a].u, prof[a].z, length));
            m.addTriangle(v0, v1, v2, f);
            m.addTriangle(v0, v2, v3, f);
            ++i;
            continue;
        }
        const int f = m.addFace(true);
        std::size_t k = a;
        auto lo = m.addVertex(P(prof[k].u, prof[k].z, 0)), hi = m.addVertex(P(prof[k].u, prof[k].z, length));
        while (i < n && prof[k].curvedNext) {
            const std::size_t b = (k + 1) % n;
            const auto lo2 = m.addVertex(P(prof[b].u, prof[b].z, 0)), hi2 = m.addVertex(P(prof[b].u, prof[b].z, length));
            m.addTriangle(lo, lo2, hi2, f);
            m.addTriangle(lo, hi2, hi, f);
            lo = lo2; hi = hi2; k = b; ++i;
        }
    }
    for (double s : {0.0, length}) {
        const int f = m.addFace(false);
        std::vector<std::uint32_t> poly;
        for (const auto& q : prof) poly.push_back(m.addVertex(P(q.u, q.z, s)));
        m.addPolygon(poly, f);
    }
}

/** Plan polygon (x, y) extruded vertically from z = 0 to the plane z = top(x). */
void extrudePlan(RoomMesh& m, const std::vector<P2>& plan, double h0, double slope) {
    auto top = [&](double x) { return h0 - slope * x; };
    const std::size_t n = plan.size();
    std::size_t start = 0;
    for (std::size_t i = 0; i < n; ++i)
        if (!plan[(i + n - 1) % n].curvedNext) { start = i; break; }
    std::size_t i = 0;
    while (i < n) {
        const std::size_t a = (start + i) % n;
        if (!plan[a].curvedNext) {
            const std::size_t b = (a + 1) % n;
            const int f = m.addFace(false);
            const auto v0 = m.addVertex({plan[a].u, plan[a].z, 0}), v1 = m.addVertex({plan[b].u, plan[b].z, 0});
            const auto v2 = m.addVertex({plan[b].u, plan[b].z, top(plan[b].u)}), v3 = m.addVertex({plan[a].u, plan[a].z, top(plan[a].u)});
            m.addTriangle(v0, v1, v2, f);
            m.addTriangle(v0, v2, v3, f);
            ++i;
            continue;
        }
        const int f = m.addFace(true);
        std::size_t k = a;
        auto lo = m.addVertex({plan[k].u, plan[k].z, 0}), hi = m.addVertex({plan[k].u, plan[k].z, top(plan[k].u)});
        while (i < n && plan[k].curvedNext) {
            const std::size_t b = (k + 1) % n;
            const auto lo2 = m.addVertex({plan[b].u, plan[b].z, 0}), hi2 = m.addVertex({plan[b].u, plan[b].z, top(plan[b].u)});
            m.addTriangle(lo, lo2, hi2, f);
            m.addTriangle(lo, hi2, hi, f);
            lo = lo2; hi = hi2; k = b; ++i;
        }
    }
    {
        const int f = m.addFace(false);
        std::vector<std::uint32_t> poly;
        for (const auto& q : plan) poly.push_back(m.addVertex({q.u, q.z, 0}));
        m.addPolygon(poly, f);
    }
    {
        const int f = m.addFace(false);
        std::vector<std::uint32_t> poly;
        for (const auto& q : plan) poly.push_back(m.addVertex({q.u, q.z, top(q.u)}));
        m.addPolygon(poly, f);
    }
}

/** Round the corners of a convex polygon (counter-clockwise, (u, z) = (x, y)) with radius r. */
std::vector<P2> filletPolygon(const std::vector<P2>& poly, double r, int segmentsPer90) {
    if (r <= 1e-6) return poly;
    const std::size_t n = poly.size();
    std::vector<P2> out;
    for (std::size_t i = 0; i < n; ++i) {
        const P2& prev = poly[(i + n - 1) % n];
        const P2& cur = poly[i];
        const P2& next = poly[(i + 1) % n];
        double ax = prev.u - cur.u, ay = prev.z - cur.z, bx = next.u - cur.u, by = next.z - cur.z;
        const double la = std::hypot(ax, ay), lb = std::hypot(bx, by);
        ax /= la; ay /= la; bx /= lb; by /= lb;
        const double cosT = std::clamp(ax * bx + ay * by, -1.0, 1.0);
        const double theta = std::acos(cosT); // interior angle
        const double tanHalf = std::tan(0.5 * theta);
        double rr = r;
        double d = rr / tanHalf; // distance from the corner to the tangent points
        const double dMax = 0.5 * std::min(la, lb) * 0.999;
        if (d > dMax) { d = dMax; rr = d * tanHalf; }
        const double t1u = cur.u + ax * d, t1z = cur.z + ay * d; // on the incoming edge
        const double t2u = cur.u + bx * d, t2z = cur.z + by * d; // on the outgoing edge
        double bisx = ax + bx, bisy = ay + by;
        const double lbis = std::hypot(bisx, bisy);
        bisx /= lbis; bisy /= lbis;
        const double dc = rr / std::sin(0.5 * theta);
        const double cu = cur.u + bisx * dc, cz = cur.z + bisy * dc;
        double a1 = std::atan2(t1z - cz, t1u - cu), a2 = std::atan2(t2z - cz, t2u - cu);
        double sweep = a2 - a1;
        while (sweep > kPi) sweep -= 2 * kPi;
        while (sweep < -kPi) sweep += 2 * kPi;
        const int segs = std::max(2, static_cast<int>(std::ceil(std::abs(sweep) / (0.5 * kPi) * segmentsPer90)));
        for (int s = 0; s <= segs; ++s) {
            const double a = a1 + sweep * s / segs;
            out.push_back({cu + rr * std::cos(a), cz + rr * std::sin(a), s < segs});
        }
    }
    return out;
}

void buildPrismatic(RoomMesh& m, const RoomShape& s, const Vec3& L) {
    std::vector<P2> plan;
    double slope = 0.0;
    if (s.kind == ShapeKind::Irregular) {
        // Both side walls turn inwards towards x = L (the room narrows), at most to 40 % of the width.
        const double t = std::min(std::tan(std::clamp(s.splayDeg, 0.0, 20.0) * kPi / 180.0), 0.3 * L.y / L.x);
        const double inset = t * L.x;
        plan = {{0, 0}, {L.x, inset}, {L.x, L.y - inset}, {0, L.y}};
        slope = std::min(std::tan(std::clamp(s.ceilingTiltDeg, -30.0, 30.0) * kPi / 180.0), 0.5 * L.z / L.x);
        slope = std::max(slope, -0.5 * L.z / L.x);
        if (slope < 0) { // ceiling rises towards x = L: keep the top at L.z
            return extrudePlan(m, plan, L.z + slope * L.x, slope);
        }
    } else {
        plan = {{0, 0}, {L.x, 0}, {L.x, L.y}, {0, L.y}};
        if (s.kind == ShapeKind::RoundedBox) plan = filletPolygon(plan, std::clamp(s.cornerRadiusM, 0.0, 0.5 * std::min(L.x, L.y)), 8);
    }
    extrudePlan(m, plan, L.z, slope);
}

void buildProfile(RoomMesh& m, const RoomShape& s, const Vec3& L) {
    const double W = L.y, H = L.z;
    const double p = exponentFrom(s.curvature);
    const int seg = 24;
    std::vector<P2> prof;
    int axis = 0;
    double length = L.x;
    const double vf = std::clamp(s.vaultFraction, 0.0, 0.9);
    // A springing point starts a curved run when the arch is round and has a rise.
    auto spring = [&](double u, double z, double rise) { return P2{u, z, p > 1.0001 && rise > 1e-9}; };
    switch (s.kind) {
    case ShapeKind::Tunnel: {
        // Round tunnel: the arch spans the width; its rise is half the width when the height allows.
        const double rise = std::min(0.5 * W, 0.95 * H), hw = H - rise;
        if (hw > 1e-6) {
            prof = {{0, 0}, {W, 0}, spring(W, hw, rise)};
            appendArch(prof, 0, W, hw, rise, p, seg);
            prof.push_back({0, hw});
        } else {
            prof = {{0, 0}, spring(W, 0, rise)};
            appendArch(prof, 0, W, 0, rise, p, seg);
        }
        break;
    }
    case ShapeKind::VaultedHall: {
        const double rise = vf * H, hw = H - rise;
        prof = {{0, 0}, {W, 0}, spring(W, hw, rise)};
        appendArch(prof, 0, W, hw, rise, p, seg);
        prof.push_back({0, hw});
        break;
    }
    case ShapeKind::Cathedral: {
        // Basilica section: a high central nave with a vault, and lower side aisles open towards it.
        const double rise = vf * H, hw = H - rise;
        const double aisle = 0.25 * W, ha = 0.5 * hw;
        prof = {{0, 0}, {W, 0}, {W, ha}, {W - aisle, ha}, spring(W - aisle, hw, rise)};
        appendArch(prof, aisle, W - aisle, hw, rise, p, seg);
        prof.push_back({aisle, hw});
        prof.push_back({aisle, ha});
        prof.push_back({0, ha});
        break;
    }
    case ShapeKind::ConcertHall: {
        // Shoebox hall with side balconies (solid slabs with parapet) and a shallow coved ceiling.
        const double rise = std::min(vf, 0.3) * H, hw = H - rise;
        const double depth = std::clamp(0.12 * W, 0.8, 3.0), slab = std::min(1.1, 0.08 * hw);
        const int tiers = hw > 13.0 ? 2 : 1;
        std::vector<double> zb;
        for (int t = 0; t < tiers; ++t) zb.push_back(hw * (tiers == 1 ? 0.4 : 0.33 + 0.3 * t));
        prof = {{0, 0}, {W, 0}};
        for (double z : zb) { prof.push_back({W, z}); prof.push_back({W - depth, z}); prof.push_back({W - depth, z + slab}); prof.push_back({W, z + slab}); }
        prof.push_back(spring(W, hw, rise));
        appendArch(prof, 0, W, hw, rise, p, seg);
        prof.push_back({0, hw});
        for (auto it = zb.rbegin(); it != zb.rend(); ++it) {
            const double z = *it;
            prof.push_back({0, z + slab}); prof.push_back({depth, z + slab}); prof.push_back({depth, z}); prof.push_back({0, z});
        }
        break;
    }
    case ShapeKind::IndustrialHall: {
        // Sawtooth (shed) roof: teeth along the length, each with a vertical glazing face and a slope.
        const double rise = vf * H, hw = H - rise;
        const int teeth = std::max(1, static_cast<int>(std::lround(L.x / 10.0)));
        const double pitch = L.x / teeth;
        prof = {{0, 0}, {L.x, 0}, {L.x, hw}};
        for (int t = teeth - 1; t >= 0; --t) {
            const double x0 = t * pitch;
            prof.push_back({x0, hw + rise});
            if (t > 0) prof.push_back({x0, hw});
        }
        axis = 1;
        length = L.y;
        break;
    }
    default: break;
    }
    // Drop consecutive duplicates.
    std::vector<P2> clean;
    for (const auto& q : prof)
        if (clean.empty() || std::hypot(q.u - clean.back().u, q.z - clean.back().z) > 1e-9) clean.push_back(q);
        else clean.back().curvedNext = clean.back().curvedNext || q.curvedNext;
    if (clean.size() > 1 && std::hypot(clean.front().u - clean.back().u, clean.front().z - clean.back().z) < 1e-9) clean.pop_back();
    // Drop points in the middle of straight runs (collinear neighbours) so flat walls are one face.
    for (std::size_t i = 0; clean.size() > 3 && i < clean.size();) {
        const P2& a = clean[(i + clean.size() - 1) % clean.size()];
        const P2& b = clean[i];
        const P2& c = clean[(i + 1) % clean.size()];
        const double cr = (b.u - a.u) * (c.z - b.z) - (b.z - a.z) * (c.u - b.u);
        if (std::abs(cr) < 1e-12 && !a.curvedNext && !b.curvedNext) clean.erase(clean.begin() + static_cast<long>(i));
        else ++i;
    }
    extrudeProfile(m, clean, axis, length);
}

void buildRevolved(RoomMesh& m, const RoomShape& s, const Vec3& L) {
    // Elliptic plan with semi-axes a, b; bottom cap of depth hb, vertical wall hw, top cap of rise ht.
    const double a = 0.5 * L.x, b = 0.5 * L.y, H = L.z;
    double hb = 0, hw = H, ht = 0, p = 2.0;
    switch (s.kind) {
    case ShapeKind::Cylinder: break;
    case ShapeKind::Dome: ht = std::clamp(s.vaultFraction, 0.0, 1.0) * H; hw = H - ht; p = exponentFrom(s.curvature); break;
    case ShapeKind::Ellipsoid:
    case ShapeKind::Sphere: hb = ht = 0.5 * H; hw = 0; break;
    default: break;
    }
    const int around = 48, capRings = 10;
    // Profile rings (rho in 0..1 of the plan ellipse, z) from bottom to top, each with its region.
    struct Ring { double rho, z; int region; };
    std::vector<Ring> rings;
    auto capPoint = [&](double t) { // t: 0 = pole, 1 = equator; returns (rho, height fraction from pole)
        const double ang = t * 0.5 * kPi;
        return std::pair<double, double>{std::pow(std::sin(ang), 2.0 / p), 1.0 - std::pow(std::cos(ang), 2.0 / p)};
    };
    std::vector<std::vector<Ring>> regions;
    if (hb > 1e-9) {
        std::vector<Ring> r;
        for (int i = 0; i <= capRings; ++i) { auto [rho, f] = capPoint(static_cast<double>(i) / capRings); r.push_back({rho, hb * f, 0}); }
        regions.push_back(r);
    }
    if (hw > 1e-9) regions.push_back({{1.0, hb, 1}, {1.0, hb + hw, 1}});
    if (ht > 1e-9) {
        std::vector<Ring> r;
        for (int i = capRings; i >= 0; --i) { auto [rho, f] = capPoint(static_cast<double>(i) / capRings); r.push_back({rho, H - ht * f, 2}); }
        regions.push_back(r);
    }
    auto P = [&](double rho, double z, int k) {
        const double phi = 2.0 * kPi * k / around;
        return Vec3{a + a * rho * std::cos(phi), b + b * rho * std::sin(phi), z};
    };
    for (const auto& r : regions) {
        // A cone (p == 1) is still smooth around but straight along the generator: treat as curved.
        const int f = m.addFace(true);
        std::vector<std::vector<std::uint32_t>> idx(r.size());
        for (std::size_t i = 0; i < r.size(); ++i) {
            if (r[i].rho < 1e-12) { idx[i] = std::vector<std::uint32_t>(around, m.addVertex(P(0, r[i].z, 0))); continue; }
            for (int k = 0; k < around; ++k) idx[i].push_back(m.addVertex(P(r[i].rho, r[i].z, k)));
        }
        for (std::size_t i = 0; i + 1 < r.size(); ++i)
            for (int k = 0; k < around; ++k) {
                const int k2 = (k + 1) % around;
                m.addTriangle(idx[i][k], idx[i][k2], idx[i + 1][k2], f);
                m.addTriangle(idx[i][k], idx[i + 1][k2], idx[i + 1][k], f);
            }
    }
    for (double z : {0.0, H}) {
        const bool flat = (z == 0.0 && hb <= 1e-9) || (z == H && ht <= 1e-9);
        if (!flat) continue;
        const int f = m.addFace(false);
        std::vector<std::uint32_t> poly;
        for (int k = 0; k < around; ++k) poly.push_back(m.addVertex(P(1.0, z, k)));
        m.addPolygon(poly, f);
    }
}
} // namespace

ShapeFamily family(ShapeKind k) {
    switch (k) {
    case ShapeKind::Box: case ShapeKind::Cube: case ShapeKind::Irregular: case ShapeKind::RoundedBox: return ShapeFamily::Prismatic;
    case ShapeKind::VaultedHall: case ShapeKind::Tunnel: case ShapeKind::Cathedral: case ShapeKind::ConcertHall:
    case ShapeKind::IndustrialHall: return ShapeFamily::Profile;
    default: return ShapeFamily::Revolved;
    }
}

const char* toString(ShapeKind k) {
    for (const auto& n : kNames) if (n.kind == k) return n.name;
    return "shoebox";
}

ShapeKind shapeFromString(const std::string& s) {
    for (const auto& n : kNames) if (s == n.name) return n.kind;
    throw std::runtime_error("unknown room shape '" + s + "'");
}

Vec3 effectiveSize(ShapeKind k, const Vec3& size) {
    if (k == ShapeKind::Cube || k == ShapeKind::Sphere) return {size.x, size.x, size.x};
    return size;
}

bool isRectangular(const RoomShape& s) {
    switch (s.kind) {
    case ShapeKind::Box: case ShapeKind::Cube: return true;
    case ShapeKind::Irregular: return std::abs(s.splayDeg) < 1e-6 && std::abs(s.ceilingTiltDeg) < 1e-6;
    case ShapeKind::RoundedBox: return s.cornerRadiusM < 1e-3;
    case ShapeKind::VaultedHall: return s.vaultFraction < 1e-6;
    default: return false;
    }
}

std::shared_ptr<const RoomMesh> buildRoomMesh(const RoomShape& s, const Vec3& sizeIn) {
    const Vec3 L = effectiveSize(s.kind, sizeIn);
    if (L.x <= 0 || L.y <= 0 || L.z <= 0) throw std::runtime_error("room dimensions must be positive");
    auto m = std::make_shared<RoomMesh>();
    switch (family(s.kind)) {
    case ShapeFamily::Prismatic: buildPrismatic(*m, s, L); break;
    case ShapeFamily::Profile: buildProfile(*m, s, L); break;
    case ShapeFamily::Revolved: buildRevolved(*m, s, L); break;
    }
    m->setInteriorPoint({0.5 * L.x, 0.5 * L.y, 0.4 * L.z});
    m->finalize();
    return m;
}

} // namespace space::geometry
