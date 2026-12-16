#pragma once

namespace osci {

// A notched mouse wheel moves in coarse steps, so a view jumps with each
// click. SmoothWheel spreads every click over a short glide, as browsers do:
// it takes a notched wheel event and hands its owner the same movement in
// slices, one a frame, easing out over `glide` ms. Clicks that come while it
// glides add to what is left, so a fast spin goes further and stays smooth.
// Trackpads and inertia already move smoothly, so they are not taken.
//
// In a mouseWheelMove override:
//     if (smoothWheel.take(event, wheel)) { return; }
//     ...handle the event as before...
// The slices arrive through the same override, marked so take() passes them.
class SmoothWheel {
public:
    static constexpr double glide = 150.0;
    // How many times slower glides run, to check them frame by frame.
    inline static double slowdown = 1.0;

    explicit SmoothWheel(juce::Component& owner) : component(owner) {}

    // True when it took the event and will send it on in slices.
    bool take(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) {
        if (sending || wheel.isSmooth || wheel.isInertial || !enabled) { return false; }
        const auto size = std::abs(wheel.deltaX) + std::abs(wheel.deltaY);
        if (size <= 0.0f) { return false; }
#if JUCE_WINDOWS
        // Windows doesn't say which wheels are smooth: a click is about 0.23
        // here, and a precision touchpad sends far smaller steps, which pass.
        if (size < 0.1f) { return false; }
#endif
        // A different gesture (another modifier, say) finishes the last one first.
        if (frames.has_value() && event.mods.getRawFlags() != mods.getRawFlags()) { finish(); }
        const auto now = juce::Time::getMillisecondCounterHiRes();
        const auto left = 1.0 - curve(progress(now));
        remainingX = remainingX * left + wheel.deltaX;
        remainingY = remainingY * left + wheel.deltaY;
        // What was sent of the last glide is spent; the rest starts again.
        totalX = remainingX;
        totalY = remainingY;
        sentFraction = 0.0;
        started = now;
        position = event.position;
        mods = event.mods;
        reversed = wheel.isReversed;
        if (!frames.has_value()) { frames.emplace(&component, [this] { step(); }); }
        step();
        return true;
    }
    // Off, every event goes straight through (and a glide stops where it is).
    void setEnabled(bool value) {
        enabled = value;
        if (!enabled) { finish(); }
    }
    bool gliding() const { return frames.has_value(); }
    // Whether the event being handled is one of its slices.
    bool isSlice() const { return sending; }

private:
    double progress(double now) const { return frames.has_value() ? juce::jlimit(0.0, 1.0, (now - started) / (glide * std::max(1.0, slowdown))) : 1.0; }
    // Ease-out: most of the movement up front, as the click is felt.
    static double curve(double t) { return 1.0 - std::pow(1.0 - t, 3.0); }

    void step() {
        const auto t = progress(juce::Time::getMillisecondCounterHiRes());
        const auto reached = t >= 1.0 ? 1.0 : curve(t);
        auto fraction = reached - sentFraction;
        // Slices too small to move anything wait to be sent with the next.
        const auto size = std::abs(totalX * fraction) + std::abs(totalY * fraction);
        if (size < minimumSlice && t < 1.0) { return; }
        sentFraction = reached;
        send(static_cast<float>(totalX * fraction), static_cast<float>(totalY * fraction));
        remainingX = totalX * (1.0 - reached);
        remainingY = totalY * (1.0 - reached);
        if (t >= 1.0) { stop(); }
    }
    // What is left goes now.
    void finish() {
        if (!frames.has_value()) { return; }
        const auto fraction = 1.0 - sentFraction;
        stop();
        send(static_cast<float>(totalX * fraction), static_cast<float>(totalY * fraction));
    }
    void stop() {
        remainingX = remainingY = totalX = totalY = sentFraction = 0.0;
        // Deleting the attachment from inside its own callback is safe in JUCE.
        frames.reset();
    }
    void send(float dx, float dy) {
        if (dx == 0.0f && dy == 0.0f) { return; }
        juce::MouseWheelDetails slice;
        slice.deltaX = dx;
        slice.deltaY = dy;
        slice.isReversed = reversed;
        slice.isSmooth = false;
        slice.isInertial = false;
        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        const juce::MouseEvent event(source, position, mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &component, &component, juce::Time::getCurrentTime(), position, juce::Time::getCurrentTime(), 0, false);
        const juce::ScopedValueSetter<bool> marking(sending, true);
        const juce::Component::SafePointer<juce::Component> alive(&component);
        component.mouseWheelMove(event, slice);
        juce::ignoreUnused(alive);
    }

    // Wheel units: a notch is about 0.05 to 0.1, and a view moves a pixel or
    // so for 0.005.
    static constexpr double minimumSlice = 0.004;
    juce::Component& component;
    std::optional<juce::VBlankAttachment> frames;
    double remainingX = 0, remainingY = 0, totalX = 0, totalY = 0, sentFraction = 0, started = 0;
    juce::Point<float> position;
    juce::ModifierKeys mods;
    bool reversed = false, sending = false, enabled = true;
};

}
