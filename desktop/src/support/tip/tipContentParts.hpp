#pragma once
// Private seam between the tipContent TUs: the key-rendering helpers the render and wiring
// halves reach for, and the bound on the caps they paint. Not part of the public tipContent.hpp surface.
#include "tipContent.hpp"
#include <QStringList>

namespace stencil::gui::tipdetail {

  QString keysHtml(const QString& combo, const Palette& pal, bool mac, qreal scale = 1.0, int lift = 0);
  // `joiner` = the "+" between caps: no face, muted, a picture of its own so it centres. The picture and its px.
  std::pair<QImage, QSize> capImage(const QString& label, const Palette& pal, bool joiner, qreal scale, int lift);
  // The caps a combo shows, "+" between each: Apple prints ⇧⌘S with no joiner, but a run of bare glyphs reads as one symbol.
  QStringList capLabels(const QString& combo, bool mac);
  QString highlightKeys(const QString& text, const Palette& pal, bool mac);

  // Painted caps held, the least recently used dropped past the cap: every custom accent mints new ones.
  inline constexpr int KEYCAP_CACHE_CAP = 512;
  int keycapCacheSize();

}  // namespace stencil::gui::tipdetail
