#pragma once
// The creed page's sea of light as pure math (common/config/creed.json `field`): seeded motes on a wavy sea surface,
// flowing towards the eye and reborn at the far end, projected in perspective onto a w×h window at a time in seconds.
// A frame is a function of time alone, so nothing accumulates. Twin of browser/js/ui/creed/field.js.
#include "config.hpp"

#include <QString>
#include <QStringList>
#include <QVector>

#include <optional>

namespace stencil::support {

  // A mote's seeds: across the sea and in depth, a height in the slab over the surface, a size and a brightness.
  struct FieldMote { double x = 0, z = 0, dy = 0, size = 0, alpha = 0; };
  // Where it lands: px, its radius in px, its alpha and how far it is (0 near – 1 far).
  struct FieldPoint { double x = 0, y = 0, r = 0, alpha = 0, far = 0; };

  QVector<FieldMote> fieldMotes(const CreedField& spec);
  // The sea's height at (x, z) at `t` s: the sum of its travelling waves.
  double surfaceAt(double x, double z, double t, const QVector<CrWave>& waves);
  // 0 at the far end, 1 at the eye.
  double runOf(double z, const CreedField& spec);
  // One mote at `t` s on a w×h window, or none off it.
  std::optional<FieldPoint> projectMote(const FieldMote& m, double t, double w, double h, const CreedField& spec);
  // The sprite a mote of farness `far` is drawn with, and the colour of each.
  int spriteIndex(double far, const CreedField& spec);
  QStringList spriteColors(const CreedField& spec);

}  // namespace stencil::support
