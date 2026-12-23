#include "iconSet.hpp"
#include "../look/lookDress.hpp"

#include "LruCache.hpp"
#include "skin/SkinLookStrategy.hpp"
#include "skin/silhouette.hpp"
#include "skinPrefs.hpp"
#include <algorithm>
#include <QGuiApplication>
#include <QPalette>
#include <QColor>
#include <QFile>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QSize>
#include <QSvgRenderer>

// See theme.cpp ensureAppResources(): a pre-main caller can beat the qrc's own
// global initializer, so force registration before the first table read.
static void ensureAppResources() { Q_INIT_RESOURCE(app); }

namespace stencil::gui {

  namespace {
    // Parsed once from the shared canon (common/config/icons.json via app.qrc); the
    // desktop-only glyphs are appended literally.
    const QHash<QString, QString>& iconTable() {
      static const QHash<QString, QString> t = [] {
        ensureAppResources();
        QHash<QString, QString> m;
        QFile f(":/config/icons.json");
        if (f.open(QIODevice::ReadOnly)) {
          const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
          for (auto it = o.begin(); it != o.end(); ++it)
            m.insert(it.key(), it.value().toString());
        }
        // Desktop-only extras (the web app can't quit / has no native menu).
        m.insert("power",
                 R"(<path d="M18.36 6.64a9 9 0 1 1-12.73 0"/><line x1="12" y1="2" x2="12" y2="12"/>)");
        m.insert("search",
                 R"(<circle cx="11" cy="11" r="8"/><line x1="21" y1="21" x2="16.65" y2="16.65"/>)");
        m.insert("more-vertical",
                 R"(<circle cx="12" cy="5" r="1.6" fill="currentColor" stroke="none"/><circle cx="12" cy="12" r="1.6" fill="currentColor" stroke="none"/><circle cx="12" cy="19" r="1.6" fill="currentColor" stroke="none"/>)");
        return m;
      }();
      return t;
    }

    // A skin's art comes first: a complete document, colour baked in, or empty to fall through.
    QString activeMarkup(const QString& name) {
      const QString doc = support::skinLook().iconSvg(name);
      return doc.isEmpty() ? iconTable().value(name) : doc;
    }

    // QSvgRenderer can't resolve the browser's `currentColor`; a whole document passes as it is.
    QString svgDoc(const QString& inner, const QString& hex) {
      if (inner.startsWith(QLatin1String("<svg"))) return inner;
      QString resolved = inner;
      resolved.replace("currentColor", hex);
      return QString(
                 R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" )"
                 R"(fill="none" stroke="%1" stroke-width="2" stroke-linecap="round" )"
                 R"(stroke-linejoin="round">%2</svg>)")
          .arg(hex, resolved);
    }
    // Bounded: an accent preview cycles hues, and every hue mints a fresh QIcon per glyph.
    LruCache<qint64, IconRequest>& requestIndex() {
      static LruCache<qint64, IconRequest> m(512);
      return m;
    }
  }  // namespace

  bool hasIcon(const QString& name) { return iconTable().contains(name); }
  QString iconMarkup(const QString& name) { return activeMarkup(name); }
  QString lineArtMarkup(const QString& name) { return iconTable().value(name); }
  QString iconSvgDocument(const QString& inner, const QColor& color) { return svgDoc(inner, color.name()); }

  void traceIcon(const QIcon& icon, const IconRequest& req) { requestIndex().insert(icon.cacheKey(), req); }

  QIcon posedIcon(const QString& inner, const IconRequest& req, const QColor& ink, bool withDisabled) {
    const QIcon own = support::skinLook().posedIcon(inner, req.size, req.dpr, req.gap, req.tool);
    return own.isNull() ? iconFromMarkup(inner, ink, req.size, req.dpr, withDisabled, req.gap) : own;
  }

  bool iconRequestForKey(qint64 cacheKey, IconRequest* out) {
    const IconRequest* req = requestIndex().find(cacheKey);
    if (!req) return false;
    if (out) *out = *req;
    return true;
  }

