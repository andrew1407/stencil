#pragma once
#include <cstdint>

// Ctrl/⌘ tapped twice pins the cursor-coordinate tooltip (HoverTip) as if the key were held; the next
// press of it, a context menu, Escape, a lost focus or leaving the canvas lets go (HoverTipLatch.cpp).
// Port of browser/js/ui/tip/coordLatch.js.
namespace stencil::gui {

  class CoordLatch {
   public:
    enum class Press { NONE, ON, OFF };

    explicit CoordLatch(std::int64_t windowMs = 350) : windowMs(windowMs) {}

    bool isOn() const { return on; }

    // A non-repeat press of `key` at `nowMs`. The press that lets go starts no count.
    Press press(int key, std::int64_t nowMs) {
      if (on) { on = false; tapKey = 0; return Press::OFF; }
      if (key == tapKey && nowMs - tapAt <= windowMs) { on = true; tapKey = 0; return Press::ON; }
      tapKey = key;
      tapAt = nowMs;
      return Press::NONE;
    }

    // Another key or a click came with the first tap: it was a shortcut, not a tap.
    void chord() { tapKey = 0; }

    bool drop() {
      const bool was = on;
      on = false;
      tapKey = 0;
      return was;
    }

   private:
    std::int64_t windowMs;
    bool on = false;
    int tapKey = 0;   // 0 = no first tap pending
    std::int64_t tapAt = 0;
  };

}  // namespace stencil::gui
