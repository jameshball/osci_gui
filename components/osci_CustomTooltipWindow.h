#pragma once

/**
 * Custom TooltipWindow without drop shadow support to prevent Windows DirectComposition errors.
 * This is a simplified version that always adds tooltips to the desktop (no parent component).
 */
class CustomTooltipWindow : public juce::Component, private juce::Timer, private juce::ComponentListener {
public:
    // A component whose properties hold this (a gap in pixels) has its tip
    // shown beside its right edge, centred on it, rather than at the pointer.
    static inline const juce::Identifier besideProperty {"tooltipBeside"};
    // A component whose properties hold this (a gap in pixels) is there for
    // its tip, as a "?" is: shown at once, above it (clear of what comes
    // next), and clicking it doesn't put the tip away.
    static inline const juce::Identifier explainsProperty {"tooltipExplains"};

    explicit CustomTooltipWindow(int millisecondsBeforeTipAppears = 700);
    ~CustomTooltipWindow() override;

    void setMillisecondsBeforeTipAppears(int newTimeMs = 700) noexcept;
    void displayTip(juce::Point<int> screenPosition, const juce::String& text);
    void hideTip();
    virtual juce::String getTipFor(juce::Component& c);

    enum ColourIds {
        backgroundColourId = 0x1001b00,
        textColourId = 0x1001c00,
        outlineColourId = 0x1001c10
    };

    float getDesktopScaleFactor() const override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    juce::Point<float> lastMousePos;
    // What a tip shown beside a control is beside: the tip follows it as it
    // moves or resizes (a strip widening under the pointer, say).
    juce::Component::SafePointer<juce::Component> besideComponent;
    static bool explains(const juce::Component* component) { return component != nullptr && component->getProperties().contains(explainsProperty); }
    juce::Point<int> tipScreenPos;
    juce::Component::SafePointer<juce::Component> lastComponentUnderMouse;
    juce::String tipShowing, lastTipUnderMouse, manuallyShownTip;
    int millisecondsBeforeTipAppears;
    juce::uint32 lastCompChangeTime = 0, lastHideTime = 0;
    bool reentrant = false, dismissalMouseEventOccurred = false;

    enum ShownManually { yes, no };
    void displayTipInternal(juce::Point<int>, const juce::String&, ShownManually, juce::Component* beside = nullptr);

    void paint(juce::Graphics&) override;
    void mouseEnter(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void timerCallback() override;
    void updatePosition(const juce::String&, juce::Point<int>, juce::Rectangle<int>, juce::Component* beside);
    void follow(juce::Component* beside);
    void componentMovedOrResized(juce::Component&, bool wasMoved, bool wasResized) override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CustomTooltipWindow)
};
