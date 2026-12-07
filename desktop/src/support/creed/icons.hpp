#pragma once
// The creed skin's glyphs (browser css/creed/tiles.css .ic): the app's line-art drawn as the game's key prompts — crisp
// white, a touch finer (1.7px), lifted by a dark 1px halo; gold under the pointer, pale gold chosen, grey and bare dead.
// The line-art is the theme's own (icon/iconSet.hpp), so the motion hooks keep their parts.
#include <QColor>
#include <QIcon>
#include <QImage>
#include <QPixmap>
#include <QString>

namespace stencil::support {

  // The glyph at `size` logical px and `gap` px of slack after it, in `ink`, its halo with it unless `bare`.
  // `halo` is the drop-shadow's colour and `haloPx` its CSS blur (px); `stroke` the line's width in the 24-unit box.
  struct CreedStroke { qreal stroke = 1.7; QColor halo = QColor(0, 0, 0, 230); qreal haloPx = 1; };
  QPixmap creedIconPixmap(const QString& name, int size, qreal dpr, int gap, const QColor& ink, bool bare = false,
                          const CreedStroke& line = {});
  QPixmap creedMarkupPixmap(QString inner, int size, qreal dpr, int gap, const QColor& ink, bool bare = false,
                            const CreedStroke& line = {});
  void addCreedMarkupStates(QIcon* icon, const QString& inner, int size, qreal dpr, int gap);
  QIcon creedRingMarkupIcon(const QString& inner, bool danger, int size, qreal dpr);
  // Every mode and state: white at rest, gold hovered, pale gold chosen, the dim grey disabled. False for an unknown name.
  bool addCreedIconStates(QIcon* icon, const QString& name, int size, qreal dpr, int gap);
  // tiles.css #controls-body .btn-icon .ic: a HUD ring's glyph — bold cream (pale red for danger), white and glowing gold
  // hovered, the gold ink chosen, dim and finer dead.
  QIcon creedRingIcon(const QString& name, bool danger, int size, qreal dpr);
  // tiles.css .idle-create-btn .ic: the picture glyph white and bare, or gold in the hot halo; kept per state, size and ratio.
  // `glyphMs` >= 0: posed that far into its hover motion (iconMotion.json "image"), drawn fresh each frame.
  QImage creedIdleGlyph(bool hot, int size, qreal dpr, double glyphMs = -1);

}  // namespace stencil::support
