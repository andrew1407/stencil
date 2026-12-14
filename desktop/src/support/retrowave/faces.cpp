#include "faces.hpp"

#include <algorithm>

namespace stencil::support {

  namespace {
    // color-mix(in srgb, c share%, transparent) with the share clamped to 0–100%, as CSS clamps it.
    QColor lit(const QColor& c, double share) { return rwAlpha(c, std::clamp(share, 0.0, 1.0)); }

    RwFace tile(const RwState& s, const RetrowaveTokens& t) {
      const double k = rwGlowK(t, s.on);
      RwFace f;
      f.radius = s.radius;
      if (s.disabled) {   // tiles.css :disabled: a muted, unlit outline on no tile
        f.fill = QColor(Qt::transparent);
        f.border = lit(t.muted, 0.55 * (0.4 + 0.6 * s.on));
        return f;
      }
      const QColor c = s.danger ? t.danger : t.a;
      f.border = lit(c, 0.4 + 0.6 * s.on);
      if (s.hover) {   // glow.css: the pointer's control burns brighter in its own neon
        f.fill = rwMix(c, 0.18, t.tile);
        f.border = c;
        f.ring = c;
        f.outer = {{12 * k, c}, {30 * k, lit(c, 0.5)}};
        f.inset = {{12, lit(c, 0.35), true}};
        return f;
      }
      if (s.active) {   // tiles.css .active: burning, a ring and two lights round it
        f.fill = rwMix(c, 0.26, t.tile);
        f.border = c;
        f.ring = c;
        f.outer = {{14 * k, c}, {30 * k, lit(c, 0.5)}};
        f.inset = {{12, lit(c, 0.4), true}};
        return f;
      }
      f.fill = s.primary ? rwMix(c, 0.3, t.tile) : t.tile;
      f.outer = {{8 * k, lit(c, 0.75 * s.on)}};
      f.inset = {{9 * k, lit(c, 0.3 * s.on), true}};
      return f;
    }

    RwFace field(const RwState& s, const RetrowaveTokens& t) {
      const double k = rwGlowK(t, s.on);
      RwFace f;
      f.radius = 7;
      if (s.disabled) return f;
      // tiles.css's 1.5px tube: the sheet's 1px border and half a pixel more just outside it, in its colour.
      f.ring = lit(t.a, 0.5 * (s.hover ? 1 : 0.3 + 0.4 * s.on));
      if (s.focus) {
        f.ring = t.a;
        f.outer = {{14 * k, t.a}};
      } else if (s.hover) {
        f.outer = {{10 * k, lit(t.a, 0.5)}};
      }
      return f;
    }
  }  // namespace

  RwFace rwFace(WidgetKind kind, const RwState& s, const RetrowaveTokens& t) {
    const double k = rwGlowK(t, s.on);
    switch (kind) {
      case WidgetKind::TILE: return tile(s, t);
      case WidgetKind::FIELD: return field(s, t);
      case WidgetKind::FRAME: {   // backdrop.css: the toolbar, canvas, panels and status lines
        RwFace f;
        f.radius = 10;
        f.border = lit(t.a, 0.35 + 0.65 * s.on);
        f.outer = {{10 * k, lit(t.a, 0.85 * s.on)}, {30 * k, lit(t.a, 0.4 * s.on)}};
        f.inset = {{14 * k, lit(t.a, 0.18 * s.on), true}};
        return f;
      }
      case WidgetKind::WINDOW: {   // windows.css: dialogs, menus, tips and notices, a window topped in the deeper shade
        RwFace f;
        f.radius = 10;
        f.fill = t.panel;
        f.border = lit(t.a, 0.35 + 0.65 * s.on);
        f.topBorder = lit(t.b, 0.35 + 0.65 * s.on);
        f.ring = lit(t.core, 0.3 * s.on);
        f.outer = {{10 * k, lit(t.a, s.on)}, {32 * k, lit(t.a, 0.55 * s.on)}};
        f.inset = {{18 * k, lit(t.a, 0.22 * s.on), true}};
        return f;
      }
      case WidgetKind::NONE: break;
    }
    return {};
  }

}  // namespace stencil::support
