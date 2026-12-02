// The portable half of macWindows.hpp: weak no-ops off macOS and in binaries built without macWindowsMac.mm (MSVC has
// no weak symbols).
#include "macWindows.hpp"

namespace stencil::support {

#if defined(_MSC_VER)
  void installSrgbWindows() {}
  void holdOnScreen(QWidget*, int) {}
#else
  __attribute__((weak)) void installSrgbWindows() {}
  __attribute__((weak)) void holdOnScreen(QWidget*, int) {}
#endif

}  // namespace stencil::support
