#include "space/geometry/RoomMesh.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <tuple>

namespace space::geometry {

namespace {
constexpr double kInf = std::numeric_limits<double>::infinity();

Vec3 vmin(const Vec3& a, const Vec3& b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; }
Vec3 vmax(const Vec3& a, const Vec3& b) { return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; }

bool slabHit(const Vec3& lo, const Vec3& hi, const Vec3& o, const Vec3& inv, double tMin, double tMax) {
    for (int a = 0; a < 3; ++a) {
        double t0 = (lo[a] - o[a]) * inv[a], t1 = (hi[a] - o[a]) * inv[a];
        if (t0 > t1) std::swap(t0, t1);
        tMin = std::max(tMin, t0);
        tMax = std::min(tMax, t1);
        if (tMax < tMin) return false;
    }
    return true;
}

bool slabEnter(const Vec3& lo, const Vec3& hi, const Vec3& o, const Vec3& inv, double tMin, double tMax, double& tEnter) {
    for (int a = 0; a < 3; ++a) {
        double t0 = (lo[a] - o[a]) * inv[a], t1 = (hi[a] - o[a]) * inv[a];
        if (t0 > t1) std::swap(t0, t1);
        tMin = std::max(tMin, t0);
        tMax = std::min(tMax, t1);
        if (tMax < tMin) return false;
    }
    tEnter = tMin;
    return true;
}

double pointTriangleDistance(const Vec3& p, const Vec3& a, const Vec3& b, const Vec3& c) {
    // Ericson, Real-Time Collision Detection, 5.1.5.
    const Vec3 ab = b - a, ac = c - a, ap = p - a;
    const double d1 = ab.dot(ap), d2 = ac.dot(ap);
    if (d1 <= 0 && d2 <= 0) return (p - a).length();
    const Vec3 bp = p - b;
    const double d3 = ab.dot(bp), d4 = ac.dot(bp);
    if (d3 >= 0 && d4 <= d3) return (p - b).length();
    const double vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) return (p - (a + ab * (d1 / (d1 - d3)))).length();
    const Vec3 cp = p - c;
    const double d5 = ab.dot(cp), d6 = ac.dot(cp);
    if (d6 >= 0 && d5 <= d6) return (p - c).length();
    const double vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) return (p - (a + ac * (d2 / (d2 - d6)))).length();
    const double va = d3 * d6 - d5 * d4;
    if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0)
        return (p - (b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6))))).length();
    const double denom = 1.0 / (va + vb + vc);
    return (p - (a + ab * (vb * denom) + ac * (vc * denom))).length();
}

int slotFromNormal(const Vec3& n) {
    // Inward normal: pointing up = floor, pointing down (vaults, domes, balcony soffits) = ceiling,
    // otherwise the wall whose inward normal is closest.
    if (n.z > 0.7) return SlotFloor;
    if (n.z < -0.35) return SlotCeiling;
    if (std::abs(n.x) >= std::abs(n.y)) return n.x > 0 ? SlotX0 : SlotX1;
    return n.y > 0 ? SlotY0 : SlotY1;
}
} // namespace

std::uint32_t RoomMesh::addVertex(const Vec3& p) {
    vertices.push_back(p);
    return static_cast<std::uint32_t>(vertices.size() - 1);
}

int RoomMesh::addFace(bool curved) {
    MeshFace f;
    f.curved = curved;
    faces.push_back(f);
    return static_cast<int>(faces.size() - 1);
}

void RoomMesh::addTriangle(std::uint32_t a, std::uint32_t b, std::uint32_t c, int face) {
    if (a == b || b == c || a == c) return;
    const Vec3 n = cross(vertices[b] - vertices[a], vertices[c] - vertices[a]);
    if (n.length() < 1e-14) return; // degenerate
    MeshTriangle t;
    t.v = {a, b, c};
    t.face = face;
    triangles.push_back(t);
}

