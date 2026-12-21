#include "osci_CustomTooltipWindow.h"

CustomTooltipWindow::CustomTooltipWindow(int delayMs)
    : juce::Component("tooltip"), millisecondsBeforeTipAppears(delayMs)
{
    setAlwaysOnTop(true);
    setOpaque(true);
    setAccessible(false);

    auto& desktop = juce::Desktop::getInstance();

    if (desktop.getMainMouseSource().canHover()) {
        desktop.addGlobalMouseListener(this);
        startTimer(123);
    }
}

CustomTooltipWindow::~CustomTooltipWindow()
{
    hideTip();
    follow(nullptr);
    juce::Desktop::getInstance().removeGlobalMouseListener(this);
}

void CustomTooltipWindow::setMillisecondsBeforeTipAppears(const int newTimeMs) noexcept
{
    millisecondsBeforeTipAppears = newTimeMs;
}

void CustomTooltipWindow::paint(juce::Graphics& g)
{
    getLookAndFeel().drawTooltip(g, tipShowing, getWidth(), getHeight());
}

void CustomTooltipWindow::mouseEnter(const juce::MouseEvent& e)
{
    if (e.eventComponent == this)
        hideTip();
}

void CustomTooltipWindow::mouseDown(const juce::MouseEvent& e)
{
    if (isVisible() && !explains(e.eventComponent))
        dismissalMouseEventOccurred = true;
}

void CustomTooltipWindow::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&)
{
    if (isVisible())
        dismissalMouseEventOccurred = true;
}

// Positions come in screen coordinates (the app's interface size applied);
// the tip lays itself out in its own, at the scale of what it describes.
void CustomTooltipWindow::updatePosition(const juce::String& tip, juce::Point<int> screenPos, juce::Rectangle<int> screenArea, juce::Component* beside) {
    const auto toOwn = juce::Desktop::getInstance().getGlobalScaleFactor() / getDesktopScaleFactor();
    const auto parentArea = (screenArea.toFloat() * toOwn).toNearestInt();
    auto bounds = getLookAndFeel().getTooltipBounds(tip, (screenPos.toFloat() * toOwn).roundToInt(), parentArea);
    if (beside != nullptr) {
        const auto edge = (beside->getScreenBounds().toFloat() * toOwn).toNearestInt();
        if (explains(beside)) {
            const auto gap = static_cast<int>(beside->getProperties()[explainsProperty]);
            bounds = bounds.withPosition(edge.getX(), edge.getY() - gap - bounds.getHeight()).constrainedWithin(parentArea);
        } else {
            const auto gap = static_cast<int>(beside->getProperties()[besideProperty]);
            bounds = bounds.withPosition(edge.getRight() + gap, edge.getCentreY() - bounds.getHeight() / 2).constrainedWithin(parentArea);
        }
    }
    setBounds(bounds);
    setVisible(true);
}

void CustomTooltipWindow::follow(juce::Component* beside) {
    if (besideComponent.getComponent() == beside) {
        return;
    }
    if (besideComponent != nullptr) {
        besideComponent->removeComponentListener(this);
    }
    besideComponent = beside;
    if (beside != nullptr) {
        beside->addComponentListener(this);
    }
}

void CustomTooltipWindow::componentMovedOrResized(juce::Component& component, bool, bool) {
    if (&component == besideComponent.getComponent() && isVisible() && tipShowing.isNotEmpty()) {
        updatePosition(tipShowing, tipScreenPos, juce::Desktop::getInstance().getDisplays().getDisplayForPoint(tipScreenPos)->userArea, &component);
    }
}

void CustomTooltipWindow::displayTip(juce::Point<int> screenPos, const juce::String& tip)
{
    jassert(tip.isNotEmpty());
    displayTipInternal(screenPos, tip, ShownManually::yes);
}