  namespace {
    // The theme's --disabled-text, so icon and label grey out together as in the browser.
    QColor mutedInk() {
      const QColor c = support::lookPalette().color(QPalette::Disabled, QPalette::WindowText);
      return c.isValid() ? c : QColor("#8a8f98");
    }
  }  // namespace

  QIcon iconFromMarkup(const QString& inner, const QColor& color, int size,
                       qreal dprIn, bool withDisabled, int gap, const QColor& deadInk) {
    if (inner.isEmpty() || size <= 0) return QIcon();
    gap = std::max(0, gap);
    const QString hex = color.name();
    const qreal dpr = dprIn > 0 ? dprIn : (qApp ? qApp->devicePixelRatio() : 1.0);
    QSvgRenderer renderer(svgDoc(inner, hex).toUtf8());
    // Rendered at the device pixel ratio for Retina; `gap` is transparent slack after the glyph.
    QPixmap pm(QSize(size + gap, size) * dpr);
    pm.fill(Qt::transparent);
    const QRectF glyphBox(0, 0, size * dpr, size * dpr);
    QPainter painter(&pm);
    painter.setRenderHint(QPainter::Antialiasing, true);
    if (!inner.contains(QLatin1String("crispEdges"))) renderer.render(&painter, glyphBox);
    else {   // QSvgRenderer always antialiases: pixel art paints on a whole multiple of its grid,
      // scaled nearest-neighbour — the browser's shape-rendering: crispEdges.
      const int grid = std::max(1, renderer.viewBox().width()), k = std::max(1, (int(size * dpr) + grid - 1) / grid);
      QImage art(QSize(grid, grid) * k, QImage::Format_ARGB32_Premultiplied);
      art.fill(Qt::transparent);
      { QPainter ap(&art); renderer.render(&ap); }
      painter.drawImage(glyphBox, art.scaled(glyphBox.size().toSize(), Qt::IgnoreAspectRatio, Qt::FastTransformation));
    }
    painter.end();
    pm.setDevicePixelRatio(dpr);

    QIcon icon(pm);
    if (!withDisabled) return icon;   // a posed frame on an enabled control never shows it
    // Disabled: RE-RENDERED in the muted ink at full strength, as the browser's currentColor
    // does; fading left a light theme's dark glyph a ghost on the pale chip.
    QPixmap off(pm.size());
    off.fill(Qt::transparent);
    const bool baked = inner.startsWith(QLatin1String("<svg"));
    QPixmap art = pm;
    art.setDevicePixelRatio(1.0);
    const int devPx = qMax(1, qRound(dpr));
    // Line art in the muted ink; a baked glyph in its skin's own dead art where it has one.
    const QColor dim = deadInk.isValid() ? deadInk : mutedInk();
    if (const QString dead = baked ? support::skinLook().deadIconSvg(inner) : svgDoc(inner, dim.name()); !dead.isEmpty()) {
      QSvgRenderer own(dead.toUtf8());
      QPainter dp(&off);
      dp.setRenderHint(QPainter::Antialiasing, true);
      if (!baked) dp.setOpacity(dim.alphaF());
      own.render(&dp, glyphBox);
    } else if (baked && support::skinTraits().isDisabledIconGreyed) {   // greyed 85% and faded, as the browser's grayscale(0.85) opacity(0.45)
      QImage grey = art.toImage().convertToFormat(QImage::Format_ARGB32);
      for (int y = 0; y < grey.height(); ++y)
        for (QRgb *c = reinterpret_cast<QRgb*>(grey.scanLine(y)), *end = c + grey.width(); c < end; ++c) {
          const auto to = [l = qGray(*c)](int v) { return v + (l - v) * 85 / 100; };
          *c = qRgba(to(qRed(*c)), to(qGreen(*c)), to(qBlue(*c)), qAlpha(*c));
        }
      QPainter dp(&off);
      dp.setOpacity(0.45);
      dp.drawImage(QPoint(0, 0), grey);
    } else {
      // A baked colour cannot be re-inked, so a dead glyph takes Win95's relief: a white cast
      // under a grey silhouette. A faded blit of it read as a smudge.
      QPainter dp(&off);
      dp.drawPixmap(QPoint(devPx, devPx), support::silhouetteOf(art, QColor(Qt::white)));   // `art` is at device pixels
      dp.drawPixmap(QPoint(0, 0), support::silhouetteOf(art, mutedInk()));
    }
    off.setDevicePixelRatio(dpr);
    icon.addPixmap(off, QIcon::Disabled);
    // A menu's highlight is the navy bar, and pixel art with its colour baked in cannot follow it:
    // a dark glyph vanished into it. Qt draws a highlighted item's icon in Active, so that mode
    // carries the same one-pixel light halo the browser gives it (css/webcore/icons.css).
    if (baked && support::skinTraits().hasHaloedGlyphs) {
      const QPixmap lit = support::silhouetteOf(art, QColor(Qt::white));
      QPixmap hot(pm.size());
      hot.fill(Qt::transparent);
      QPainter hp(&hot);
      for (const QPoint& at : {QPoint(devPx, 0), QPoint(-devPx, 0), QPoint(0, devPx), QPoint(0, -devPx)})
        hp.drawPixmap(at, lit);
      hp.drawPixmap(QPoint(0, 0), art);
      hp.end();
      hot.setDevicePixelRatio(dpr);
      icon.addPixmap(hot, QIcon::Active);
    }
    return icon;
  }

