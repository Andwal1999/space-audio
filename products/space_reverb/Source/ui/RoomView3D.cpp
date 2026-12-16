#include "RoomView3D.h"
#include "../SceneParameters.h"
#include "Strings.h"
#include "Theme.h"
#include <algorithm>
#include <cmath>

namespace spacereverb::ui {

using space::Vec3;
using i18n::tr;
using i18n::trf;

namespace {
Vec3 cross(const Vec3& a, const Vec3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
bool near(const Vec3& a, const Vec3& b, double tol = 1e-3) { return (a - b).length() < tol; }

/** Fold an unfolded (image-space) coordinate back into [0, L]. */
double fold(double u, double L) {
    double m = std::fmod(u, 2.0 * L);
    if (m < 0) m += 2.0 * L;
    return m <= L ? m : 2.0 * L - m;
}

juce::String num(double v, int decimals) { return i18n::number(v, decimals); }

// Box corners and faces (surface index as in ShoeboxRoom: 0 x=0, 1 x=L, 2 y=0, 3 y=W, 4 floor, 5 ceiling).
const int kFaces[6][4] = {{0, 2, 6, 4}, {1, 3, 7, 5}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 1, 3, 2}, {4, 5, 7, 6}};
const Vec3 kNormals[6] = {{-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}};
Vec3 corner(const Vec3& s, int i) { return {(i & 1) ? s.x : 0.0, (i & 2) ? s.y : 0.0, (i & 4) ? s.z : 0.0}; }
} // namespace

bool RoomView3D::Live::operator==(const Live& o) const {
    return near(size, o.size, 1e-6) && near(src, o.src, 1e-6) && near(lis, o.lis, 1e-6) && near(micL, o.micL, 1e-6) &&
           near(micR, o.micR, 1e-6) && vacuum == o.vacuum && liquidGroup == o.liquidGroup && shape == o.shape && mesh == o.mesh;
}

bool RoomView3D::Camera::project(const Vec3& p, juce::Point<float>& out, float* depth) const {
    const Vec3 d = p - eye;
    const double z = d.dot(fwd);
    if (z < 0.05) return false;
    out = {cx + focal * static_cast<float>(d.dot(right) / z), cy - focal * static_cast<float>(d.dot(up) / z)};
    if (depth) *depth = static_cast<float>(z);
    return true;
}

Vec3 RoomView3D::Camera::rayDir(juce::Point<float> s) const {
    const double a = (s.x - cx) / focal, b = -(s.y - cy) / focal;
    return (fwd + right * a + up * b).normalized();
}

RoomView3D::RoomView3D(SpaceReverbProcessor& p) : processor(p) {
    setOpaque(true);
    for (int i = 0; i < 3; ++i) {
        auto& b = orderButtons[i];
        b.setButtonText(juce::String(i + 1));
        b.setColour(juce::TextButton::textColourOffId, colours::order(i + 1).withAlpha(0.6f));
        b.setColour(juce::TextButton::textColourOnId, colours::order(i + 1));
        b.setTooltip(i18n::trf("view.order.tip", {juce::String(i + 1)}));
        b.setClickingTogglesState(false);
        b.setToggleState(i + 1 == maxOrderShown, juce::dontSendNotification);
        b.onClick = [this, i] {
            maxOrderShown = i + 1;
            for (int k = 0; k < 3; ++k) orderButtons[k].setToggleState(k == i, juce::dontSendNotification);
            repaint();
        };
        addAndMakeVisible(b);
    }
}

RoomView3D::~RoomView3D() { endGesture(); }

namespace {
/** Surfaces of a room filled with a liquid are drawn tinted: water blue, liquefied gases icy cyan, acids yellow-green. */
juce::Colour liquidTint(juce::Colour base, int group) {
    if (group < 0) return base;
    const juce::Colour tint = group == static_cast<int>(space::LiquidGroup::Water) ? juce::Colour(0xff1f5f9e)
                            : group == static_cast<int>(space::LiquidGroup::LiquefiedGas) ? juce::Colour(0xff3f8fa0)
                                                                                           : juce::Colour(0xff7f8f2a);
    return base.interpolatedWith(tint, 0.45f);
}
} // namespace

RoomView3D::Live RoomView3D::readLive() const {
    auto v = [&](const char* id) { return static_cast<double>(processor.state.getRawParameterValue(id)->load()); };
    Live l;
    // Same geometry and placement as buildScene(): what is drawn is what is simulated.
    const auto shape = buildShape(processor.state);
    l.size = roomSize(processor.state);
    l.shape = static_cast<int>(shape.kind);
    l.mesh = roomMesh(shape, l.size);
    const auto pos = computePositions(processor.state);
    l.src = pos.source;
    l.lis = pos.listener;
    l.micL = pos.micL;
    l.micR = pos.micR;
    const auto lq = selectedLiquid(processor.state);
    l.vacuum = !lq && juce::roundToInt(v(pid::medium)) == 1;
    l.liquidGroup = lq ? static_cast<int>(space::liquid::info(*lq).group) : -1;
    return l;
}

void RoomView3D::refresh(const VisualSnapshotPtr& s) {
    const auto l = readLive();
    for (auto& b : orderButtons) b.setVisible(!l.vacuum);
    if (s != snapshot || !(l == lastLive)) {
        snapshot = s;
        lastLive = l;
        repaint();
    }
}

RoomView3D::Camera RoomView3D::makeCamera() const {
    const auto& s = lastLive.size;
    const Vec3 target = s * 0.5;
    const double diag = s.length();
    const double dist = diag * 1.25 / zoom;
    Camera c;
    c.eye = target + Vec3{std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), std::sin(pitch)} * dist;
    c.fwd = (target - c.eye).normalized();
    c.right = cross(c.fwd, {0, 0, 1}).normalized();
    c.up = cross(c.right, c.fwd);
    const auto b = getLocalBounds().toFloat();
    c.cx = b.getCentreX();
    c.cy = b.getCentreY() + 10.0f;
    c.focal = 0.5f * juce::jmin(b.getWidth(), b.getHeight()) / std::tan(juce::degreesToRadians(22.5f));
    return c;
}