void CustomTooltipWindow::displayTipInternal(juce::Point<int> screenPos, const juce::String& tip, ShownManually shownManually, juce::Component* beside)
{
    if (!reentrant) {
        juce::ScopedValueSetter<bool> setter(reentrant, true, false);

        if (tipShowing != tip) {
            tipShowing = tip;
            repaint();
        }

        // Add to desktop WITHOUT windowHasDropShadow to prevent Windows DirectComposition errors
        addToDesktop(juce::ComponentPeer::windowIsTemporary
                   | juce::ComponentPeer::windowIgnoresKeyPresses
                   | juce::ComponentPeer::windowIgnoresMouseClicks);

        tipScreenPos = screenPos;
        follow(beside);
        updatePosition(tip, screenPos, juce::Desktop::getInstance().getDisplays().getDisplayForPoint(screenPos)->userArea, beside);

        toFront(false);
        manuallyShownTip = shownManually == ShownManually::yes ? tip : juce::String();
        dismissalMouseEventOccurred = false;
    }
}

juce::String CustomTooltipWindow::getTipFor(juce::Component& c)
{
    // Check if mouse button is down
    if (explains(&c) || !juce::ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown()) {
        if (auto* ttc = dynamic_cast<juce::TooltipClient*>(&c))
            if (!c.isCurrentlyBlockedByAnotherModalComponent())
                return ttc->getTooltip();
    }

    return {};
}

void CustomTooltipWindow::hideTip()
{
    if (isVisible() && !reentrant) {
        tipShowing = {};
        manuallyShownTip = {};
        dismissalMouseEventOccurred = false;

        follow(nullptr);
        removeFromDesktop();
        setVisible(false);

        lastHideTime = juce::Time::getApproximateMillisecondCounter();
    }
}

// The scale of what the tip describes: the interface size and any editor
// scaling. (JUCE's helper leaves the interface size out of it.)
float CustomTooltipWindow::getDesktopScaleFactor() const {
    const auto global = juce::Desktop::getInstance().getGlobalScaleFactor();
    if (lastComponentUnderMouse != nullptr) {
        return juce::Component::getApproximateScaleFactorForComponent(lastComponentUnderMouse) * global;
    }
    return global;
}

std::unique_ptr<juce::AccessibilityHandler> CustomTooltipWindow::createAccessibilityHandler()
{
    return createIgnoredAccessibilityHandler(*this);
}

void CustomTooltipWindow::timerCallback()
{
    const auto mouseSource = juce::Desktop::getInstance().getMainMouseSource();
    auto* newComp = mouseSource.isTouch() ? nullptr : mouseSource.getComponentUnderMouse();

    if (manuallyShownTip.isNotEmpty()) {
        if (dismissalMouseEventOccurred || newComp == nullptr)
            hideTip();

        return;
    }

    // Always check for tooltips since we're using desktop windows
    {
        const auto newTip = newComp != nullptr ? getTipFor(*newComp) : juce::String();

        const auto mousePos = mouseSource.getScreenPosition();
        const auto mouseMovedQuickly = (mousePos.getDistanceFrom(lastMousePos) > 12);
        lastMousePos = mousePos;

        const auto tipChanged = (newTip != lastTipUnderMouse || newComp != lastComponentUnderMouse);
        const auto now = juce::Time::getApproximateMillisecondCounter();

        lastComponentUnderMouse = newComp;
        lastTipUnderMouse = newTip;

        if (tipChanged || dismissalMouseEventOccurred || mouseMovedQuickly)
            lastCompChangeTime = now;

        const auto showTip = [this, &mouseSource, &mousePos, &newTip, newComp] {
            if (explains(newComp) || mouseSource.getLastMouseDownPosition() != lastMousePos) {
                const auto beside = newComp != nullptr && (newComp->getProperties().contains(besideProperty) || explains(newComp));
                displayTipInternal(mousePos.roundToInt(), newTip, ShownManually::no, beside ? newComp : nullptr);
            }
        };

        if (isVisible() || now < lastHideTime + 500) {
            // if a tip is currently visible (or has just disappeared), update to a new one
            // immediately if needed..
            if (newComp == nullptr || dismissalMouseEventOccurred || newTip.isEmpty())
                hideTip();
            else if (tipChanged)
                showTip();
        } else {
            // if there isn't currently a tip, but one is needed, only let it appear after a timeout
            if (newTip.isNotEmpty()
                && newTip != tipShowing
                && (explains(newComp) || now > lastCompChangeTime + (juce::uint32)millisecondsBeforeTipAppears)) {
                showTip();
            }
        }
    }
}
