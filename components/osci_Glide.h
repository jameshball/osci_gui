#pragma once

namespace osci {

// A highlight that moves between items, such as the ring under the pointer
// in a column of tools or the pill behind a chosen segment. Its owner aims it
// at an item's bounds and paints it at bounds() with alpha().
//
// Coming from nothing it appears where it is aimed and fades in (120 ms);
// aimed elsewhere while showing, it glides there (170 ms); aimed at nothing,
// it fades out where it is. Each change starts from wherever it has got to,
// so it can be interrupted at any frame. While it moves, its owner is
// repainted every frame (or `onFrame` runs instead).
class Glide final {
public:
    static constexpr double glideTime = 170.0, fadeTime = 120.0;
    // How many times slower it runs, to check it frame by frame.
    inline static double slowdown = 1.0;

    // `glideMilliseconds`: quicker for a list moved through by held keys.
    explicit Glide(juce::Component& component, double glideMilliseconds = glideTime) : owner(component), glideDuration(glideMilliseconds) {}

    void aim(std::optional<juce::Rectangle<float>> target) {
        const auto time = now();
        update(time);
        const auto showing = target.has_value();
        if (showing == wanted && (!showing || *target == to)) { return; }
        if (showing) {
            from = alphaValue > 0.0f ? current : *target;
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
    // Straight there, as for a layout change rather than a choice.
    void snap(std::optional<juce::Rectangle<float>> target) {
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

private:
    static double now() { return juce::Time::getMillisecondCounterHiRes() / std::max(1.0, slowdown); }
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
        } else {
            owner.repaint();
        }
    }

    juce::Component& owner;
    double glideDuration;
    std::optional<juce::VBlankAttachment> frames;
    juce::Rectangle<float> current, from, to;
    float alphaValue = 0.0f, alphaFrom = 0.0f;
    double moveStart = 0.0, fadeStart = 0.0;
    bool wanted = false;
    std::function<float(float)> glideCurve = juce::Easings::createCubicBezier(.25f, .9f, .3f, 1.0f);
    std::function<float(float)> fadeCurve = juce::Easings::createEase();
};

}
