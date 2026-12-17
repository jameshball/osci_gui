#pragma once

namespace osci {

// Brings a window of its own (a list under a field, a call-out) in and out.
// Coming in it is there almost at once (60 ms), so what it shows is soon
// readable rather than mixed with what is behind it, while it slides the
// last few pixels from where it came from (150 ms). Going, it fades as it
// draws back most of the way it came (120 ms), quicker than it came and
// long enough to see where it went. Each change starts from wherever it has
// got to, so it can be turned back at any frame.
//
// Its owner places the window and applies offset() and alpha() in onFrame,
// called on every frame while it moves.
class WindowEntrance final {
public:
    static constexpr double fadeInTime = 60.0, slideTime = 150.0, fadeOutTime = 120.0;

    explicit WindowEntrance(juce::Component& window) : owner(window) {}
    ~WindowEntrance() { cancelGone(); }

    // From `from` (the offset it starts at, as it appears) to where it is
    // placed. Already there or coming, it carries on from where it is.
    void enter(juce::Point<float> from) {
        const auto time = now();
        // With Reduce motion on, it only fades.
        if (reduceMotion()) { from = {}; }
        cameFrom = from;
        if (!shown) {
            shown = true;
            alphaValue = {0.0f, 0.0f, 0.0f};
            offsetX = {from.x, from.x, from.x};
            offsetY = {from.y, from.y, from.y};
        }
        alphaValue.to(1.0f, time, fadeInTime, enterCurve);
        offsetX.to(0.0f, time, slideTime, enterCurve);
        offsetY.to(0.0f, time, slideTime, enterCurve);
        gone = nullptr;
        cancelGone();
        run();
    }
    // Fades out, drawing back towards where it came from, then `hidden` is
    // called (later, not from inside a frame, so its owner may let the
    // window go).
    void leave(std::function<void()> hidden = {}) {
        gone = std::move(hidden);
        if (!shown) {
            finish();
            return;
        }
        const auto time = now();
        const auto back = cameFrom * (2.0f / 3.0f);
        alphaValue.to(0.0f, time, fadeOutTime, leaveCurve);
        offsetX.to(back.x, time, fadeOutTime, leaveCurve);
        offsetY.to(back.y, time, fadeOutTime, leaveCurve);
        run();
    }

    // Out at once, nothing moving: the next enter() starts afresh (a new
    // window in the same place).
    void reset() {
        frames.reset();
        cancelGone();
        gone = nullptr;
        shown = false;
        alphaValue = {};
        offsetX = {};
        offsetY = {};
    }

    juce::Point<int> offset() const { return {juce::roundToInt(offsetX.value), juce::roundToInt(offsetY.value)}; }
    float alpha() const { return alphaValue.value; }
    bool leaving() const { return alphaValue.target == 0.0f; }

    std::function<void()> onFrame;

private:
    struct Eased {
        float value = 0.0f, from = 0.0f, target = 0.0f;
        double start = 0.0, duration = 0.0;
        const std::function<float(float)>* curve = nullptr;
        void to(float wanted, double time, double milliseconds, const std::function<float(float)>& easing) {
            advance(time);
            from = value;
            target = wanted;
            start = time;
            duration = milliseconds;
            curve = &easing;
        }
        // Whether it still moves.
        bool advance(double time) {
            const auto done = duration <= 0.0 ? 1.0f : static_cast<float>(juce::jlimit(0.0, 1.0, (time - start) / duration));
            value = from + (target - from) * (curve != nullptr ? (*curve)(done) : done);
            return done < 1.0f;
        }
    };
    static double now() { return juce::Time::getMillisecondCounterHiRes(); }
    void run() {
        if (!frames.has_value()) { frames.emplace(&owner, [this] { step(); }); }
        step();
    }
    void step() {
        const auto time = now();
        const auto fading = alphaValue.advance(time);
        const auto slidingX = offsetX.advance(time);
        const auto slidingY = offsetY.advance(time);
        if (onFrame) { onFrame(); }
        if (fading || slidingX || slidingY) { return; }
        frames.reset();
        if (leaving()) {
            shown = false;
            finish();
        }
    }
    void finish() {
        if (gone == nullptr) { return; }
        // Called back in again before then, it no longer goes.
        auto still = std::make_shared<bool>(true);
        pending = still;
        juce::MessageManager::callAsync([still, done = std::move(gone)] {
            if (*still) { done(); }
        });
        gone = nullptr;
    }
    void cancelGone() {
        if (pending != nullptr) { *pending = false; }
        pending = nullptr;
    }

    juce::Component& owner;
    std::optional<juce::VBlankAttachment> frames;
    std::function<void()> gone;
    std::shared_ptr<bool> pending;
    Eased alphaValue, offsetX, offsetY;
    juce::Point<float> cameFrom;
    bool shown = false;
    std::function<float(float)> enterCurve = juce::Easings::createCubicBezier(.22f, .8f, .25f, 1.0f);
    std::function<float(float)> leaveCurve = juce::Easings::createCubicBezier(.4f, 0.0f, .2f, 1.0f);
};

}
