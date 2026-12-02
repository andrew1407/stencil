#pragma once
// The skin's light round a dialog with no backdrop to paint it (browser css/retrowave/windows.css box-shadow on
// .app-modal): an anchored popover, cut to its box, and a side-by-side window, which cannot paint past its own edge.
class QDialog;
class QWidget;

namespace stencil::gui {

  // A mouse-through sibling just under `overlay`, following it and gone with it; nothing when the skin has no ring.
  void installPopoverHalo(QWidget* overlay);
  // A mouse-through window under `dlg` while Multiple windows is on, gone with it; installed once per dialog.
  void installWindowHalo(QDialog* dlg);
  // Pins `halo` just below `dlg` and moving with it (popoverHaloMac.mm); elsewhere it is only kept off the box.
  void attachHaloBelow(QWidget* dlg, QWidget* halo);

}  // namespace stencil::gui
