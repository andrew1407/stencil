#pragma once
// A picture QSS can only take by path (a caret, an indicator, a bevel, a skin's bar), drawn into the cache
// folder at 1x and 2x the first time a run asks for it and found there for the rest of the run. Written
// through a QSaveFile, so a sheet loading it meanwhile reads a whole file; each family is pruned to its newest.
#include <QImage>
#include <QPainter>
#include <QSize>
#include <QString>

#include <functional>

namespace stencil::support {

  // Bumped when the cache's names or layout change: an older build's folder is never read.
  inline constexpr int ART_CACHE_VERSION = 1;
  // A family (`aq-ind`, `wc-bevel`: a key's first two '-' words) keeps this many keys, each its 1x and 2x
  // file; the ones this run wrote are never dropped, nor any written in the last ART_CACHE_KEEP_DAYS.
  inline constexpr int ART_CACHE_CAP = 32;
  inline constexpr int ART_CACHE_KEEP_DAYS = 7;   // another Stencil running now may still show them

  QString artCacheDir();
  // `draw(scale)` is the picture at `scale` device pixels per pixel; scale 2 only when `withRetina`.
  // Returns the 1x path, or empty where it cannot be written.
  QString cachedArt(const QString& key, const std::function<QImage(int scale)>& draw, bool withRetina = true);
  // `paint(p)` draws the 1x picture into `size`, antialiased; the 2x is the same drawing scaled.
  QString cachedArtPath(const QString& key, const QSize& size, const std::function<void(QPainter&)>& paint,
                        bool isRetina = true);
  // Drops `family`'s files past the newest ART_CACHE_CAP keys, this run's and the recent ones aside.
  void pruneArtFamily(const QString& family);

}  // namespace stencil::support
