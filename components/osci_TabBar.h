#pragma once

namespace osci {

/** A horizontal panel tab strip with a shared surface and selection underline.
    Owns the tab controls, not their page content. JUCE supplies tab accessibility
    and overflow handling; clients switch their content in onSelectionChanged.
*/
class TabBar final : public juce::TabbedButtonBar {
public:
    enum ColourIds {
        backgroundColourId = 0x2f31000,
        dividerColourId,
        textColourId,
        selectedTextColourId,
        indicatorColourId,
        hoverColourId
    };

    TabBar() : juce::TabbedButtonBar(juce::TabbedButtonBar::TabsAtTop) {
        setLookAndFeel(&tabLookAndFeel);
        setMinimumTabScaleFactor(1.0);
        setColour(backgroundColourId, Colours::veryDark());
        setColour(dividerColourId, Colours::text().withAlpha(0.13f));
        setColour(textColourId, Colours::textMuted());
        setColour(selectedTextColourId, Colours::text());
        setColour(indicatorColourId, Colours::accentColor());
        setColour(hoverColourId, Colours::text().withAlpha(0.05f));
    }

    ~TabBar() override { setLookAndFeel(nullptr); }

    void addTab(const juce::String& label) {
        juce::TabbedButtonBar::addTab(label, juce::Colours::transparentBlack, -1);
    }

    void setTabEnabled(int index, bool enabled) {
        auto* tab = getTabButton(index);
        if (tab != nullptr) { tab->setEnabled(enabled); }
    }

    void setSelectedIndex(int index, juce::NotificationType notification = juce::sendNotification) {
        setCurrentTabIndex(index, notification != juce::dontSendNotification);
    }

    // Dense layouts can reduce padding without shrinking the labels.
    void setTabSpacing(int minimumLength, int horizontalPadding) {
        minimumTabLength = juce::jmax(1, minimumLength);
        tabPadding = juce::jmax(0, horizontalPadding);
        resized();
        repaint();
    }

    // Replaces the default bold label font.
    void setFont(juce::Font font) {
        labelFont = std::move(font);
        resized();
        repaint();
    }

    // The width every tab needs at its natural length.
    int preferredWidth() const {
        int width = 0;
        for (int index = 0; index < getNumTabs(); ++index) { width += static_cast<Tab*>(getTabButton(index))->getBestTabLength(0); }
        return width;
    }

    std::function<void(int)> onSelectionChanged;

    // The hover wash and the underline are the bar's, so they glide from
    // tab to tab: the wash under the pointer, the underline to a new tab.
    void paint(juce::Graphics& g) override {
        PanelHeader::paintBackground(g, getLocalBounds().toFloat(), findColour(backgroundColourId));
        if (pointer.alpha() > 0.0f) {
            g.setColour(findColour(hoverColourId).withMultipliedAlpha(pointer.alpha()));
            g.fillRoundedRectangle(pointer.bounds(), 4.0f);
        }
        if (underline.alpha() > 0.0f) {
            g.setColour(findColour(indicatorColourId).withMultipliedAlpha(underline.alpha()));
            g.fillRoundedRectangle(underline.bounds(), 1.5f);
        }
    }
    void resized() override {
        juce::TabbedButtonBar::resized();
        // Layout moves the underline with its tab without cutting short a glide.
        // (JUCE lays out before announcing a new tab: until then it stays on the old one.)
        const auto target = underlineOf(underlineTab >= 0 ? underlineTab : getCurrentTabIndex());
        if (underline.showing() && target.has_value()) {
            underline.retarget(*target);
        } else {
            underline.snap(target);
        }
        auto* over = hovered != nullptr ? hovered.getComponent() : nullptr;
        if (over != nullptr) { pointer.retarget(over->getBounds().toFloat().reduced(4.0f, 4.0f)); }
    }

private:
    std::optional<juce::Rectangle<float>> underlineOf(int index) const {
        auto* tab = getTabButton(index);
        if (tab == nullptr || tab->getWidth() <= 0) { return std::nullopt; }
        const auto bounds = tab->getBounds().toFloat();
        return bounds.withTrimmedLeft(static_cast<float>(tabPadding)).withTrimmedRight(static_cast<float>(tabPadding)).withTop(bounds.getBottom() - 3.0f);
    }
    void pointerOn(juce::Component& tab, bool over) {
        if (over) {
            hovered = &tab;
            pointer.aim(tab.getBounds().toFloat().reduced(4.0f, 4.0f));
        } else if (hovered == &tab) {
            hovered = nullptr;
            pointer.aim(std::nullopt);
        }
    }
    // How far the underline has reached a tab, to light its name with it.
    // Only the tabs it leaves and reaches: one it passes stays as it is.
    float chosenAmount(const juce::Component& tab) const {
        auto* current = getTabButton(underlineTab >= 0 ? underlineTab : getCurrentTabIndex());
        auto* previous = getTabButton(previousTab);
        if (&tab != current && &tab != previous) { return 0.0f; }
        const auto bounds = tab.getBounds().toFloat();
        const auto reach = bounds.getIntersection(underline.bounds().withY(bounds.getY()).withHeight(bounds.getHeight())).getWidth();
        const auto full = juce::jmax(1.0f, bounds.getWidth() - 2.0f * static_cast<float>(tabPadding));
        return juce::jlimit(0.0f, 1.0f, reach / full) * underline.alpha();
    }
    Glide pointer {*this}, underline {*this};
    int underlineTab = -1, previousTab = -1;
    juce::Component::SafePointer<juce::Component> hovered;

