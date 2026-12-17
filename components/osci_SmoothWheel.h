#pragma once

namespace osci {

// A notched mouse wheel moves in coarse steps, so a view jumps with each
// click. SmoothWheel scrolls as Chrome does on each platform. On Windows and
// Linux it spreads every click over a short ease-in-out glide (200 ms for
// one click, down to 100 ms for a big jump), handing its owner the same
// movement in slices, one a frame; a click that comes while it glides adds
// to where it was heading and carries on at the speed it had. On macOS,
// where Chrome leaves the wheel to the system's own acceleration, clicks go
// straight through. Trackpads and inertia already move smoothly, so they
// are never taken, nor is anything with Reduce motion (on Windows, "Show
// animations") off.
//
// In a mouseWheelMove override:
//     if (smoothWheel.take(event, wheel)) { return; }
//     ...handle the event as before...
// The slices arrive through the same override, marked so take() passes them.
class SmoothWheel {
public:
    explicit SmoothWheel(juce::Component& owner) : component(owner) {}

    // True when it took the event and will send it on in slices.
    bool take(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) {
#if JUCE_MAC
        juce::ignoreUnused(event, wheel);
        return false;
#else
        if (sending || wheel.isSmooth || wheel.isInertial || !enabled || reduceMotion()) { return false; }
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
        const auto startSlope = lengthSquared > 0.0 ? juce::jlimit(-1000.0, 1000.0, (velocityX * totalX + velocityY * totalY) / lengthSquared * duration) : 0.0;
        curve = juce::Easings::createCubicBezier(0.42f, static_cast<float>(0.42 * startSlope), 0.58f, 1.0f);
        started = now;
        position = event.position;
        mods = event.mods;
        reversed = wheel.isReversed;
        if (!frames.has_value()) { frames.emplace(&component, [this] { step(); }); }
        step();
        return true;
#endif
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
    double progress(double now) const { return frames.has_value() ? juce::jlimit(0.0, 1.0, (now - started) / duration) : 1.0; }
    double eased(double t) const { return curve != nullptr ? static_cast<double>(curve(static_cast<float>(t))) : t; }
    double slope(double t) const {
        constexpr double step = 0.01;
        const auto from = std::max(0.0, t - step), to = std::min(1.0, t + step);
        return to > from ? (eased(to) - eased(from)) / (to - from) : 0.0;
    }
    // Chrome's timing for a wheel: 200 ms for a click (about 100 px on
    // Windows, 120 on Linux), down to 100 ms from four clicks' worth.
    static double durationFor(double distance) {
        const auto pixels = distance / notch * notchPixels;
        return juce::jlimit(6.0, 12.0, 14.0 - pixels / 60.0) / 60.0 * 1000.0;
    }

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