void RoomMesh::addPolygon(const std::vector<std::uint32_t>& poly, int face) {
    // Ear clipping in the polygon's own plane (Newell normal): works for convex and simple concave polygons.
    if (poly.size() < 3) return;
    Vec3 n{};
    for (std::size_t i = 0; i < poly.size(); ++i) {
        const Vec3& a = vertices[poly[i]];
        const Vec3& b = vertices[poly[(i + 1) % poly.size()]];
        n += Vec3{(a.y - b.y) * (a.z + b.z), (a.z - b.z) * (a.x + b.x), (a.x - b.x) * (a.y + b.y)};
    }
    n = n.normalized();
    std::vector<std::uint32_t> rest = poly;
    auto convexAt = [&](const Vec3& a, const Vec3& b, const Vec3& c) { return cross(b - a, c - b).dot(n) > 1e-12; };
    auto inside = [&](const Vec3& p, const Vec3& a, const Vec3& b, const Vec3& c) {
        return cross(b - a, p - a).dot(n) >= -1e-12 && cross(c - b, p - b).dot(n) >= -1e-12 && cross(a - c, p - c).dot(n) >= -1e-12;
    };
    int guard = 0;
    while (rest.size() > 3 && guard++ < 100000) {
        bool clipped = false;
        for (std::size_t i = 0; i < rest.size(); ++i) {
            const auto ia = rest[(i + rest.size() - 1) % rest.size()], ib = rest[i], ic = rest[(i + 1) % rest.size()];
            const Vec3 &a = vertices[ia], &b = vertices[ib], &c = vertices[ic];
            if (!convexAt(a, b, c)) continue;
            bool ear = true;
            for (auto k : rest) {
                if (k == ia || k == ib || k == ic) continue;
                if (inside(vertices[k], a, b, c)) { ear = false; break; }
            }
            if (!ear) continue;
            addTriangle(ia, ib, ic, face);
            rest.erase(rest.begin() + static_cast<long>(i));
            clipped = true;
            break;
        }
        if (!clipped) { // collinear leftovers: drop the middle vertex of a straight run
            bool removed = false;
            for (std::size_t i = 0; i < rest.size() && !removed; ++i) {
                const Vec3 &a = vertices[rest[(i + rest.size() - 1) % rest.size()]], &b = vertices[rest[i]],
                           &c = vertices[rest[(i + 1) % rest.size()]];
                if (cross(b - a, c - b).length() < 1e-12) { rest.erase(rest.begin() + static_cast<long>(i)); removed = true; }
            }
            if (!removed) throw std::runtime_error("RoomMesh::addPolygon: polygon is not simple");
        }
    }
    if (rest.size() == 3) addTriangle(rest[0], rest[1], rest[2], face);
}

void RoomMesh::finalize() {
    if (triangles.empty()) throw std::runtime_error("RoomMesh: no triangles");
    bmin = {kInf, kInf, kInf};
    bmax = {-kInf, -kInf, -kInf};
    for (const auto& v : vertices) { bmin = vmin(bmin, v); bmax = vmax(bmax, v); }
    scale = std::max({bmax.x - bmin.x, bmax.y - bmin.y, bmax.z - bmin.z, 1e-6});
    faceCurved.assign(faces.size(), false);
    for (std::size_t f = 0; f < faces.size(); ++f) faceCurved[f] = faces[f].curved;

    for (auto& t : triangles) {
        const Vec3 n = cross(vertices[t.v[1]] - vertices[t.v[0]], vertices[t.v[2]] - vertices[t.v[0]]);
        t.area = 0.5 * n.length();
        t.normal = n.normalized();
    }
    buildBvh();

    // Orient inwards: a point just off the centroid along the normal must be inside.
    for (auto& t : triangles) {
        const Vec3 c = (vertices[t.v[0]] + vertices[t.v[1]] + vertices[t.v[2]]) * (1.0 / 3.0);
        const double eps = 1e-5 * scale;
        const bool front = contains(c + t.normal * eps);
        const bool back = contains(c - t.normal * eps);
        if (!front && back) { std::swap(t.v[1], t.v[2]); t.normal = t.normal * -1.0; }
    }

    // Volume (divergence theorem with inward normals), areas, slots, face planes.
    vol = 0;
    totalA = 0;
    slotA.fill(0.0);
    for (auto& f : faces) { f.area = 0; f.triangles.clear(); f.normal = {}; }
    for (std::size_t i = 0; i < triangles.size(); ++i) {
        auto& t = triangles[i];
        const Vec3 &a = vertices[t.v[0]], &b = vertices[t.v[1]], &c = vertices[t.v[2]];
        vol -= a.dot(cross(b, c)) / 6.0;
        totalA += t.area;
        t.slot = slotFromNormal(t.normal);
        slotA[static_cast<std::size_t>(t.slot)] += t.area;
        auto& f = faces[static_cast<std::size_t>(t.face)];
        f.area += t.area;
        f.normal += t.normal * t.area;
        f.triangles.push_back(static_cast<int>(i));
    }
    vol = std::abs(vol);
    for (auto& f : faces) {
        if (f.triangles.empty()) continue;
        f.normal = f.normal.normalized();
        const auto& t0 = triangles[static_cast<std::size_t>(f.triangles.front())];
        f.offset = f.normal.dot(vertices[t0.v[0]]);
        // A planar face takes the slot of its (common) normal; a curved face the slot of most of its area.
        std::array<double, kNumSlots> a{};
        for (int ti : f.triangles) a[static_cast<std::size_t>(triangles[static_cast<std::size_t>(ti)].slot)] += triangles[static_cast<std::size_t>(ti)].area;
        f.slot = static_cast<int>(std::max_element(a.begin(), a.end()) - a.begin());
    }

    // Smooth vertex normals for curved faces.
    vertexNormals.assign(vertices.size(), Vec3{});
    for (const auto& t : triangles)
        if (faceCurved[static_cast<std::size_t>(t.face)])
            for (auto v : t.v) vertexNormals[v] += t.normal * t.area;
    for (auto& n : vertexNormals) n = n.normalized();

    // Default interior point: centre of the bounding box if inside, otherwise searched on a grid.
    if (interior.length() == 0.0 || !contains(interior)) {
        interior = (bmin + bmax) * 0.5;
        double best = contains(interior) ? distanceToSurface(interior) : -1.0;
        for (int i = 1; i < 8; ++i)
            for (int j = 1; j < 8; ++j)
                for (int k = 1; k < 8; ++k) {
                    const Vec3 p{bmin.x + (bmax.x - bmin.x) * i / 8.0, bmin.y + (bmax.y - bmin.y) * j / 8.0,
                                 bmin.z + (bmax.z - bmin.z) * k / 8.0};
                    if (!contains(p)) continue;
                    const double d = distanceToSurface(p);
                    if (d > best * 1.5) { best = d; interior = p; }
                }
    }
}

