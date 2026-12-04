#pragma once
// Neon's incognito beam as numbers: common/config/motion.json's BEAM_* keys through the qrc, read once, each
// falling back to its default here. Browser twin: js/ui/canvas/incognitoBeam.js.
#include "../../support/uiTimings.hpp"

namespace stencil::gui::incognitoBeam {

  struct Tune {
    int ms = 900;           // the run, ms, before the speed
    double bandPx = 12;     // how deep a lit strip reaches in from the frame's edge
    double trailPx = 90;    // the glow trailing the head, px of the frame
    double headPx = 11;     // the head's flare radius; its haze is 2.2x
    double fadeAt = 0.88;   // the share of the run where the head starts to fade
  };

  inline const Tune& tune() {
    static const Tune t = [] {
      Tune out;
      out.ms = support::motionUiMs("BEAM_MS", out.ms);
      out.bandPx = support::motionUiNumber("BEAM_BAND_PX", out.bandPx);
      out.trailPx = support::motionUiNumber("BEAM_TRAIL_PX", out.trailPx);
      out.headPx = support::motionUiNumber("BEAM_HEAD_PX", out.headPx);
      out.fadeAt = support::motionUiNumber("BEAM_FADE_AT", out.fadeAt);
      return out;
    }();
    return t;
  }

}  // namespace stencil::gui::incognitoBeam