bool RoomView3D::snapshotMatches(const Live& l) const {
    if (!snapshot) return false;
    const auto& sc = snapshot->scene;
    return static_cast<int>(sc.shape.kind) == l.shape && near(sc.room.size, l.size) && near(sc.source.position, l.src) && !sc.receivers.empty() &&
           near(sc.receivers[0].position, l.micL) && (snapshot->silent == l.vacuum);
}

void RoomView3D::resized() {
    auto r = getLocalBounds().reduced(10).removeFromTop(24 + 22).removeFromBottom(24);
    r = r.removeFromRight(3 * 28);
    for (auto& b : orderButtons) b.setBounds(r.removeFromLeft(28).reduced(2, 0));
}

void RoomView3D::paint(juce::Graphics& g) {
    g.fillAll(colours::background);
    const auto l = lastLive;
    const auto cam = makeCamera();
    drawRoom(g, cam, l);
    const bool valid = snapshotMatches(l);
    if (!l.vacuum && valid) drawPaths(g, cam, l);
    drawObject(g, cam, l.src, colours::source, tr("view.source"));
    drawObject(g, cam, l.micL, colours::accent, "L");
    drawObject(g, cam, l.micR, colours::accent, i18n::language() == i18n::Language::Polish ? "P" : "R");
    drawOverlay(g, l, valid);
}