void RoomMesh::buildBvh() {
    order.resize(triangles.size());
    for (std::size_t i = 0; i < order.size(); ++i) order[i] = static_cast<int>(i);
    nodes.clear();
    nodes.reserve(2 * triangles.size());
    buildNode(0, static_cast<int>(order.size()), 0);
}

int RoomMesh::buildNode(int first, int count, int depth) {
    Node node;
    node.lo = {kInf, kInf, kInf};
    node.hi = {-kInf, -kInf, -kInf};
    Vec3 clo{kInf, kInf, kInf}, chi{-kInf, -kInf, -kInf};
    for (int i = first; i < first + count; ++i) {
        const auto& t = triangles[static_cast<std::size_t>(order[static_cast<std::size_t>(i)])];
        Vec3 c{};
        for (auto v : t.v) { node.lo = vmin(node.lo, vertices[v]); node.hi = vmax(node.hi, vertices[v]); c += vertices[v]; }
        c = c * (1.0 / 3.0);
        clo = vmin(clo, c);
        chi = vmax(chi, c);
    }
    const int index = static_cast<int>(nodes.size());
    nodes.push_back(node);
    if (count <= 2 || depth > 40) {
        nodes[static_cast<std::size_t>(index)].first = first;
        nodes[static_cast<std::size_t>(index)].count = count;
        return index;
    }
    // Binned surface-area heuristic over the three axes (12 bins), falling back to the median.
    auto boxArea = [](const Vec3& lo, const Vec3& hi) {
        const Vec3 e = hi - lo;
        return e.x < 0 ? 0.0 : 2.0 * (e.x * e.y + e.y * e.z + e.z * e.x);
    };
    constexpr int kBins = 12;
    double bestCost = static_cast<double>(count) * boxArea(node.lo, node.hi);
    int bestAxis = -1, bestBin = 0;
    for (int axis = 0; axis < 3; ++axis) {
        const double lo = clo[axis], hi = chi[axis];
        if (hi - lo < 1e-12) continue;
        Vec3 blo[kBins], bhi[kBins];
        int bcount[kBins] = {};
        for (int k = 0; k < kBins; ++k) { blo[k] = {kInf, kInf, kInf}; bhi[k] = {-kInf, -kInf, -kInf}; }
        for (int i = first; i < first + count; ++i) {
            const auto& t = triangles[static_cast<std::size_t>(order[static_cast<std::size_t>(i)])];
            const double c = (vertices[t.v[0]][axis] + vertices[t.v[1]][axis] + vertices[t.v[2]][axis]) / 3.0;
            const int k = std::min(kBins - 1, static_cast<int>((c - lo) / (hi - lo) * kBins));
            ++bcount[k];
            for (auto v : t.v) { blo[k] = vmin(blo[k], vertices[v]); bhi[k] = vmax(bhi[k], vertices[v]); }
        }
        for (int split = 1; split < kBins; ++split) {
            Vec3 llo{kInf, kInf, kInf}, lhi{-kInf, -kInf, -kInf}, rlo{kInf, kInf, kInf}, rhi{-kInf, -kInf, -kInf};
            int nl = 0, nr = 0;
            for (int k = 0; k < split; ++k) if (bcount[k]) { llo = vmin(llo, blo[k]); lhi = vmax(lhi, bhi[k]); nl += bcount[k]; }
            for (int k = split; k < kBins; ++k) if (bcount[k]) { rlo = vmin(rlo, blo[k]); rhi = vmax(rhi, bhi[k]); nr += bcount[k]; }
            if (nl == 0 || nr == 0) continue;
            const double cost = 0.5 * boxArea(node.lo, node.hi) + nl * boxArea(llo, lhi) + nr * boxArea(rlo, rhi);
            if (cost < bestCost) { bestCost = cost; bestAxis = axis; bestBin = split; }
        }
    }
    int mid;
    if (bestAxis >= 0) {
        const double lo = clo[bestAxis], hi = chi[bestAxis];
        auto* begin = order.data() + first;
        auto* split = std::partition(begin, begin + count, [&](int ti) {
            const auto& t = triangles[static_cast<std::size_t>(ti)];
            const double c = (vertices[t.v[0]][bestAxis] + vertices[t.v[1]][bestAxis] + vertices[t.v[2]][bestAxis]) / 3.0;
            return std::min(kBins - 1, static_cast<int>((c - lo) / (hi - lo) * kBins)) < bestBin;
        });
        mid = first + static_cast<int>(split - begin);
    } else {
        const Vec3 ext = chi - clo;
        const int axis = ext.x >= ext.y && ext.x >= ext.z ? 0 : (ext.y >= ext.z ? 1 : 2);
        auto centroid = [&](int ti) {
            const auto& t = triangles[static_cast<std::size_t>(ti)];
            return (vertices[t.v[0]][axis] + vertices[t.v[1]][axis] + vertices[t.v[2]][axis]);
        };
        mid = first + count / 2;
        std::nth_element(order.begin() + first, order.begin() + mid, order.begin() + first + count,
                         [&](int a, int b) { return centroid(a) < centroid(b); });
    }
    if (mid == first || mid == first + count) mid = first + count / 2;
    const int l = buildNode(first, mid - first, depth + 1);
    const int r = buildNode(mid, first + count - mid, depth + 1);
    nodes[static_cast<std::size_t>(index)].left = l;
    nodes[static_cast<std::size_t>(index)].right = r;
    return index;
}

