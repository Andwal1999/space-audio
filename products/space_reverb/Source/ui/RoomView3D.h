#pragma once
#include "../PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace spacereverb::ui {

/**
 * Interactive 3D view of the simulated room, drawn with juce::Graphics on the message thread.
 *
 * What it shows is what the engine uses: the room box from the current parameters, the surface
 * materials and the specular reflection paths of the last simulation (image-source method),
 * and the source / microphone positions. Paths are only drawn when they belong to the current
 * positions; while a new simulation is running the view says so instead of showing stale paths.
 *
 * Interaction: drag the source or the listener to move them in the horizontal plane at their
 * height, Shift + drag to change height, drag the background to orbit, wheel to zoom.
 * All changes go through the plugin parameters (with gestures, so hosts record automation).
 */
class RoomView3D : public juce::Component {
public:
    explicit RoomView3D(SpaceReverbProcessor& p);
    ~RoomView3D() override;

    /** Message thread, called by the editor timer: repaints only when something visible changed. */
    void refresh(const VisualSnapshotPtr& snapshot);
    void setAdvanced(bool a) { advanced = a; repaint(); }

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;

private:
    struct Camera {
        space::Vec3 eye, fwd, right, up;
        float focal = 1, cx = 0, cy = 0;
        bool project(const space::Vec3& p, juce::Point<float>& out, float* depth = nullptr) const;
        space::Vec3 rayDir(juce::Point<float> s) const;
    };
    enum class Target { None, Source, Listener, Orbit };

    struct Live {   // current parameter values in metres
        space::Vec3 size, src, lis, micL, micR;
        bool vacuum = false;
        int liquidGroup = -1; ///< -1 = gas; else space::LiquidGroup (the room is drawn tinted with the liquid's colour)
        int shape = 0;
        std::shared_ptr<const space::geometry::RoomMesh> mesh; ///< null = rectangular box
        bool operator==(const Live& o) const;
    };
    Live readLive() const;
    Camera makeCamera() const;
    bool snapshotMatches(const Live& l) const;
    Target hitTarget(juce::Point<float> p) const;
    void setParam(const char* id, float plain);
    void beginGesture(Target t);
    void endGesture();
    void drawRoom(juce::Graphics& g, const Camera& c, const Live& l) const;
    void drawMesh(juce::Graphics& g, const Camera& c, const Live& l) const;
    void drawPaths(juce::Graphics& g, const Camera& c, const Live& l) const;
    void drawObject(juce::Graphics& g, const Camera& c, const space::Vec3& p, juce::Colour col, const juce::String& label) const;
    void drawOverlay(juce::Graphics& g, const Live& l, bool pathsValid) const;

    SpaceReverbProcessor& processor;
    mutable std::shared_ptr<const space::geometry::RoomMesh> edgesMesh;   // featureEdges() cache
    mutable std::vector<std::array<space::Vec3, 2>> edges;
    VisualSnapshotPtr snapshot;
    Live lastLive;
    float yaw = -0.85f, pitch = 0.55f, zoom = 1.0f;
    Target drag = Target::None, hover = Target::None;
    juce::Point<float> lastMouse;
    bool advanced = false;
    int maxOrderShown = 2;
    juce::TextButton orderButtons[3];
};

} // namespace spacereverb::ui
