#include "iconMotion.hpp"
#include "iconSet.hpp"
#include "../skin/SkinLookStrategy.hpp"

#include <QSet>
#include <QHash>
#include <QRegularExpression>
#include <QSvgRenderer>

namespace stencil::gui {

  IconPose icm::lerpPose(const IconPose& a, const IconPose& b, double u) {
    IconPose p;
    p.tx = mix(a.tx, b.tx, u);
    p.ty = mix(a.ty, b.ty, u);
    p.rotate = mix(a.rotate, b.rotate, u);
    p.sx = mix(a.sx, b.sx, u);
    p.sy = mix(a.sy, b.sy, u);
    p.skewX = mix(a.skewX, b.skewX, u);
    p.hasDashOffset = a.hasDashOffset || b.hasDashOffset;
    p.dashOffset = mix(a.dashOffset, b.dashOffset, u);
    p.hasOpacity = a.hasOpacity || b.hasOpacity;
    p.opacity = mix(a.opacity, b.opacity, u);
    return p;
  }

  double icm::ease(QEasingCurve::Type type, double u) {
    return QEasingCurve(type).valueForProgress(std::clamp(u, 0.0, 1.0));
  }


  // A WHOLE number of turns is identity, so the rest frame is the canon's markup byte for byte.
  bool icm::isIdentity(const IconPose& p) {
    const double spun = std::fmod(std::abs(p.rotate), 360.0);
    return std::abs(p.tx) < 1e-4 && std::abs(p.ty) < 1e-4
           && (spun < 1e-4 || 360.0 - spun < 1e-4) && std::abs(p.sx - 1) < 1e-4
           && std::abs(p.sy - 1) < 1e-4 && std::abs(p.skewX) < 1e-4;
  }


  IconPose icm::poseAt(const IconMotionPart& part, bool hold, int index, double elapsed) {
    const double local = elapsed - part.delayMs - double(part.staggerMs) * index;
    if (hold) {
      const double u = ease(part.easing,
                            part.durationMs > 0 ? local / part.durationMs : 1.0);
      return lerpPose(IconPose{}, part.to, u);
    }
    if (part.keys.isEmpty()) return IconPose{};
    // animation-fill-mode: both.
    if (local <= 0) return part.keys.first().pose;
    const double pct = part.durationMs > 0 ? 100.0 * local / part.durationMs : 100.0;
    if (pct >= part.keys.last().at) return part.keys.last().pose;
    for (int i = 1; i < part.keys.size(); ++i) {
      const IconMotionKey& b = part.keys.at(i);
      if (pct > b.at) continue;
      const IconMotionKey& a = part.keys.at(i - 1);
      const double span = b.at - a.at;
      // The easing runs between each PAIR of keyframes, as CSS applies it.
      const double u = span > 0 ? ease(part.easing, (pct - a.at) / span) : 1.0;
      return lerpPose(a.pose, b.pose, u);
    }
    return part.keys.last().pose;
  }


  // transform-origin wraps the list; the order inside is CSS's: translate, then rotate / scale / skew.
  QString icm::transformAttr(const IconPose& p, const QPointF& origin) {
    QString t;
    t += QStringLiteral("translate(%1 %2)").arg(origin.x()).arg(origin.y());
    if (std::abs(p.tx) > 1e-4 || std::abs(p.ty) > 1e-4)
      t += QStringLiteral(" translate(%1 %2)").arg(p.tx).arg(p.ty);
    if (std::abs(p.rotate) > 1e-4) t += QStringLiteral(" rotate(%1)").arg(p.rotate);
    if (std::abs(p.sx - 1) > 1e-4 || std::abs(p.sy - 1) > 1e-4)
      t += QStringLiteral(" scale(%1 %2)").arg(p.sx).arg(p.sy);
    if (std::abs(p.skewX) > 1e-4) t += QStringLiteral(" skewX(%1)").arg(p.skewX);
    t += QStringLiteral(" translate(%1 %2)").arg(-origin.x()).arg(-origin.y());
    return t;
  }


