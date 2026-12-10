#pragma once
// The two installers of a skin: on, its look strategy, style and font go in; off, the theme's own come back.
// One per skin; the window's toggle calls them. Browser twin: each skin's ui/<skin>/toggle.js, which wears and sheds
// the same way.
namespace stencil::support {

  void applyWebcoreLook(bool isOn);
  void applyAquaLook(bool isOn);
  void applyRetrowaveLook(bool isOn);
  void applyViceLook(bool isOn);
  void applyDestinyLook(bool isOn);
  void applyCreedLook(bool isOn);
  void applyPlayStencilLook(bool isOn);
  void applyFeelStencilLook(bool isOn);

}  // namespace stencil::support