bool RoomMesh::rayTriangle(int ti, const Vec3& o, const Vec3& d, double tMin, double tMax, RayHit& hit) const {
    // Moller-Trumbore, double precision, both orientations.
    const auto& t = triangles[static_cast<std::size_t>(ti)];
    const Vec3 &a = vertices[t.v[0]], &b = vertices[t.v[1]], &c = vertices[t.v[2]];
    const Vec3 e1 = b - a, e2 = c - a;
    const Vec3 p = cross(d, e2);
    const double det = e1.dot(p);
    if (std::abs(det) < 1e-18) return false;
    const double inv = 1.0 / det;
    const Vec3 s = o - a;
    const double u = s.dot(p) * inv;
    if (u < -1e-12 || u > 1.0 + 1e-12) return false;
    const Vec3 q = cross(s, e1);
    const double v = d.dot(q) * inv;
    if (v < -1e-12 || u + v > 1.0 + 1e-12) return false;
    const double tt = e2.dot(q) * inv;
    if (tt <= tMin || tt >= tMax) return false;
    hit.t = tt;
    hit.triangle = ti;
    hit.u = u;
    hit.v = v;
    return true;
}

bool RoomMesh::intersect(const Vec3& o, const Vec3& d, double tMin, double tMax, RayHit& hit) const {
    if (nodes.empty()) return false;
    const Vec3 inv{d.x != 0 ? 1.0 / d.x : kInf, d.y != 0 ? 1.0 / d.y : kInf, d.z != 0 ? 1.0 / d.z : kInf};
    // Nearest child first; a node is skipped when its entry distance is beyond the best hit so far.
    struct Item { int node; double tEnter; };
    Item stack[128];
    int sp = 0;
    double t0 = 0;
    if (!slabEnter(nodes[0].lo, nodes[0].hi, o, inv, tMin, tMax, t0)) return false;
    stack[sp++] = {0, t0};
    bool found = false;
    while (sp > 0) {
        const Item it = stack[--sp];
        if (it.tEnter >= tMax) continue;
        const Node& n = nodes[static_cast<std::size_t>(it.node)];
        if (n.left < 0) {
            for (int i = n.first; i < n.first + n.count; ++i)
                if (rayTriangle(order[static_cast<std::size_t>(i)], o, d, tMin, tMax, hit)) { tMax = hit.t; found = true; }
            continue;
        }
        double tl = 0, tr = 0;
        const bool hl = slabEnter(nodes[static_cast<std::size_t>(n.left)].lo, nodes[static_cast<std::size_t>(n.left)].hi, o, inv, tMin, tMax, tl);
        const bool hr = slabEnter(nodes[static_cast<std::size_t>(n.right)].lo, nodes[static_cast<std::size_t>(n.right)].hi, o, inv, tMin, tMax, tr);
        if (sp > 124) continue;
        if (hl && hr) {
            if (tl <= tr) { stack[sp++] = {n.right, tr}; stack[sp++] = {n.left, tl}; }
            else { stack[sp++] = {n.left, tl}; stack[sp++] = {n.right, tr}; }
        } else if (hl) stack[sp++] = {n.left, tl};
        else if (hr) stack[sp++] = {n.right, tr};
    }
    return found;
}