void RoomView3D::drawMesh(juce::Graphics& g, const Camera& c, const Live& l) const {
    const auto& m = *l.mesh;
    // Far side of the room seen from outside: triangles whose inward normal faces the camera, drawn back
    // to front. Brightness = how reflective the slot's material is, plus soft shading to show curvature.
    struct Tri { float depth; int index; };
    std::vector<Tri> list;
    list.reserve(m.triangles.size());
    for (std::size_t i = 0; i < m.triangles.size(); ++i) {
        const auto& t = m.triangles[i];
        const Vec3 ctr = (m.vertices[t.v[0]] + m.vertices[t.v[1]] + m.vertices[t.v[2]]) * (1.0 / 3.0);
        if (t.normal.dot(c.eye - ctr) <= 0.0) continue;
        list.push_back({static_cast<float>((ctr - c.eye).dot(c.fwd)), static_cast<int>(i)});
    }
    std::sort(list.begin(), list.end(), [](const Tri& a, const Tri& b) { return a.depth > b.depth; });

    std::array<float, 6> reflect;
    reflect.fill(0.5f);
    std::array<juce::String, 6> names;
    if (snapshot && snapshot->scene.shape.kind == static_cast<space::geometry::ShapeKind>(l.shape)) {
        for (std::size_t k = 0; k < 6; ++k) {
            const auto& mat = snapshot->scene.room.surfaces[k];
            double a = 0;
            for (double v : mat.absorption) a += v;
            reflect[k] = static_cast<float>(1.0 - a / static_cast<double>(mat.absorption.size()));
            names[k] = i18n::trName(juce::String::fromUTF8(mat.name.c_str()));
        }
    }
    std::array<Vec3, 6> labelSum{};
    std::array<double, 6> labelArea{};
    const Vec3 light = Vec3{0.3, -0.5, 0.8}.normalized();
    for (const auto& item : list) {
        const auto& t = m.triangles[static_cast<std::size_t>(item.index)];
        juce::Point<float> q[3];
        if (!c.project(m.vertices[t.v[0]], q[0]) || !c.project(m.vertices[t.v[1]], q[1]) || !c.project(m.vertices[t.v[2]], q[2])) continue;
        juce::Path path;
        path.addTriangle(q[0], q[1], q[2]);
        const auto slot = static_cast<std::size_t>(t.slot);
        const float shade = 0.75f + 0.25f * static_cast<float>(std::abs(t.normal.dot(light)));
        auto fill = l.vacuum ? juce::Colour(0xff1a1c22)
                             : liquidTint(juce::Colour(0xff1e2633).interpolatedWith(juce::Colour(0xff3c4a5e), reflect[slot]), l.liquidGroup);
        fill = fill.withMultipliedBrightness(shade);
        g.setColour(fill.withAlpha(t.slot == 4 ? 0.95f : 0.8f));
        g.fillPath(path);
        g.strokePath(path, juce::PathStrokeType(0.5f)); // closes hairline gaps between neighbours
        const Vec3 ctr = (m.vertices[t.v[0]] + m.vertices[t.v[1]] + m.vertices[t.v[2]]) * (1.0 / 3.0);
        labelSum[slot] += ctr * t.area;
        labelArea[slot] += t.area;
    }
    if (edgesMesh != l.mesh) { edgesMesh = l.mesh; edges = m.featureEdges(); }
    g.setColour(colours::textDim.withAlpha(0.7f));
    for (const auto& e : edges) {
        juce::Point<float> a, b;
        if (c.project(e[0], a) && c.project(e[1], b)) g.drawLine({a, b}, 1.1f);
    }
    if (l.vacuum) return;
    g.setFont(juce::FontOptions(11.0f));
    g.setColour(colours::textDim.withAlpha(0.8f));
    for (std::size_t k = 0; k < 6; ++k) {
        if (names[k].isEmpty() || labelArea[k] < 0.08 * m.totalArea() / 6.0) continue;
        juce::Point<float> centre;
        if (c.project(labelSum[k] * (1.0 / labelArea[k]), centre))
            g.drawFittedText(names[k], juce::Rectangle<int>(160, 28).withCentre(centre.toInt()), juce::Justification::centred, 2);
    }
}

