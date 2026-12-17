#pragma once

namespace osci {

// The highlight in a pop-up menu glides from item to item (as the ring does
// over a row of tools) instead of jumping, waits over separators, and fades
// once the pointer leaves the menu. Arrow keys move it the same way.
//
// osci::LookAndFeel does this for every menu: attach() from
// preparePopupMenuWindow(), painted() from drawPopupMenuItemWithOptions(),
// and items drawn with no highlight fill of their own. It paints PopupMenu's
// highlightedBackgroundColourId, rounded, where an item's fill would be.
class MenuGlide final : public juce::Component, private juce::ComponentListener {
public:
    static constexpr int insetX = 5, insetY = 1;
    static constexpr float radius = 4.0f;

    static void attach(juce::Component& window) { new MenuGlide(window); }
    // JUCE draws its highlighted item as highlighted, by pointer or by keys,
    // so the glide notes which that is. A menu paints its glide before its
    // items, so the item belongs to the glide painted last.
    static void painted(const juce::PopupMenu::Item& item, bool highlighted) {
        auto* glide = painting();
        if (glide == nullptr) { return; }
        if (highlighted) {
            glide->litItem = &item;
        } else if (glide->litItem == &item) {
            glide->litItem = nullptr;
        }
    }

    // How much of an item the glide covers now, 0 to 1, so its name
    // brightens with the box rather than with the pointer.
    static float coverage(const juce::PopupMenu::Item& item) {
        auto* glide = painting();
        if (glide == nullptr || glide->lens.alpha() <= 0.0f) { return 0.0f; }
        auto* holder = glide->holderOf(&item);
        if (holder == nullptr) { return 0.0f; }
        const auto place = holder->getBounds().toFloat().reduced(static_cast<float>(insetX), static_cast<float>(insetY));
        const auto overlap = place.getIntersection(glide->lens.bounds());
        if (place.isEmpty() || overlap.isEmpty()) { return 0.0f; }
        return juce::jlimit(0.0f, 1.0f, overlap.getHeight() / place.getHeight()) * glide->lens.alpha();
    }

    void paint(juce::Graphics& g) override {
        painting() = this;
        if (lens.alpha() <= 0.0f) { return; }
        g.setColour(window.findColour(juce::PopupMenu::highlightedBackgroundColourId).withMultipliedAlpha(lens.alpha()));
        g.fillRoundedRectangle(lens.bounds(), radius);
    }

private:
    // Behind the items, over the menu's background; gone with the menu.
    explicit MenuGlide(juce::Component& menu) : window(menu) {
        setInterceptsMouseClicks(false, false);
        setAccessible(false);
        setBounds(window.getLocalBounds());
        window.addAndMakeVisible(this);
        toBack();
        window.addComponentListener(this);
        frames.emplace(this, [this] { follow(); });
    }
    ~MenuGlide() override {
        if (painting() == this) { painting() = nullptr; }
    }
    void componentMovedOrResized(juce::Component&, bool, bool) override { setBounds(window.getLocalBounds()); }
    void componentBeingDeleted(juce::Component&) override {
        window.removeComponentListener(this);
        delete this;
    }

    static MenuGlide*& painting() {
        static MenuGlide* glide = nullptr;
        return glide;
    }
    // The menu item holding an Item: JUCE keeps each Item inside its item
    // component, so it is the child whose start lies just before it.
    juce::Component* holderOf(const void* item) const {
        if (item == nullptr) { return nullptr; }
        juce::Component* found = nullptr;
        auto nearest = std::numeric_limits<std::ptrdiff_t>::max();
        for (auto* child : window.getChildren()) {
            if (child == this) { continue; }
            const auto offset = static_cast<const char*>(item) - reinterpret_cast<const char*>(child);
            if (offset >= 0 && offset < nearest) {
                nearest = offset;
                found = child;
            }
        }
        return found;
    }
    void follow() {
        auto* item = holderOf(litItem);
        if (item != nullptr) {
            const auto target = item->getBounds().toFloat().reduced(static_cast<float>(insetX), static_cast<float>(insetY));
            // The same item moved (the menu scrolled): it follows at once.
            if (item == last && lens.showing()) {
                lens.retarget(target);
            } else {
                lens.aim(target);
            }
            last = item;
            return;
        }
        last = nullptr;
        // Over a separator or a disabled item it waits; out of the menu, it fades.
        if (!window.getLocalBounds().contains(window.getMouseXYRelative())) { lens.aim(std::nullopt); }
    }

    juce::Component& window;
    Glide lens {*this, 120.0};
    const void* litItem = nullptr;
    juce::Component* last = nullptr;
    std::optional<juce::VBlankAttachment> frames;
};

}
