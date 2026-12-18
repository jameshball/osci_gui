#pragma once

namespace osci {

// A highlight that moves between items, such as the ring under the pointer
// in a column of tools or the pill behind a chosen segment. Its owner aims it
// at an item's bounds and paints it at bounds() with alpha().
//
// Coming from nothing it appears where it is aimed and fades in (120 ms);
// aimed elsewhere while showing, it glides there (170 ms); aimed at nothing,
// it fades out where it is; left for a gap between items, it stays until the
// pointer reaches the next item or leaves them all. Each change starts from
// wherever it has got to, so it can be interrupted at any frame. While it
// moves, its owner is repainted every frame (or `onFrame` runs instead).
// With Reduce motion on, it moves straight to a new item and only fades.
class Glide final {
public:
    static constexpr double glideTime = 170.0, fadeTime = 120.0;

    // `glideMilliseconds`: quicker for a list moved through by held keys.
    explicit Glide(juce::Component& component, double glideMilliseconds = glideTime) : owner(component), glideDuration(glideMilliseconds), watcher(*this) {}
    ~Glide() {
        if (watching) { owner.removeMouseListener(&watcher); }
    }

    void aim(std::optional<juce::Rectangle<float>> target) {
        held.reset();
        const auto time = now();
        update(time);
        const auto showing = target.has_value();
        if (showing == wanted && (!showing || *target == to)) { return; }
        if (showing) {
            from = alphaValue > 0.0f && !reduceMotion() ? current : *target;
            to = *target;
            moveStart = time;
        }
        if (showing != wanted) {
            alphaFrom = alphaValue;
            fadeStart = time;
            wanted = showing;
        }
        run();
    }
    // The pointer left the item it was aimed at, for a gap between items in
    // `group` (the area of the owner they share): it stays on that item, to
    // glide on to the next one, and fades only once the pointer leaves the
    // group too.
    void leave(juce::Rectangle<int> group) {
        if (!wanted) { return; }
        if (!watching) {
            owner.addMouseListener(&watcher, true);
            watching = true;
        }
        held = group;
    }
    // Straight there, as for a layout change rather than a choice.
    void snap(std::optional<juce::Rectangle<float>> target) {
        held.reset();
        frames.reset();
        wanted = target.has_value();
        alphaValue = alphaFrom = wanted ? 1.0f : 0.0f;
        if (wanted) { current = from = to = *target; }
        moveStart = fadeStart = 0.0;
        repaintOwner();
    }
    // A target moved by layout: follows at once if resting, else changes course.
    void retarget(juce::Rectangle<float> target) {
        if (!wanted || target == to) { return; }
        if (frames.has_value()) {
            to = target;
        } else {
            current = from = to = target;
        }
    }

    juce::Rectangle<float> bounds() const { return current; }
    float alpha() const { return alphaValue; }
    bool showing() const { return wanted; }
    bool moving() const { return frames.has_value(); }

    std::function<void()> onFrame;
    // Each frame repaints only where it was and where it is now (grown by
    // `padding` for what is drawn round it), not all of its component: for
    // an owner whose paint depends on nothing else it moves.
    void repaintOnlyItsArea(float padding = 2.0f) { areaPadding = padding; }

private:
    static double now() { return juce::Time::getMillisecondCounterHiRes(); }
    static float progress(double since, double duration) { return static_cast<float>(juce::jlimit(0.0, 1.0, since / duration)); }

    void run() {
        if (!frames.has_value()) { frames.emplace(&owner, [this] { step(); }); }
        step();
    }
    bool update(double time) {
        if (!frames.has_value()) { return false; }
        const auto glide = progress(time - moveStart, glideDuration);
        const auto fade = progress(time - fadeStart, fadeTime);
        const auto moved = glideCurve(glide);
        current = juce::Rectangle<float>(from.getX() + (to.getX() - from.getX()) * moved, from.getY() + (to.getY() - from.getY()) * moved,
            from.getWidth() + (to.getWidth() - from.getWidth()) * moved, from.getHeight() + (to.getHeight() - from.getHeight()) * moved);
        alphaValue = alphaFrom + ((wanted ? 1.0f : 0.0f) - alphaFrom) * fadeCurve(fade);
        return glide < 1.0f || fade < 1.0f;
    }
    void step() {
        const auto going = update(now());
        repaintOwner();
        if (!going) { frames.reset(); }
    }
    void repaintOwner() {
        if (onFrame) {
            onFrame();
        } else if (areaPadding.has_value()) {
            const auto now = alphaValue > 0.0f ? current.expanded(*areaPadding).getSmallestIntegerContainer() : juce::Rectangle<int>();
            const auto area = painted.isEmpty() ? now : now.isEmpty() ? painted : painted.getUnion(now);
            if (!area.isEmpty()) { owner.repaint(area); }
            painted = now;
        } else {
            owner.repaint();
        }
    }

    // Where the pointer goes, while held between items.
    struct Watcher final : juce::MouseListener {
        explicit Watcher(Glide& glide) : owner(glide) {}
        void mouseMove(const juce::MouseEvent& event) override { owner.pointerAt(event); }
        void mouseExit(const juce::MouseEvent& event) override { owner.pointerAt(event); }
        void mouseDrag(const juce::MouseEvent& event) override { owner.pointerAt(event); }
        Glide& owner;
    };
    void pointerAt(const juce::MouseEvent& event) {
        if (!held.has_value() || held->contains(event.getEventRelativeTo(&owner).getPosition())) { return; }
        aim(std::nullopt);
    }

    juce::Component& owner;
    double glideDuration;
    Watcher watcher;
    std::optional<juce::Rectangle<int>> held;
    bool watching = false;
    std::optional<float> areaPadding;
    juce::Rectangle<int> painted;
    std::optional<juce::VBlankAttachment> frames;
    juce::Rectangle<float> current, from, to;
    float alphaValue = 0.0f, alphaFrom = 0.0f;
    double moveStart = 0.0, fadeStart = 0.0;
    bool wanted = false;
    std::function<float(float)> glideCurve = juce::Easings::createCubicBezier(.25f, .9f, .3f, 1.0f);
    std::function<float(float)> fadeCurve = juce::Easings::createEase();
};

}