  namespace {
    // A hook's box in the line art (destiny's emblems sit on its 24 grid), measured once by Qt's renderer.
    QRectF hookBox(const QString& glyph, const QString& hook) {
      static QHash<QString, QRectF> cache;
      const QString key = glyph + QLatin1Char('|') + hook;
      if (const auto it = cache.constFind(key); it != cache.constEnd()) return *it;
      QString art = lineArtMarkup(glyph);
      const QVector<icm::Tag> tags = icm::scanTags(art);
      QStringList ids;
      for (int i = int(tags.size()) - 1; i >= 0; --i)
        if (icm::hasHook(tags.at(i), hook)) art.insert(tags.at(i).insertAt, QStringLiteral(" id=\"hk%1\"").arg(i)), ids << QStringLiteral("hk%1").arg(i);
      QSvgRenderer r(iconSvgDocument(art, Qt::black).toUtf8());
      QRectF box;
      for (const QString& id : ids) box = box.united(r.boundsOnElement(id));
      return cache.insert(key, box).value();
    }

    enum class ForgeWay { RIGHT, LEFT, DOWN };
    // Which way a forged part runs: from where the line-art's stroke starts (icons.json), as tiles.css picks
    // ds-forge / ds-forge-back / ds-forge-down per part; `index` counts the hook's parts in markup order.
    ForgeWay forgeWay(const QString& glyph, const QString& hook, int index) {
      static const QSet<QString> back{"undo/ic-shaft", "image/ic-ridge", "compare/ic-stroke", "file-text/ic-textline", "function/ic-curve"};
      if (back.contains(glyph + '/' + hook) || (glyph == QLatin1String("x") && index == 0)) return ForgeWay::LEFT;
      if ((glyph == QLatin1String("plus") || glyph == QLatin1String("plus-circle")) && hook == QLatin1String("ic-stroke") && index == 0)
        return ForgeWay::DOWN;
      return ForgeWay::RIGHT;
    }

    // Browser destiny/tiles.css ds-forge* / ds-forge-pop / ds-rub: a draw-on part of a filled emblem is wiped into view
    // along its run instead (a dash draws nothing on a fill), the undo/redo head pops, the eraser's rule rubs.
    QString forgeAttrs(const QString& glyph, const IconMotionPart& part, double u, int n, int index, QString& defs) {
      if (u >= 1.0) return {};
      const QRectF b = hookBox(glyph, part.hook);
      if (b.width() <= 0 && b.height() <= 0) return {};
      const bool arrow = glyph == QLatin1String("undo") || glyph == QLatin1String("redo");
      if (arrow && part.hook == QLatin1String("ic-head")) {   // 0% scale .3 unseen, 70% scale 1.15 whole, 100% scale 1
        const double k = u < 0.7 ? icm::ease(part.easing, u / 0.7) : icm::ease(part.easing, (u - 0.7) / 0.3);
        const double sc = u < 0.7 ? 0.3 + 0.85 * k : 1.15 - 0.15 * k, op = u < 0.7 ? k : 1.0;
        const QPointF c = b.center();
        return QStringLiteral(" opacity=\"%1\" transform=\"translate(%2 %3) scale(%4) translate(%5 %6)\"")
            .arg(op).arg(c.x()).arg(c.y()).arg(sc).arg(-c.x()).arg(-c.y());
      }
      const double padX = std::max(2.5, b.width() * 0.2), x0 = b.left() - padX, x1 = b.right() + padX, w = x1 - x0;
      double from = x0, to = x1, top = -4, bottom = 28;
      if (glyph == QLatin1String("eraser") && part.hook == QLatin1String("ic-baseline")) {
        if (u <= 0.0) return {};
        from = x0 + w * icm::ease(part.easing, u < 0.5 ? u / 0.5 : (1.0 - u) / 0.5);   // rubbed out from the left, then back
      } else {
        const double f = icm::ease(part.easing, u);
        const ForgeWay way = forgeWay(glyph, part.hook, index);
        const double padY = std::max(2.5, b.height() * 0.2);
        if (way == ForgeWay::LEFT) from = x1 - w * f;
        else if (way == ForgeWay::DOWN) top = b.top() - padY, bottom = top + (b.height() + 2 * padY) * f;
        else to = x0 + w * f;
      }
      // A mask, not a clip-path: QSvgRenderer ignores clip-path.
      defs += QStringLiteral("<mask id=\"dsf%1\"><rect x=\"%2\" y=\"%4\" width=\"%3\" height=\"%5\" fill=\"#ffffff\"/></mask>")
                  .arg(n).arg(from).arg(std::max(0.0, to - from)).arg(top).arg(std::max(0.0, bottom - top));
      return QStringLiteral(" mask=\"url(#dsf%1)\"").arg(n);
    }
  }  // namespace

