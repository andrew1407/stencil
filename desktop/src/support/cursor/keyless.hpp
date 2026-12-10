#pragma once
// The cursor over a window that is not key (the floating chat while the editor holds the keyboard, any menu): AppKit honours
// a view's cursor only in the key window, so the widget under the pointer has its shape set natively here, as the
// browser's `cursor: pointer` shows over any part of the page. Body: keylessMac.mm; a no-op everywhere else.
class QApplication;

namespace stencil::gui {

  void installKeylessCursor(QApplication* app);

}
