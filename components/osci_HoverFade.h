#pragma once

namespace osci {

// Hover that fades rather than snaps, for paint code that only knows whether
// something is hovered right now: a LookAndFeel drawing a combo box, a menu
// bar item or a text button, or a component drawing several items of its
// own. Ask with the state as it is; the answer eases towards it (in 120 ms,
// out 160 ms, ease-out), and while it moves the component is repainted every
// frame. Nothing is kept for what has faded out.
//
//     const auto hover = osci::HoverFade::amount(box, box.isMouseOver(true));
//     g.setColour(edge.withMultipliedAlpha(hover));
//
// `slot` tells apart several items drawn by one component (a menu bar's
// items, say).
class HoverFade final : private juce::Timer, private juce::DeletedAtShutdown {
public:
    static constexpr double fadeIn = 120.0, fadeOut = 160.0;
    // How many times slower fades run, to check them frame by frame.
    inline static double slowdown = 1.0;

    static float amount(juce::Component& component, bool hovered, int slot = 0) {
        // After shutdown has deleted it, hover just snaps.
        auto* fades = getInstance();
        return fades != nullptr ? fades->get(component, hovered, slot) : (hovered ? 1.0f : 0.0f);
    }

    ~HoverFade() override { clearSingletonInstance(); }
    JUCE_DECLARE_SINGLETON_SINGLETHREADED_INLINE(HoverFade, true)

private:
    HoverFade() = default;
    static double now() { return juce::Time::getMillisecondCounterHiRes() / std::max(1.0, slowdown); }
    static float ease(float t) { return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }

    struct Fade {
        juce::Component::SafePointer<juce::Component> component;
        float from = 0.0f, to = 0.0f;
        double started = 0.0;
        float value(double time) const {
            const auto duration = to > from ? fadeIn : fadeOut;
            const auto t = static_cast<float>(juce::jlimit(0.0, 1.0, (time - started) / duration));
            return from + (to - from) * ease(t);
        }
        bool moving(double time) const { return time - started < (to > from ? fadeIn : fadeOut); }
    };

    float get(juce::Component& component, bool hovered, int slot) {
        const auto key = std::make_pair(static_cast<const void*>(&component), slot);
        const auto time = now();
        const auto target = hovered ? 1.0f : 0.0f;
        auto found = fades.find(key);
        if (found == fades.end()) {
            if (!hovered) { return 0.0f; }
            found = fades.emplace(key, Fade { &component, 0.0f, 0.0f, time }).first;
        }
        auto& fade = found->second;
        // A reused address (a component deleted and another made there) starts over.
        if (fade.component.getComponent() != &component) { fade = Fade { &component, 0.0f, 0.0f, time }; }
        if (!juce::approximatelyEqual(fade.to, target)) {
            fade.from = fade.value(time);
            fade.to = target;
            fade.started = time;
        }
        const auto value = fade.value(time);
        if (fade.moving(time) && !isTimerRunning()) { startTimerHz(60); }
        return value;
    }

    void timerCallback() override {
        const auto time = now();
        bool moving = false;
        for (auto it = fades.begin(); it != fades.end();) {
            auto& fade = it->second;
            if (fade.component == nullptr) {
                it = fades.erase(it);
                continue;
            }
            if (fade.moving(time)) {
                moving = true;
                fade.component->repaint();
            } else if (fade.to <= 0.0f) {
                // Faded out: one last paint at nothing, then forgotten.
                fade.component->repaint();
                it = fades.erase(it);
                continue;
            }
            ++it;
        }
        if (!moving) { stopTimer(); }
    }

    std::map<std::pair<const void*, int>, Fade> fades;
};

}
