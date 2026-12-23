#pragma once
// The settings that are a window's look: with Settings::syncVisuals off each window keeps its own, on they are every
// window's. Every other setting is always shared. Browser twin: core/settings/tabLook.js LOOK_KEYS and DRAWING_LOOK.
#include "fileStore.hpp"

namespace stencil::gui {

  template <typename Visit>
  void eachLookField(Visit visit) {
    visit(&Settings::themeMode), visit(&Settings::accentColor), visit(&Settings::toolbarLayout), visit(&Settings::fsEdgeReveal);
    visit(&Settings::motionMode), visit(&Settings::drawingAnimations), visit(&Settings::motionSpeed), visit(&Settings::consoleSpeed);
    visit(&Settings::multiWindow), visit(&Settings::hoverPreview);
    visit(&Settings::defaultColor), visit(&Settings::defaultPointColor), visit(&Settings::defaultThickness);
    visit(&Settings::defaultPointSize), visit(&Settings::defaultStyle), visit(&Settings::defaultFillColor);
    visit(&Settings::selGlowColor), visit(&Settings::hoverRingColor), visit(&Settings::focusRingColor);
    visit(&Settings::holdDrawDelay);
  }

  inline void copyLook(Settings& to, const Settings& from) {
    eachLookField([&](auto field) { to.*field = from.*field; });
  }
  inline bool isSameLook(const Settings& a, const Settings& b) {
    bool same = true;
    eachLookField([&](auto field) { same = same && a.*field == b.*field; });
    return same;
  }

}  // namespace stencil::gui
