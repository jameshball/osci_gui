#pragma once

namespace osci {

// A notched mouse wheel moves in coarse steps, so a view jumps with each
// click. SmoothWheel glides each click as Chromium's impulse scrolling
// does: it moves at once, at full speed, and slows to a stop (200 ms for
// one click, down to 100 ms for a big jump), handing its owner the same
// movement in slices, one a frame. An ease-in would sit still for the
// first frames, which feels like lag. A click that comes while it glides adds to where it was
// heading and carries on at the speed it had. The distance is the
// platform's own (on macOS, with its wheel acceleration). Trackpads and
// inertia already move smoothly, so they are never taken, nor is anything
// with Reduce motion (on Windows, "Show animations") off.
//
// In a mouseWheelMove override:
//     if (smoothWheel.take(event, wheel)) { return; }
//     ...handle the event as before...
// The slices arrive through the same override, marked so take() passes them.
// Anything with a scroll bar glides without this (see SmoothScrolling); it
// is for views that scroll themselves.
class SmoothWheel {
public:
    explicit SmoothWheel(juce::Component& owner) : component(owner) {}

    // True when it took the event and will send it on in slices.
    bool take(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) {
        if (sending || !enabled || !glides(wheel)) { return false; }
        // A different gesture (another modifier, say) finishes the last one first.
        if (frames.has_value() && event.mods.getRawFlags() != mods.getRawFlags()) { finish(); }
        const auto now = juce::Time::getMillisecondCounterHiRes();
        // Where it was heading, from where it is now, at the speed it has.
        const auto t = progress(now);
        const auto left = 1.0 - sentFraction;
        const auto velocityX = gliding() ? totalX * slope(t) / duration : 0.0;
        const auto velocityY = gliding() ? totalY * slope(t) / duration : 0.0;
        totalX = totalX * left + wheel.deltaX;
        totalY = totalY * left + wheel.deltaY;
        sentFraction = 0.0;
        const auto distance = std::max(std::abs(totalX), std::abs(totalY));
        if (distance < minimumSlice) {
            stop();
            return true;
        }
        duration = durationFor(distance);
        const auto lengthSquared = totalX * totalX + totalY * totalY;
        const auto speed = std::sqrt(velocityX * velocityX + velocityY * velocityY);
        // Chrome's cap: never so long that it seems to pull back.
        if (speed > 0.0) { duration = std::min(duration, 2.5 * std::sqrt(lengthSquared) / speed); }
        // The curve starts at the speed it had, along where it now heads.
        curve = curveFrom(lengthSquared > 0.0 ? (velocityX * totalX + velocityY * totalY) / lengthSquared * duration : 0.0);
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

    // Whether a wheel event is a notched click, which glides. Trackpads and
    // inertia already move smoothly, and Reduce motion keeps the jump.
    static bool glides(const juce::MouseWheelDetails& wheel) {
        if (wheel.isSmooth || wheel.isInertial || reduceMotion()) { return false; }
        const auto size = std::abs(wheel.deltaX) + std::abs(wheel.deltaY);
#if JUCE_WINDOWS
        // Windows doesn't say which wheels are smooth: a click is about 0.23
        // here, and a precision touchpad sends far smaller steps, which pass.
        return size >= 0.1f;
#else
        return size > 0.0f;
#endif
    }
    // Chromium's impulse curve, starting at `slope` (the speed it already
    // had, as a fraction of the distance per duration) or faster.
    static std::function<float(float)> curveFrom(double slope) {
        constexpr double x1 = 0.25, freshSlope = 3.0;
        const auto y1 = std::min(1.0, x1 * std::max(slope, freshSlope));
        return juce::Easings::createCubicBezier(static_cast<float>(x1), static_cast<float>(y1), 0.0f, 1.0f);
    }
    // How far Chrome scrolls for a wheel delta, in pixels.
    static double pixelsFor(double delta) { return std::abs(delta) / notch * notchPixels; }
    // Chrome's timing: 200 ms for a click's worth, down to 100 ms from 480 px.
    static double durationForPixels(double pixels) { return juce::jlimit(6.0, 12.0, 14.0 - pixels / 60.0) / 60.0 * 1000.0; }
    // Whether the event being handled is one of its slices.
    bool isSlice() const { return sending; }

private:
    double progress(double now) const { return frames.has_value() ? juce::jlimit(0.0, 1.0, (now - started) / duration) : 1.0; }
    double eased(double t) const { return curve != nullptr ? static_cast<double>(curve(static_cast<float>(t))) : t; }
    double slope(double t) const {
        constexpr double step = 0.01;
        const auto from = std::max(0.0, t - step), to = std::min(1.0, t + step);
        return to > from ? (eased(to) - eased(from)) / (to - from) : 0.0;
    }
    // A click is about 100 px on Windows, 120 on Linux, 40 a line on macOS.
    static double durationFor(double distance) { return durationForPixels(distance / notch * notchPixels); }

    void step() {
        const auto t = progress(juce::Time::getMillisecondCounterHiRes());
        const auto reached = t >= 1.0 ? 1.0 : eased(t);
        auto fraction = reached - sentFraction;
        // Slices too small to move anything wait to be sent with the next.
        const auto size = std::abs(totalX * fraction) + std::abs(totalY * fraction);
        if (size < minimumSlice && t < 1.0) { return; }
        sentFraction = reached;
        send(static_cast<float>(totalX * fraction), static_cast<float>(totalY * fraction));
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
        totalX = totalY = sentFraction = 0.0;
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
    // A click in wheel units, and what Chrome scrolls for one.
#if JUCE_WINDOWS
    static constexpr double notch = 0.23, notchPixels = 100.0;
#elif JUCE_MAC
    static constexpr double notch = 10.0 / 256.0, notchPixels = 40.0;
#else
    static constexpr double notch = 0.2, notchPixels = 120.0;
#endif
    juce::Component& component;
    std::optional<juce::VBlankAttachment> frames;
    double totalX = 0, totalY = 0, sentFraction = 0, started = 0, duration = 200.0;
    std::function<float(float)> curve;
    juce::Point<float> position;
    juce::ModifierKeys mods;
    bool reversed = false, sending = false, enabled = true;
};

}
