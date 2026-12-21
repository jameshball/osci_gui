#pragma once

#include "osci_CustomTooltipWindow.h"

namespace osci {
// A "?" beside a name that needs explaining: what it is, shown above it at
// once while pointed at. Only for a term someone new can't be expected to
// know. Needs the window's CustomTooltipWindow, which the editors have.
class HelpMark final : public juce::Component, public juce::SettableTooltipClient {
public:
    HelpMark(const juce::String& term, const juce::String& explanation) {
        setName("What is " + term + "?");
        setTitle(getName());
        setDescription(explanation);
        setTooltip(explanation);
        getProperties().set(CustomTooltipWindow::explainsProperty, 0);
    }
    // The ring's width, in room enough to point at.
    static constexpr int ring = 14, room = 26;
    void paint(juce::Graphics& g) override {
        const auto circle = getLocalBounds().toFloat().withSizeKeepingCentre(static_cast<float>(ring), static_cast<float>(ring));
        const auto over = isMouseOver();
        g.setColour(juce::Colours::white.withAlpha(over ? .6f : .3f));
        g.drawEllipse(circle.reduced(.5f), 1.0f);
        g.setColour(over ? juce::Colours::white : Colours::textMuted());
        g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
        g.drawText("?", circle, juce::Justification::centred, false);
    }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
};
}
