#pragma once

namespace osci {

// Every scroll bar in the app glides when a mouse wheel's click moves it:
// lists, viewports, text boxes, trees and code editors alike, whoever made
// them. JUCE moves a view's scroll bar while it handles a wheel event, and a
// global mouse listener hears the event straight after, before anything is
// painted. So for a notched click it puts the bar back where it was and
// glides it the way the click sent it, as far as Chrome would scroll (JUCE's
// own step is a row, or about 9 px a click on macOS), with SmoothWheel's
// curve and timing.
// A click while it glides adds to where it was heading; a drag or any other
// move of the bar stops it there.
//
// osci::LookAndFeel holds one, so every window of every app has it. Views
// that scroll themselves, with no scroll bar, use SmoothWheel.
class SmoothScrolling final : private juce::MouseListener, private juce::ScrollBar::Listener {
public:
    SmoothScrolling();
    ~SmoothScrolling() override;

private:
    struct Bar {
        juce::Component::SafePointer<juce::ScrollBar> bar;
        // Where it is (as last seen), and where a glide set it.
        double settled = 0.0, set = 0.0;
        // Where it was when a wheel event (by Desktop's count) first moved it.
        double beforeWheel = 0.0;
        int wheel = -1;
        double from = 0.0, target = 0.0, started = 0.0, duration = 200.0;
        std::function<float(float)> curve;
        std::unique_ptr<juce::VBlankAttachment> frames;
    };

    void mouseEnter(const juce::MouseEvent& event) override { barsAround(event.eventComponent); }
    void mouseMove(const juce::MouseEvent& event) override { barsAround(event.eventComponent); }
    // No wheel event is under way during a click, so none is unheard.
    void mouseDown(const juce::MouseEvent&) override { heard = juce::Desktop::getInstance().getMouseWheelMoveCounter(); }
    void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;
    void scrollBarMoved(juce::ScrollBar* bar, double start) override;

    // The scroll bars a wheel event at a component could move, watched from
    // now on.
    std::vector<Bar*> barsAround(juce::Component* component);
    Bar& watch(juce::ScrollBar& bar);
    void glide(Bar& bar, double expected, const juce::MouseWheelDetails& wheel, double now);
    void step(Bar& bar);
    void move(Bar& bar, double start);
    double eased(const Bar& bar, double t) const { return bar.curve != nullptr ? static_cast<double>(bar.curve(static_cast<float>(t))) : t; }
    double progress(const Bar& bar, double now) const { return juce::jlimit(0.0, 1.0, (now - bar.started) / bar.duration); }

    // Where a bar stands for a wheel event: where that event found it.
    double expected(const Bar& bar, int wheel) const { return bar.wheel == wheel ? bar.beforeWheel : bar.frames != nullptr ? bar.set : bar.settled; }

    std::vector<std::unique_ptr<Bar>> bars;
    // The last wheel event heard; Desktop counts one more as each starts.
    int heard = 0;
    bool moving = false;
};

}