bool RoomMesh::occluded(const Vec3& a, const Vec3& b) const {
    const Vec3 d = b - a;
    const double len = d.length();
    if (len < 1e-12) return false;
    RayHit h;
    const double tol = 1e-7 * scale / len;
    return intersect(a, d * (1.0 / len) * 1.0, tol * len, len * (1.0 - tol), h);
}

int RoomMesh::parityCount(const Vec3& p, const Vec3& dir) const {
    int count = 0;
    double t0 = 0.0;
    const double far = 4.0 * scale + (p - bmin).length() + (p - bmax).length();
    for (int guard = 0; guard < 1000; ++guard) {
        RayHit h;
        if (!intersect(p, dir, t0, far, h)) break;
        ++count;
        t0 = h.t + 1e-9 * scale;
    }
    return count;
}

bool RoomMesh::contains(const Vec3& p) const {
    if (p.x < bmin.x || p.y < bmin.y || p.z < bmin.z || p.x > bmax.x || p.y > bmax.y || p.z > bmax.z) return false;
    // Irrational-ish directions make hits exactly on edges unlikely; majority of three votes.
    static const Vec3 dirs[3] = {Vec3{0.5773, 0.6123, 0.5401}.normalized(), Vec3{-0.7071, 0.3122, -0.6343}.normalized(),
                                 Vec3{0.2113, -0.8417, 0.4969}.normalized()};
    int votes = 0;
    for (const auto& d : dirs) votes += parityCount(p, d) % 2;
    return votes >= 2;
}

bool RoomMesh::contains(const Vec3& p, double margin) const {
    return contains(p) && (margin <= 0.0 || distanceToSurface(p) >= margin);
}

double RoomMesh::distanceToSurface(const Vec3& p) const {
    double best = kInf;
    // Branch and bound over the BVH.
    int stack[128];
    int sp = 0;
    stack[sp++] = 0;
    while (sp > 0) {
        const Node& n = nodes[static_cast<std::size_t>(stack[--sp])];
        const Vec3 q = vmax(n.lo, vmin(p, n.hi));
        if ((q - p).length() >= best) continue;
        if (n.left < 0) {
            for (int i = n.first; i < n.first + n.count; ++i) {
                const auto& t = triangles[static_cast<std::size_t>(order[static_cast<std::size_t>(i)])];
                best = std::min(best, pointTriangleDistance(p, vertices[t.v[0]], vertices[t.v[1]], vertices[t.v[2]]));
            }
        } else if (sp < 126) {
            stack[sp++] = n.left;
            stack[sp++] = n.right;
        }
    }
    return best;
}