  QIcon themedIcon(const QString& name, const QColor& color, int size,
                   qreal dprIn, int gap, const QColor& deadInk) {
    const QString inner = activeMarkup(name);
    if (inner.isEmpty()) return QIcon();

    const qreal dpr = dprIn > 0 ? dprIn : (qApp ? qApp->devicePixelRatio() : 1.0);
    // Bounded: the logo's picker cycles accents on hover, minting an icon set per hue.
    static LruCache<QString, QIcon> cache(512);
    const QString key = name + '|' + color.name() + '|' + QString::number(size)
                        + '@' + QString::number(dpr)
                        + (gap > 0 ? "|g" + QString::number(gap) : QString())
                        + '/' + QString::number((deadInk.isValid() ? deadInk : mutedInk()).rgba(), 16)   // …the disabled glyph's ink moves with the theme
                        + '#' + QString::number(support::skinFace()) + support::skinLook().iconKey();   // …and a skin swaps the art
    if (const QIcon* hit = cache.find(key)) return *hit;

    QIcon icon;
    if (!support::skinLook().addIconStates(&icon, name, size, dpr, gap)) icon = iconFromMarkup(inner, color, size, dpr, true, gap, deadInk);
    cache.insert(key, icon);
    // A QIcon copy keeps its cacheKey (iconMotion.hpp's hover lookup).
    requestIndex().insert(icon.cacheKey(), IconRequest{name, color, size, dpr, gap});
    return icon;
  }

  QIcon rotatedIcon(const QString& name, const QColor& color, int size, qreal degrees,
                    qreal dprIn) {
    if (qFuzzyIsNull(degrees)) return themedIcon(name, color, size, dprIn);
    const QString inner = activeMarkup(name);
    if (inner.isEmpty()) return QIcon();

    const qreal dpr = dprIn > 0 ? dprIn : (qApp ? qApp->devicePixelRatio() : 1.0);
    QSvgRenderer renderer(svgDoc(inner, color.name()).toUtf8());
    QPixmap pm(QSize(size, size) * dpr);
    pm.fill(Qt::transparent);
    {
      QPainter painter(&pm);
      painter.setRenderHint(QPainter::Antialiasing, true);
      const QPointF centre(pm.width() / 2.0, pm.height() / 2.0);
      painter.translate(centre);
      painter.rotate(degrees);
      painter.translate(-centre);
      renderer.render(&painter);
    }
    pm.setDevicePixelRatio(dpr);
    return QIcon(pm);
  }

}  // namespace stencil::gui
