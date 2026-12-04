#pragma once
// The two installers of a skin: on, its look strategy, style and font go in; off, the theme's own come back.
// One per skin (webcore, aqua, retrowave, vice); the window's toggle calls them. Browser twin: ui/webcore/toggle.js,
// ui/aqua/toggle.js, ui/retrowave/toggle.js and ui/vice/toggle.js, which wear and shed the same way.
namespace stencil::support {

  void applyWebcoreLook(bool isOn);
  void applyAquaLook(bool isOn);
  void applyRetrowaveLook(bool isOn);
  void applyViceLook(bool isOn);

}  // namespace stencil::support
