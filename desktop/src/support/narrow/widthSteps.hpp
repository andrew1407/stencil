#pragma once
// The narrow-window steps, keyed on a top-level window's width as the browser keys them on the
// viewport's (browser css/animations/responsive.css). A window carries its step as three flags the
// sheet selects on (`[narrow960="true"]`) and the modal shell reads; a dialog copies its host's.
#include <QWidget>

namespace stencil::support {

  enum class WidthStep { WIDE, TABLET, PHONE, SMALL };

  // The @media (max-width: …) steps of browser animations/responsive.css, px of the window's width.
  inline constexpr int TABLET_MAX_W = 960;
  inline constexpr int PHONE_MAX_W = 680;
  inline constexpr int SMALL_MAX_W = 460;

  inline constexpr const char* NARROW_960_PROPERTY = "narrow960";
  inline constexpr const char* NARROW_680_PROPERTY = "narrow680";
  inline constexpr const char* NARROW_460_PROPERTY = "narrow460";

  inline WidthStep widthStepFor(int width) {
    if (width <= SMALL_MAX_W) return WidthStep::SMALL;
    if (width <= PHONE_MAX_W) return WidthStep::PHONE;
    if (width <= TABLET_MAX_W) return WidthStep::TABLET;
    return WidthStep::WIDE;
  }

  // What `w`'s window was last told; a window nobody steps stays WIDE.
  inline WidthStep widthStepOf(const QWidget* w) {
    const QWidget* top = w ? w->window() : nullptr;
    if (!top) return WidthStep::WIDE;
    if (top->property(NARROW_460_PROPERTY).toBool()) return WidthStep::SMALL;
    if (top->property(NARROW_680_PROPERTY).toBool()) return WidthStep::PHONE;
    if (top->property(NARROW_960_PROPERTY).toBool()) return WidthStep::TABLET;
    return WidthStep::WIDE;
  }

  // True when the flags changed. A WIDE window carries none of them, so the wide sheet matches as before.
  inline bool setWidthStep(QWidget* w, WidthStep step) {
    if (!w || widthStepOf(w) == step) return false;
    const auto flag = [w](const char* name, bool on) { w->setProperty(name, on ? QVariant(true) : QVariant()); };
    flag(NARROW_960_PROPERTY, step != WidthStep::WIDE);
    flag(NARROW_680_PROPERTY, step == WidthStep::PHONE || step == WidthStep::SMALL);
    flag(NARROW_460_PROPERTY, step == WidthStep::SMALL);
    return true;
  }

  // The sheet re-matched over `root` and every widget under it, after its flags changed.
  void repolishTree(QWidget* root);

  // One application-wide watcher: a dialog takes its host's step as it polishes, and is capped to the
  // host's narrow width and height as it shows (responsive.css `#settings-modal, .app-modal`).
  void installModalFit();

}  // namespace stencil::support