Vec3 RoomMesh::placeInside(const Vec3& p, double margin) const {
    if (contains(p, margin)) return p;
    // Bisection on the segment interior -> p for the last point that is inside with the margin.
    double lo = 0.0, hi = 1.0;
    const Vec3 d = p - interior;
    if (!contains(interior, margin)) return interior;
    for (int i = 0; i < 40; ++i) {
        const double m = 0.5 * (lo + hi);
        if (contains(interior + d * m, margin)) lo = m; else hi = m;
    }
    return interior + d * lo;
}

Vec3 RoomMesh::shadingNormal(const RayHit& h) const {
    const auto& t = triangles[static_cast<std::size_t>(h.triangle)];
    if (!faceCurved[static_cast<std::size_t>(t.face)]) return t.normal;
    const Vec3 n = vertexNormals[t.v[0]] * (1.0 - h.u - h.v) + vertexNormals[t.v[1]] * h.u + vertexNormals[t.v[2]] * h.v;
    const Vec3 nn = n.normalized();
    return nn.dot(t.normal) > 0.0 ? nn : t.normal;
}

Vec3 RoomMesh::mirror(const Vec3& p, int face) const {
    const auto& f = faces[static_cast<std::size_t>(face)];
    const double d = f.normal.dot(p) - f.offset;
    return p - f.normal * (2.0 * d);
}

bool RoomMesh::faceContains(int face, const Vec3& p) const {
    const auto& f = faces[static_cast<std::size_t>(face)];
    const double tol = 1e-7 * scale;
    if (std::abs(f.normal.dot(p) - f.offset) > 1e-5 * scale) return false;
    for (int ti : f.triangles) {
        const auto& t = triangles[static_cast<std::size_t>(ti)];
        const Vec3 &a = vertices[t.v[0]], &b = vertices[t.v[1]], &c = vertices[t.v[2]];
        const Vec3& n = t.normal;
        if (cross(b - a, p - a).dot(n) >= -tol * (b - a).length() && cross(c - b, p - b).dot(n) >= -tol * (c - b).length() &&
            cross(a - c, p - c).dot(n) >= -tol * (a - c).length())
            return true;
    }
    return false;
}

std::vector<std::array<Vec3, 2>> RoomMesh::featureEdges(double minAngleDeg) const {
    // Edges by position (vertices of different faces are not shared), compared with a spatial key.
    struct E { Vec3 a, b; Vec3 n; int face; };
    std::vector<E> edges;
    for (const auto& t : triangles)
        for (int k = 0; k < 3; ++k) {
            Vec3 a = vertices[t.v[k]], b = vertices[t.v[(k + 1) % 3]];
            if (std::tie(a.x, a.y, a.z) > std::tie(b.x, b.y, b.z)) std::swap(a, b);
            edges.push_back({a, b, t.normal, t.face});
        }
    const double q = 1e-6 * scale;
    auto key = [&](const E& e) {
        return std::array<long long, 6>{std::llround(e.a.x / q), std::llround(e.a.y / q), std::llround(e.a.z / q),
                                        std::llround(e.b.x / q), std::llround(e.b.y / q), std::llround(e.b.z / q)};
    };
    std::sort(edges.begin(), edges.end(), [&](const E& x, const E& y) { return key(x) < key(y); });
    const double cosMin = std::cos(minAngleDeg * 3.14159265358979323846 / 180.0);
    std::vector<std::array<Vec3, 2>> out;
    for (std::size_t i = 0; i < edges.size();) {
        std::size_t j = i + 1;
        while (j < edges.size() && key(edges[j]) == key(edges[i])) ++j;
        bool feature = (j - i) != 2;
        if (!feature) {
            const bool sameCurved = edges[i].face == edges[i + 1].face && faces[static_cast<std::size_t>(edges[i].face)].curved;
            feature = !sameCurved && edges[i].n.dot(edges[i + 1].n) < cosMin;
            if (!feature && edges[i].face != edges[i + 1].face && edges[i].n.dot(edges[i + 1].n) < 0.9999 &&
                !(faces[static_cast<std::size_t>(edges[i].face)].curved && faces[static_cast<std::size_t>(edges[i + 1].face)].curved))
                feature = true; // boundary between a flat face and something else
        }
        if (feature) out.push_back({edges[i].a, edges[i].b});
        i = j;
    }
    return out;
}

} // namespace space::geometry
