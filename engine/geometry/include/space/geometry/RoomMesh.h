#pragma once
#include "space/core/Vec3.h"
#include <array>
#include <cstdint>
#include <vector>

namespace space::geometry {

inline Vec3 cross(const Vec3& a, const Vec3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

/** Material slots of a room: the six surfaces of the shoebox model (ShoeboxRoom order). */
enum Slot : int { SlotX0 = 0, SlotX1 = 1, SlotY0 = 2, SlotY1 = 3, SlotFloor = 4, SlotCeiling = 5 };
inline constexpr int kNumSlots = 6;

struct MeshTriangle {
    std::array<std::uint32_t, 3> v{};
    Vec3 normal;        ///< unit normal pointing INTO the room
    double area = 0;
    int face = -1;      ///< index into RoomMesh::faces
    int slot = 0;       ///< material slot, from the inward normal (see RoomMesh::finalize)
};

/**
 * A face is a set of coplanar triangles that reflect like one plane mirror (planar) or a piece of a
 * curved surface that was tessellated (curved). Image sources are only valid for planar faces; the
 * reflections of curved surfaces (including their focusing) come from ray tracing with smooth normals.
 */
struct MeshFace {
    int slot = SlotX0;
    bool curved = false;
    Vec3 normal;              ///< inward unit normal (of the plane, for planar faces)
    double offset = 0;        ///< plane: normal . p = offset
    double area = 0;
    std::vector<int> triangles;
};

struct RayHit {
    double t = 0;
    int triangle = -1;
    double u = 0, v = 0;      ///< barycentric coordinates of the hit point (weights of vertex 1 and 2)
};

/**
 * Closed triangle mesh of a room interior (watertight; normals point inwards). Independent of the
 * shapes that build it, so custom geometries can be added later by producing a RoomMesh.
 * Ray queries use a bounding-volume hierarchy. Thread-safe for concurrent queries after finalize().
 */
class RoomMesh {
public:
    /** Builder interface: add a vertex, add a triangle belonging to a face. */
    std::uint32_t addVertex(const Vec3& p);
    /** New face; `curved` faces get smooth (interpolated) normals from the vertices they share. */
    int addFace(bool curved);
    void addTriangle(std::uint32_t a, std::uint32_t b, std::uint32_t c, int face);
    /** Convex or simple polygon (vertex indices in order) as a fan / ear-clipped triangles of one face. */
    void addPolygon(const std::vector<std::uint32_t>& poly, int face);

    /**
     * Builds the BVH, orients every triangle inwards (parity test, so it works for non-convex rooms),
     * assigns material slots from the inward normals, computes planes, areas, volume and vertex normals.
     */
    void finalize();

    bool intersect(const Vec3& origin, const Vec3& dir, double tMin, double tMax, RayHit& hit) const;
    /** True when the open segment a-b crosses the surface (endpoints excluded by a relative tolerance). */
    bool occluded(const Vec3& a, const Vec3& b) const;
    /** Inside test by ray parity (three directions, majority vote). */
    bool contains(const Vec3& p) const;
    /** Inside and at least `margin` from every surface. */
    bool contains(const Vec3& p, double margin) const;
    double distanceToSurface(const Vec3& p) const;
    /**
     * The point on the segment from interiorPoint() to p that is closest to p and lies inside with the
     * given margin. Used to keep sources and microphones inside rooms that do not fill their bounding box.
     */
    Vec3 placeInside(const Vec3& p, double margin) const;
    /** A point well inside the room (used as reference by placeInside). */
    const Vec3& interiorPoint() const { return interior; }
    void setInteriorPoint(const Vec3& p) { interior = p; }

    /** Smooth normal at a hit (interpolated vertex normals on curved faces, plane normal otherwise). */
    Vec3 shadingNormal(const RayHit& hit) const;
    /** Reflect point p in the plane of a planar face. */
    Vec3 mirror(const Vec3& p, int face) const;
    /** True when p lies within the face (on its plane, inside one of its triangles, relative tolerance). */
    bool faceContains(int face, const Vec3& p) const;

    double volume() const { return vol; }
    double totalArea() const { return totalA; }
    const std::array<double, kNumSlots>& slotAreas() const { return slotA; }
    Vec3 boundsMin() const { return bmin; }
    Vec3 boundsMax() const { return bmax; }

    /** Edges where the surface bends by more than the given angle (for drawing a clean wireframe). */
    std::vector<std::array<Vec3, 2>> featureEdges(double minAngleDeg = 25.0) const;

    std::vector<Vec3> vertices;
    std::vector<Vec3> vertexNormals;   ///< per vertex, averaged over the curved faces that use it
    std::vector<MeshTriangle> triangles;
    std::vector<MeshFace> faces;

private:
    struct Node { Vec3 lo, hi; int left = -1, right = -1, first = 0, count = 0; };
    void buildBvh();
    int buildNode(int first, int count, int depth);
    int parityCount(const Vec3& p, const Vec3& dir) const;
    bool rayTriangle(int tri, const Vec3& o, const Vec3& d, double tMin, double tMax, RayHit& hit) const;

    std::vector<Node> nodes;
    std::vector<int> order;   // triangle indices in BVH leaf order
    std::vector<bool> faceCurved;
    Vec3 bmin, bmax, interior;
    double vol = 0, totalA = 0, scale = 1;
    std::array<double, kNumSlots> slotA{};
};

} // namespace space::geometry