void RoomView3D::drawRoom(juce::Graphics& g, const Camera& c, const Live& l) const {
    if (l.mesh) return drawMesh(g, c, l);
    const auto& s = l.size;
    juce::Point<float> pts[8];
    bool ok[8];
    for (int i = 0; i < 8; ++i) ok[i] = c.project(corner(s, i), pts[i]);

    // Far faces (seen from inside) are filled; their brightness shows how reflective the surface is
    // (mean absorption of the material in the simulated scene), not a decorative texture.
    for (int f = 0; f < 6; ++f) {
        const Vec3 p0 = corner(s, kFaces[f][0]);
        const bool facingAway = kNormals[f].dot(c.eye - p0) < 0.0;
        if (!facingAway) continue;
        juce::Path path;
        bool all = true;
        for (int k = 0; k < 4; ++k) {
            const int i = kFaces[f][k];
            all = all && ok[i];
            if (k == 0) path.startNewSubPath(pts[i]); else path.lineTo(pts[i]);
        }
        if (!all) continue;
        path.closeSubPath();
        float reflect = 0.5f;
        juce::String matName;
        if (snapshot && near(snapshot->scene.room.size, s)) {
            const auto& m = snapshot->scene.room.surfaces[static_cast<std::size_t>(f)];
            double a = 0;
            for (double v : m.absorption) a += v;
            reflect = static_cast<float>(1.0 - a / static_cast<double>(m.absorption.size()));
            matName = i18n::trName(juce::String::fromUTF8(m.name.c_str()));
        }
        auto fill = l.vacuum ? juce::Colour(0xff1a1c22)
                             : liquidTint(juce::Colour(0xff1e2633).interpolatedWith(juce::Colour(0xff3c4a5e), reflect), l.liquidGroup);
        g.setColour(fill.withAlpha(f == 4 ? 0.95f : 0.75f));
        g.fillPath(path);

        if (f == 4) { // 1 m grid on the floor gives the scale
            g.setColour(colours::outline.withAlpha(0.6f));
            const double step = s.x > 30 || s.y > 30 ? 5.0 : 1.0;
            for (double x = step; x < s.x; x += step) {
                juce::Point<float> a, b;
                if (c.project({x, 0, 0}, a) && c.project({x, s.y, 0}, b)) g.drawLine({a, b}, 0.6f);
            }
            for (double y = step; y < s.y; y += step) {
                juce::Point<float> a, b;
                if (c.project({0, y, 0}, a) && c.project({s.x, y, 0}, b)) g.drawLine({a, b}, 0.6f);
            }
        }
        if (matName.isNotEmpty() && !l.vacuum) {
            juce::Point<float> centre;
            Vec3 m{};
            for (int k = 0; k < 4; ++k) m += corner(s, kFaces[f][k]);
            if (c.project(m * 0.25, centre)) {
                g.setColour(colours::textDim.withAlpha(0.8f));
                g.setFont(juce::FontOptions(11.0f));
                g.drawFittedText(matName, juce::Rectangle<int>(160, 28).withCentre(centre.toInt()), juce::Justification::centred, 2);
            }
        }
    }
    // Edges
    const int edges[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    g.setColour(colours::textDim.withAlpha(0.7f));
    for (const auto& e : edges)
        if (ok[e[0]] && ok[e[1]]) g.drawLine({pts[e[0]], pts[e[1]]}, 1.2f);
}

void RoomView3D::drawPaths(juce::Graphics& g, const Camera& c, const Live& l) const {
    const auto& s = l.size;
    const Vec3 R = l.micL;
    // Draw higher orders first so the strong early ones end up on top.
    std::vector<const space::Arrival*> list;
    for (const auto& a : snapshot->arrivals)
        if (a.order <= maxOrderShown) list.push_back(&a);
    std::sort(list.begin(), list.end(), [](auto* a, auto* b) { return a->order > b->order; });

    for (const auto* a : list) {
        if (!a->reflectionPoints.empty() || (l.mesh && a->order == 0)) {
            // Mesh room: the engine gives the reflection points of each validated path.
            juce::Path path;
            bool ok = true;
            std::vector<Vec3> pts{l.src};
            pts.insert(pts.end(), a->reflectionPoints.begin(), a->reflectionPoints.end());
            pts.push_back(R);
            for (std::size_t k = 0; k < pts.size() && ok; ++k) {
                juce::Point<float> q;
                ok = c.project(pts[k], q);
                if (k == 0) path.startNewSubPath(q); else path.lineTo(q);
            }
            if (!ok) continue;
            double amp = 0;
            for (double v : a->amplitude) amp += v;
            amp = amp / static_cast<double>(a->amplitude.size()) * std::max(a->distanceM, 1.0);
            g.setColour(colours::order(a->order).withAlpha(juce::jlimit(0.12f, 0.95f, static_cast<float>(0.12 + 0.83 * amp))));
            g.strokePath(path, juce::PathStrokeType(a->order == 0 ? 1.8f : 1.1f));
            continue;
        }
        if (l.mesh) continue;
        // Unfold: straight line receiver -> image source; every crossing of a wall plane is a reflection point.
        const Vec3 I = a->imagePosition;
        const Vec3 d = I - R;
        std::vector<double> ts{0.0, 1.0};
        for (int axis = 0; axis < 3; ++axis) {
            const double L = s[axis], r0 = R[axis], r1 = I[axis];
            if (std::abs(r1 - r0) < 1e-12) continue;
            const double lo = std::min(r0, r1), hi = std::max(r0, r1);
            for (double k = std::ceil(lo / L); k * L <= hi; k += 1.0) {
                const double t = (k * L - r0) / (r1 - r0);
                if (t > 1e-9 && t < 1.0 - 1e-9) ts.push_back(t);
            }
        }
        std::sort(ts.begin(), ts.end());
        juce::Path path;
        bool started = false, broken = false;
        for (double t : ts) {
            const Vec3 u = R + d * t;
            const Vec3 p{fold(u.x, s.x), fold(u.y, s.y), fold(u.z, s.z)};
            juce::Point<float> q;
            if (!c.project(p, q)) { broken = true; break; }
            if (!started) { path.startNewSubPath(q); started = true; } else path.lineTo(q);
        }
        if (broken || !started) continue;
        // Reflection loss only (spherical spreading removed): how much of the path's energy survives the walls.
        double amp = 0;
        for (double v : a->amplitude) amp += v;
        amp = amp / static_cast<double>(a->amplitude.size()) * std::max(a->distanceM, 1.0);
        const float alpha = juce::jlimit(0.12f, 0.95f, static_cast<float>(0.12 + 0.83 * amp));
        g.setColour(colours::order(a->order).withAlpha(alpha));
        g.strokePath(path, juce::PathStrokeType(a->order == 0 ? 1.8f : 1.1f));
    }
}

void RoomView3D::drawObject(juce::Graphics& g, const Camera& c, const Vec3& p, juce::Colour col, const juce::String& label) const {
    juce::Point<float> q, floorQ;
    float depth = 1;
    if (!c.project(p, q, &depth)) return;
    if (c.project({p.x, p.y, 0.0}, floorQ)) { // drop line to the floor shows the height
        g.setColour(col.withAlpha(0.35f));
        g.drawDashedLine({floorQ, q}, std::array<float, 2>{3.0f, 3.0f}.data(), 2, 1.0f);
        g.fillEllipse(juce::Rectangle<float>(6, 3).withCentre(floorQ));
    }
    const float r = juce::jlimit(5.0f, 13.0f, c.focal * 0.18f / depth);
    juce::ColourGradient grad(col.brighter(0.6f), q.x - r * 0.4f, q.y - r * 0.4f, col.darker(0.6f), q.x + r, q.y + r, true);
    g.setGradientFill(grad);
    g.fillEllipse(juce::Rectangle<float>(2 * r, 2 * r).withCentre(q));
    g.setColour(colours::text);
    g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    g.drawText(label, juce::Rectangle<float>(120, 16).withPosition(q.x + r + 3, q.y - 8), juce::Justification::centredLeft);
}

void RoomView3D::drawOverlay(juce::Graphics& g, const Live& l, bool pathsValid) const {
    auto r = getLocalBounds().reduced(10);
    g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    g.setColour(colours::text);
    const double volume = l.mesh ? l.mesh->volume() : l.size.x * l.size.y * l.size.z;
    const auto& shapes = shapeNames();
    g.drawText(shapes[juce::jlimit(0, shapes.size() - 1, l.shape)] + "  ·  " +
                   trf("view.dims", {num(l.size.x, 2), num(l.size.y, 2), num(l.size.z, 2), num(volume, 1)}),
               r.removeFromTop(22), juce::Justification::centredLeft);
    if (snapshot && snapshot->roomScale != 1.0) {
        // CREATIVE room scale: the drawing keeps the parameter units, the simulation used the scaled room.
        const double k = snapshot->roomScale;
        g.setColour(colours::creative.brighter(0.3f));
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        g.drawText(trf("view.scale", {num(k, 2), num(l.size.x * k, 1), num(l.size.y * k, 1), num(l.size.z * k, 1)}),
                   r.removeFromTop(18), juce::Justification::centredLeft);
    }

    // Legend (paths) with the order selector buttons on the right of it.
    auto legend = r.removeFromTop(24);
    g.setFont(juce::FontOptions(12.0f));
    if (!l.vacuum) {
        legend.removeFromRight(3 * 28 + 6);
        g.setColour(colours::textDim);
        g.drawText(tr("view.paths"), legend.removeFromRight(360), juce::Justification::centredRight);
    }

    g.setColour(colours::textDim);
    g.setFont(juce::FontOptions(11.5f));
    g.drawFittedText(tr("view.hint"), getLocalBounds().reduced(10).removeFromBottom(18), juce::Justification::centredLeft, 1);

    if (l.vacuum) {
        auto box = getLocalBounds().toFloat().withSizeKeepingCentre(juce::jmin(520.0f, getWidth() - 40.0f), 130.0f);
        g.setColour(colours::panel.withAlpha(0.92f));
        g.fillRoundedRectangle(box, 8.0f);
        g.setColour(colours::warning);
        g.drawRoundedRectangle(box, 8.0f, 1.2f);
        auto in = box.reduced(16, 12).toNearestInt();
        g.setFont(juce::FontOptions(20.0f, juce::Font::bold));
        g.drawText(tr("view.vacuum.title"), in.removeFromTop(28), juce::Justification::centred);
        g.setColour(colours::text);
        g.setFont(juce::FontOptions(13.0f));
        g.drawFittedText(tr("view.vacuum.text"), in, juce::Justification::centred, 4);
    } else if (!pathsValid) {
        g.setColour(colours::warning);
        g.setFont(juce::FontOptions(12.0f));
        g.drawText(tr("view.updating"), getLocalBounds().reduced(10).removeFromBottom(40).removeFromTop(18), juce::Justification::centredLeft);
    }
}

RoomView3D::Target RoomView3D::hitTarget(juce::Point<float> p) const {
    const auto c = makeCamera();
    juce::Point<float> q;
    auto dist = [&](const Vec3& w) { return c.project(w, q) ? q.getDistanceFrom(p) : 1e9f; };
    const float ds = dist(lastLive.src);
    const float dl = juce::jmin(dist(lastLive.micL), dist(lastLive.micR), dist(lastLive.lis));
    if (juce::jmin(ds, dl) > 16.0f) return Target::None;
    return ds <= dl ? Target::Source : Target::Listener;
}

void RoomView3D::setParam(const char* id, float plain) {
    if (auto* prm = processor.state.getParameter(id)) prm->setValueNotifyingHost(prm->convertTo0to1(plain));
}

void RoomView3D::beginGesture(Target t) {
    const char* const* ids = nullptr;
    static const char* const srcIds[] = {pid::srcX, pid::srcY, pid::srcZ};
    static const char* const lisIds[] = {pid::lisX, pid::lisY, pid::lisZ};
    if (t == Target::Source) ids = srcIds;
    if (t == Target::Listener) ids = lisIds;
    if (ids) for (int i = 0; i < 3; ++i) if (auto* p = processor.state.getParameter(ids[i])) p->beginChangeGesture();
}

void RoomView3D::endGesture() {
    if (drag != Target::Source && drag != Target::Listener) return;
    const bool src = drag == Target::Source;
    for (const char* id : {src ? pid::srcX : pid::lisX, src ? pid::srcY : pid::lisY, src ? pid::srcZ : pid::lisZ})
        if (auto* p = processor.state.getParameter(id)) p->endChangeGesture();
}

void RoomView3D::mouseDown(const juce::MouseEvent& e) {
    lastMouse = e.position;
    drag = hitTarget(e.position);
    if (drag == Target::None) drag = Target::Orbit;
    else beginGesture(drag);
}

void RoomView3D::mouseDrag(const juce::MouseEvent& e) {
    const auto delta = e.position - lastMouse;
    lastMouse = e.position;
    if (drag == Target::Orbit) {
        yaw -= delta.x * 0.008f;
        pitch = juce::jlimit(-0.2f, 1.45f, pitch + delta.y * 0.008f);
        repaint();
        return;
    }
    if (drag != Target::Source && drag != Target::Listener) return;
    const bool src = drag == Target::Source;
    const auto& s = lastLive.size;
    const Vec3 obj = src ? lastLive.src : lastLive.lis;
    const auto c = makeCamera();
    if (e.mods.isShiftDown()) {
        // Height: screen pixels -> metres at the object's depth.
        juce::Point<float> q;
        float depth = 1;
        if (!c.project(obj, q, &depth)) return;
        const double z = obj.z - delta.y * depth / c.focal / std::max(0.2, c.up.z);
        setParam(src ? pid::srcZ : pid::lisZ, static_cast<float>(juce::jlimit(0.05, 0.95, z / s.z)));
    } else {
        // Move in the horizontal plane at the object's height.
        const Vec3 dir = c.rayDir(e.position);
        if (std::abs(dir.z) < 1e-4) return;
        const double t = (obj.z - c.eye.z) / dir.z;
        if (t <= 0) return;
        const Vec3 hit = c.eye + dir * t;
        setParam(src ? pid::srcX : pid::lisX, static_cast<float>(juce::jlimit(0.05, 0.95, hit.x / s.x)));
        setParam(src ? pid::srcY : pid::lisY, static_cast<float>(juce::jlimit(0.05, 0.95, hit.y / s.y)));
    }
    refresh(snapshot);
}

void RoomView3D::mouseUp(const juce::MouseEvent&) {
    endGesture();
    drag = Target::None;
}

void RoomView3D::mouseMove(const juce::MouseEvent& e) {
    const auto h = hitTarget(e.position);
    if (h != hover) {
        hover = h;
        setMouseCursor(h == Target::None ? juce::MouseCursor::NormalCursor : juce::MouseCursor::DraggingHandCursor);
    }
}

void RoomView3D::mouseDoubleClick(const juce::MouseEvent& e) {
    if (hitTarget(e.position) != Target::None) return;
    yaw = -0.85f; pitch = 0.55f; zoom = 1.0f;
    repaint();
}

void RoomView3D::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) {
    zoom = juce::jlimit(0.4f, 4.0f, zoom * std::pow(1.15f, w.deltaY * 4.0f));
    repaint();
}

} // namespace spacereverb::ui
