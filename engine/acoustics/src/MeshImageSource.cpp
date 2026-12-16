#include "space/acoustics/ImageSource.h"
#include <algorithm>
#include <cmath>

namespace space {

namespace {
struct Search {
    const geometry::RoomMesh* mesh;
    const std::array<SurfaceMaterial, 6>* surfaces;
    const MediumProperties* medium;
    Vec3 src, rcv;
    int maxOrder;
    std::vector<int> planar;          // indices of planar faces
    std::vector<int> chain;           // faces of the current candidate, source side first
    std::vector<Vec3> images;         // images[i] = source mirrored in chain[0..i]
    std::vector<Arrival>* out;

    void validate() {
        const int k = static_cast<int>(chain.size());
        const Vec3 img = k == 0 ? src : images.back();
        const double d = (img - rcv).length();
        if (d < 1e-9) return;
        // Trace back from the receiver: towards image k, hit face k; then towards image k-1 ...
        std::vector<Vec3> pts(static_cast<std::size_t>(k));
        std::vector<double> cosines(static_cast<std::size_t>(k));
        Vec3 p = rcv;
        for (int j = k - 1; j >= 0; --j) {
            const auto& f = mesh->faces[static_cast<std::size_t>(chain[static_cast<std::size_t>(j)])];
            const Vec3 target = images[static_cast<std::size_t>(j)];
            const Vec3 dir = target - p;
            const double denom = f.normal.dot(dir);
            if (std::abs(denom) < 1e-12) return;
            const double t = (f.offset - f.normal.dot(p)) / denom;
            if (t <= 1e-9 || t >= 1.0 - 1e-9) return;
            const Vec3 q = p + dir * t;
            if (!mesh->faceContains(chain[static_cast<std::size_t>(j)], q)) return;
            if (mesh->occluded(p, q)) return;
            cosines[static_cast<std::size_t>(j)] = std::abs(denom) / dir.length();
            pts[static_cast<std::size_t>(j)] = q;
            p = q;
        }
        if (mesh->occluded(p, src)) return;

        Arrival a;
        a.order = k;
        a.distanceM = d;
        a.timeS = d / medium->speedOfSound.value;
        a.imagePosition = img;
        a.reflectionPoints = pts;
        const double dSpread = std::max(d, 0.1); // same near-field limit as the shoebox method
        for (std::size_t b = 0; b < kNumBands; ++b) {
            double g = medium->amplitudeFactor(b, d) / dSpread;
            for (int j = 0; j < k; ++j) {
                const auto& s = (*surfaces)[static_cast<std::size_t>(mesh->faces[static_cast<std::size_t>(chain[static_cast<std::size_t>(j)])].slot)];
                g *= std::sqrt(std::max(0.0, (1.0 - s.absorptionAt(b, cosines[static_cast<std::size_t>(j)])) * (1.0 - s.scattering[b])));
                if (s.reflectionSign < 0.0) g = -g; // pressure release (free surface of a liquid)
            }
            a.amplitude[b] = g;
        }
        out->push_back(std::move(a));
    }

    void recurse() {
        validate();
        if (static_cast<int>(chain.size()) >= maxOrder) return;
        const Vec3 img = chain.empty() ? src : images.back();
        for (int f : planar) {
            if (!chain.empty() && chain.back() == f) continue;
            const auto& face = mesh->faces[static_cast<std::size_t>(f)];
            // The (image) source must be in front of the face to have a mirror image in it.
            if (face.normal.dot(img) - face.offset <= 1e-9) continue;
            chain.push_back(f);
            images.push_back(mesh->mirror(img, f));
            recurse();
            chain.pop_back();
            images.pop_back();
        }
    }
};
} // namespace

std::vector<Arrival> computeMeshImageSources(const geometry::RoomMesh& mesh, const std::array<SurfaceMaterial, 6>& surfaces,
                                             const MediumProperties& medium, const Vec3& src, const Vec3& rcv, int maxOrder) {
    std::vector<Arrival> out;
    if (!medium.propagates) return out;
    Search s;
    s.mesh = &mesh;
    s.surfaces = &surfaces;
    s.medium = &medium;
    s.src = src;
    s.rcv = rcv;
    s.maxOrder = maxOrder;
    s.out = &out;
    for (std::size_t f = 0; f < mesh.faces.size(); ++f)
        if (!mesh.faces[f].curved && !mesh.faces[f].triangles.empty()) s.planar.push_back(static_cast<int>(f));
    s.recurse();
    std::sort(out.begin(), out.end(), [](const Arrival& a, const Arrival& b) { return a.timeS < b.timeS; });
    return out;
}

} // namespace space
