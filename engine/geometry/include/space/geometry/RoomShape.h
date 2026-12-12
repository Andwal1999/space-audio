#pragma once
#include "space/geometry/RoomMesh.h"
#include <memory>
#include <string>

namespace space::geometry {

/**
 * Room shapes (stage 6). Every shape is turned into a closed RoomMesh that the simulation really uses
 * (image sources on its flat faces, ray tracing on all faces, volume and areas for the diffuse-field
 * estimates). The box and the cube keep the exact analytic shoebox model.
 *
 * Shapes come in families; a family shares one builder and all its shapes change continuously with
 * their parameters (smooth transitions within a family). Changing between families is a jump.
 */
enum class ShapeKind {
    Box, Cube, Irregular, RoundedBox,                          // prismatic family
    VaultedHall, Tunnel, Cathedral, ConcertHall, IndustrialHall, // vaulted / extruded profile family
    Cylinder, Dome, Ellipsoid, Sphere                          // curved (revolved) family
};
inline constexpr int kNumShapeKinds = 13;

enum class ShapeFamily { Prismatic, Profile, Revolved };

/**
 * Shape parameters. The room's bounding dimensions (length x, width y, total height z) are given
 * separately, as before (ShoeboxRoom::size). Parameters a shape does not use are ignored.
 */
struct RoomShape {
    ShapeKind kind = ShapeKind::Box;
    double cornerRadiusM = 1.0;    ///< RoundedBox: radius of the vertical corners
    double splayDeg = 6.0;         ///< Irregular: each side wall turned inwards by this angle (no parallel walls)
    double ceilingTiltDeg = 4.0;   ///< Irregular: ceiling slope along the length
    double vaultFraction = 0.35;   ///< vault / roof / dome rise as a share of the total height (0..0.9)
    double curvature = 1.0;        ///< 0 = straight (gable, cone), 1 = round (circle / ellipse)
};

ShapeFamily family(ShapeKind k);
const char* toString(ShapeKind k);
/** Parse a shape name (as written by toString); throws std::runtime_error for unknown names. */
ShapeKind shapeFromString(const std::string& s);

/** Dimensions actually used by the shape: the cube uses the length for all three, the sphere too. */
Vec3 effectiveSize(ShapeKind k, const Vec3& size);

/** True when the shape is exactly a rectangular box (then the analytic shoebox model is used). */
bool isRectangular(const RoomShape& s);

/** Closed interior mesh of the shape with bounding dimensions `size` (one corner at the origin). */
std::shared_ptr<const RoomMesh> buildRoomMesh(const RoomShape& s, const Vec3& size);

} // namespace space::geometry
