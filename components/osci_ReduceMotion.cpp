#if JUCE_MAC
 #include <objc/message.h>
 #include <objc/runtime.h>
#elif JUCE_WINDOWS
extern "C" __declspec(dllimport) int __stdcall SystemParametersInfoW(unsigned int, unsigned int, void*, unsigned int);
#endif

namespace osci {

namespace {
bool readReduceMotion() {
   #if JUCE_MAC
    auto* workspaceClass = reinterpret_cast<id>(objc_getClass("NSWorkspace"));
    if (workspaceClass == nullptr) { return false; }
    auto* workspace = reinterpret_cast<id(*)(id, SEL)>(objc_msgSend)(workspaceClass, sel_registerName("sharedWorkspace"));
    const auto query = sel_registerName("accessibilityDisplayShouldReduceMotion");
    if (workspace == nullptr || !class_respondsToSelector(object_getClass(workspace), query)) { return false; }
    return reinterpret_cast<BOOL(*)(id, SEL)>(objc_msgSend)(workspace, query);
   #elif JUCE_WINDOWS
    // SPI_GETCLIENTAREAANIMATION: whether Windows shows animations.
    int animations = 1;
    if (SystemParametersInfoW(0x1042, 0, &animations, 0) == 0) { return false; }
    return animations == 0;
   #else
    return false;
   #endif
}
} // namespace

bool reduceMotion() {
    static std::atomic<double> checked {-1.0e9};
    static std::atomic<bool> reduced {false};
    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (now - checked.load() > 1000.0) {
        reduced = readReduceMotion();
        checked = now;
    }
    return reduced.load();
}

} // namespace osci