  // Pure — what the headless test drives.
  QString iconMotionMarkup(const QString& glyph, const IconMotionSpec& spec,
                           const QVector<IconMotionPart>& parts, double elapsed) {
    const QString base = iconMarkup(glyph);
    if (base.isEmpty() || parts.isEmpty()) return base;
    const QVector<icm::Tag>& tags = icm::tagsOf(glyph);

    QString out = base;
    // Edits are applied from the END so the earlier insertion points stay valid.
    struct Edit { int at; QString attrs; };
    QVector<Edit> edits;
    QString wrap, defs;
    const bool forging = support::skinTraits().hasForgedDrawOn && !spec.hold;

    for (const IconMotionPart& part : parts) {
      if (part.hook.isEmpty()) {
        const IconPose p = icm::poseAt(part, spec.hold, 0, elapsed);
        if (!icm::isIdentity(p)) wrap = icm::transformAttr(p, part.origin);
        continue;
      }
      int index = 0;
      for (const icm::Tag& t : tags) {
        if (!icm::hasHook(t, part.hook)) continue;
        if (forging && part.dashArray > 0) {
          const double local = elapsed - part.delayMs - double(part.staggerMs) * index;
          const double u = part.durationMs > 0 ? std::clamp(local / part.durationMs, 0.0, 1.0) : 1.0;
          if (const QString f = forgeAttrs(glyph, part, u, int(edits.size()), index, defs); !f.isEmpty()) edits.push_back({t.insertAt, f});
          ++index;
          continue;
        }
        const IconPose p = icm::poseAt(part, spec.hold, index, elapsed);
        QString attrs;
        // A landed draw-on mark carries no dash attributes: the rest pose is byte-for-byte the canon.
        if (part.dashArray > 0 && p.hasDashOffset && std::abs(p.dashOffset) > 1e-3)
          attrs += QStringLiteral(" stroke-dasharray=\"%1\" stroke-dashoffset=\"%2\"")
                       .arg(part.dashArray)
                       .arg(p.dashOffset);
        // A landed fade is the canon too: a part hidden at rest inherits its 0 from the glyph's <g>.
        const double end = part.delayMs + double(part.staggerMs) * index + part.durationMs;
        if (p.hasOpacity && (spec.hold || elapsed < end))
          attrs += QStringLiteral(" stroke-opacity=\"%1\"").arg(std::clamp(p.opacity, 0.0, 1.0));
        if (!icm::isIdentity(p)) {
          const QPointF origin = part.originSelf ? icm::selfCentre(t) : part.origin;
          attrs += QStringLiteral(" transform=\"%1\"").arg(icm::transformAttr(p, origin));
        }
        if (!attrs.isEmpty()) edits.push_back({t.insertAt, attrs});
        ++index;
      }
    }
    std::sort(edits.begin(), edits.end(),
              [](const Edit& a, const Edit& b) { return a.at > b.at; });
    for (const Edit& e : edits) out.insert(e.at, e.attrs);
    // A skin's whole document takes the <g> inside its root: an <svg> nested in a <g> draws nothing in Qt's renderer.
    const int open = out.startsWith(QLatin1String("<svg")) ? out.indexOf(QLatin1Char('>')) + 1 : 0;
    if (!defs.isEmpty()) out.insert(open, QStringLiteral("<defs>") + defs + QStringLiteral("</defs>"));
    if (wrap.isEmpty()) return out;
    const int close = open > 0 ? out.lastIndexOf(QLatin1String("</svg>")) : out.size();
    if (open > 0 && close < open) return out;
    // The pose is in the line art's 24 units: a 16-unit pixel sheet is posed through that scale and back.
    static const QRegularExpression VIEW(QStringLiteral(R"re(viewBox="0 0 ([\d.]+) )re"));
    const QRegularExpressionMatch box = open > 0 ? VIEW.match(out.left(open)) : QRegularExpressionMatch();
    const double k = box.hasMatch() ? box.captured(1).toDouble() / 24.0 : 1.0;
    if (k > 0 && std::abs(k - 1) > 1e-6) wrap = QStringLiteral("scale(%1) %2 scale(%3)").arg(k).arg(wrap).arg(1 / k);
    return out.left(open) + QStringLiteral("<g transform=\"%1\">").arg(wrap) + out.mid(open, close - open) + QStringLiteral("</g>") +
           out.mid(close);
  }


  QString iconMotionMarkup(const QString& glyph, const IconMotionSpec& spec, double elapsed) {
    return iconMotionMarkup(glyph, spec, spec.parts, elapsed);
  }


  const IconMotionSpec* iconMotionFor(const QString& glyph) {
    const auto it = icm::table().constFind(glyph);
    return it == icm::table().constEnd() ? nullptr : &it.value();
  }
}  // namespace stencil::gui
