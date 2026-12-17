namespace osci {

SmoothScrolling::SmoothScrolling() {
    heard = juce::Desktop::getInstance().getMouseWheelMoveCounter();
    juce::Desktop::getInstance().addGlobalMouseListener(this);
}

SmoothScrolling::~SmoothScrolling() {
    juce::Desktop::getInstance().removeGlobalMouseListener(this);
    for (auto& bar : bars) {
        if (bar->bar != nullptr) { bar->bar->removeListener(this); }
    }
}

std::vector<SmoothScrolling::Bar*> SmoothScrolling::barsAround(juce::Component* component) {
    bars.erase(std::remove_if(bars.begin(), bars.end(), [](const auto& bar) { return bar->bar == nullptr; }), bars.end());
    std::vector<Bar*> found;
    const auto add = [this, &found](juce::Component* child) {
        auto* bar = dynamic_cast<juce::ScrollBar*>(child);
        if (bar == nullptr) { return; }
        auto* watched = &watch(*bar);
        if (std::find(found.begin(), found.end(), watched) == found.end()) { found.push_back(watched); }
    };
    // Whatever handles a wheel event keeps its scroll bars within two levels
    // of itself (a list's are in its viewport), and it is the component
    // under the pointer or one above it.
    for (auto* above = component; above != nullptr; above = above->getParentComponent()) {
        add(above);
        for (auto* child : above->getChildren()) {
            add(child);
            for (auto* grandchild : child->getChildren()) { add(grandchild); }
        }
    }
    return found;
}

SmoothScrolling::Bar& SmoothScrolling::watch(juce::ScrollBar& scrollBar) {
    for (auto& bar : bars) {
        if (bar->bar == &scrollBar) { return *bar; }
    }
    auto& bar = *bars.emplace_back(std::make_unique<Bar>());
    bar.bar = &scrollBar;
    bar.settled = bar.set = scrollBar.getCurrentRangeStart();
    scrollBar.addListener(this);
    return bar;
}

void SmoothScrolling::scrollBarMoved(juce::ScrollBar* scrollBar, double start) {
    if (moving) { return; }
    const auto wheel = juce::Desktop::getInstance().getMouseWheelMoveCounter();
    for (auto& bar : bars) {
        if (bar->bar != scrollBar) { continue; }
        // A wheel event not yet heard is moving it (a viewport says so at
        // once): remember where it was, for when the event is heard.
        if (wheel != heard) {
            if (bar->wheel != wheel) {
                bar->beforeWheel = expected(*bar, heard);
                bar->wheel = wheel;
            }
            continue;
        }
        // Moved by something else (a drag, a key, the app): the glide stops.
        if (bar->frames != nullptr && !juce::approximatelyEqual(start, bar->set)) { bar->frames.reset(); }
        bar->settled = start;
    }
}

void SmoothScrolling::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) {
    const auto glides = SmoothWheel::glides(wheel);
    const auto now = juce::Time::getMillisecondCounterHiRes();
    const auto count = juce::Desktop::getInstance().getMouseWheelMoveCounter();
    heard = count;
    for (auto* bar : barsAround(event.eventComponent)) {
        const auto was = expected(*bar, count);
        bar->wheel = -1;
        const auto start = bar->bar->getCurrentRangeStart();
        if (juce::approximatelyEqual(start, was)) { continue; }
        if (glides) {
            glide(*bar, was, wheel, now);
        } else {
            bar->frames.reset();
            bar->settled = start;
        }
    }
}

void SmoothScrolling::glide(Bar& bar, double expected, const juce::MouseWheelDetails& wheel, double now) {
    auto& scrollBar = *bar.bar;
    // JUCE picked the way; the distance is Chrome's, in the bar's units (a
    // view's pixels, or a code editor's lines), which its visible part
    // gives against the bar's length.
    const auto length = scrollBar.isVertical() ? scrollBar.getHeight() : scrollBar.getWidth();
    const auto perPixel = length > 0 && scrollBar.getCurrentRangeSize() > 0.0 ? scrollBar.getCurrentRangeSize() / length : 1.0;
    const auto pixels = SmoothWheel::pixelsFor(std::max(std::abs(wheel.deltaX), std::abs(wheel.deltaY)));
    const auto jump = std::copysign(pixels * perPixel, scrollBar.getCurrentRangeStart() - expected);
    const auto gliding = bar.frames != nullptr;
    // Where it was heading, from where it is now, at the speed it has.
    const auto t = gliding ? progress(bar, now) : 1.0;
    const auto a = std::max(0.0, t - 0.01), b = std::min(1.0, t + 0.01);
    const auto velocity = gliding && b > a ? (bar.target - bar.from) * (eased(bar, b) - eased(bar, a)) / (b - a) / bar.duration : 0.0;
    const auto limit = scrollBar.getRangeLimit();
    bar.target = juce::jlimit(limit.getStart(), std::max(limit.getStart(), limit.getEnd() - scrollBar.getCurrentRangeSize()), (gliding ? bar.target : expected) + jump);
    bar.from = expected;
    bar.started = now;
    const auto distance = bar.target - expected;
    bar.duration = SmoothWheel::durationForPixels(std::abs(distance) / perPixel);
    // Chrome's cap: never so long that it seems to pull back.
    if (std::abs(velocity) > 0.0) { bar.duration = std::min(bar.duration, 2.5 * std::abs(distance) / std::abs(velocity)); }
    bar.curve = SmoothWheel::curveFrom(std::abs(distance) > 0.0 ? velocity / distance * bar.duration : 0.0);
    // Back to where it was before anything is painted, then on from there.
    move(bar, expected);
    if (!gliding) {
        bar.frames = std::make_unique<juce::VBlankAttachment>(&scrollBar, [this, &bar] { step(bar); });
    }
}

void SmoothScrolling::step(Bar& bar) {
    if (bar.bar == nullptr) {
        bar.frames.reset();
        return;
    }
    const auto t = progress(bar, juce::Time::getMillisecondCounterHiRes());
    move(bar, t >= 1.0 ? bar.target : bar.from + (bar.target - bar.from) * eased(bar, t));
    // Deleting the attachment from inside its own callback is safe in JUCE.
    if (t >= 1.0) { bar.frames.reset(); }
}

void SmoothScrolling::move(Bar& bar, double start) {
    const juce::ScopedValueSetter<bool> marking(moving, true);
    // At once, so the view moves with it now rather than on a later message.
    bar.bar->setCurrentRangeStart(start, juce::sendNotificationSync);
    // The view may round it to a whole pixel.
    bar.set = bar.settled = bar.bar->getCurrentRangeStart();
}

}