    int minimumTabLength = 84, tabPadding = 18;
    std::optional<juce::Font> labelFont;
    struct TabLookAndFeel final : osci::LookAndFeel {
        explicit TabLookAndFeel(TabBar& bar) : bar(bar) {}
        juce::Typeface::Ptr getTypefaceForFont(const juce::Font& font) override {
            auto* parent = bar.getParentComponent();
            return (parent != nullptr ? parent->getLookAndFeel() : juce::LookAndFeel::getDefaultLookAndFeel()).getTypefaceForFont(font);
        }
        void drawTabAreaBehindFrontButton(juce::TabbedButtonBar&, juce::Graphics&, int, int) override {}
        TabBar& bar;
        int getTabButtonOverlap(int) override { return 0; }
        int getTabButtonSpaceAroundImage() override { return 0; }
    } tabLookAndFeel{*this};

    class Tab final : public juce::TabBarButton {
    public:
        Tab(const juce::String& label, TabBar& bar) : juce::TabBarButton(label, bar), bar(bar) {
            setWantsKeyboardFocus(true);
        }

        int getBestTabLength(int) override {
            juce::GlyphArrangement glyphs;
            glyphs.addLineOfText(font(), getButtonText(), 0.0f, 0.0f);
            return juce::jmax(bar.minimumTabLength, juce::roundToInt(glyphs.getBoundingBox(0, -1, true).getWidth()) + 2 * bar.tabPadding);
        }

        bool hitTest(int x, int y) override { return getLocalBounds().contains(x, y); }

        void paintButton(juce::Graphics& g, bool over, bool down) override {
            auto bounds = getLocalBounds().toFloat();
            juce::ignoreUnused(over, down);
            // The bar paints the wash and underline; the name lights as the underline arrives.
            const auto chosen = bar.chosenAmount(*this);
            g.setColour(bar.findColour(textColourId).interpolatedWith(bar.findColour(selectedTextColourId), chosen).withMultipliedAlpha(isEnabled() ? 1.0f : 0.4f));
            g.setFont(font());
            g.drawFittedText(getButtonText(), getLocalBounds().reduced(bar.tabPadding, 0).withTrimmedBottom(2), juce::Justification::centred, 1);
            if (hasKeyboardFocus(false) && keyboardFocus) {
                g.setColour(bar.findColour(indicatorColourId).withAlpha(0.7f));
                g.drawRoundedRectangle(bounds.reduced(4.0f, 5.0f), 3.0f, 1.0f);
            }
        }

        void focusGained(FocusChangeType cause) override {
            if (cause == focusChangedByTabKey) { keyboardFocus = true; }
            if (cause == focusChangedByMouseClick) { keyboardFocus = false; }
            repaint();
        }

        void focusLost(FocusChangeType) override { repaint(); }

        void buttonStateChanged() override {
            juce::TabBarButton::buttonStateChanged();
            const auto over = isOver() && isEnabled();
            if (over != pointed) {
                pointed = over;
                bar.pointerOn(*this, over);
            }
        }

        void mouseDown(const juce::MouseEvent& event) override {
            keyboardFocus = false;
            juce::TabBarButton::mouseDown(event);
        }

        bool keyPressed(const juce::KeyPress& key) override {
            const bool previous = key == juce::KeyPress::leftKey;
            const bool next = key == juce::KeyPress::rightKey;
            if (previous || next || key == juce::KeyPress::homeKey || key == juce::KeyPress::endKey) {
                const int count = bar.getNumTabs();
                int index = key == juce::KeyPress::homeKey ? count - 1 : (key == juce::KeyPress::endKey ? 0 : getIndex());
                const int direction = previous || key == juce::KeyPress::endKey ? -1 : 1;
                for (int attempt = 0; attempt < count; ++attempt) {
                    index = (index + direction + count) % count;
                    auto* tab = bar.getTabButton(index);
                    if (tab != nullptr && tab->isEnabled()) {
                        bar.setSelectedIndex(index);
                        static_cast<Tab*>(tab)->keyboardFocus = false;
                        tab->grabKeyboardFocus();
                        break;
                    }
                }
                return true;
            }
            return juce::TabBarButton::keyPressed(key);
        }

    private:
        juce::Font font() const {
            if (bar.labelFont.has_value()) { return *bar.labelFont; }
            const juce::Font requested(juce::FontOptions(14.0f, juce::Font::bold));
            return juce::Font(juce::FontOptions(bar.getLookAndFeel().getTypefaceForFont(requested))).withHeight(14.0f);
        }
        TabBar& bar;
        bool keyboardFocus = false, pointed = false;
    };

    juce::TabBarButton* createTabButton(const juce::String& label, int) override { return new Tab(label, *this); }

    void currentTabChanged(int index, const juce::String&) override {
        // Glides once the bar is showing; it starts where it belongs.
        previousTab = underlineTab;
        underlineTab = index;
        if (underline.showing()) {
            underline.aim(underlineOf(index));
        } else {
            underline.snap(underlineOf(index));
        }
        if (onSelectionChanged) { onSelectionChanged(index); }
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TabBar)
};

} // namespace osci
