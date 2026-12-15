#include "frames.hpp"
#include "icons.hpp"
#include "sheet.hpp"
#include "config.hpp"
#include "faces.hpp"
#include "glow.hpp"
#include "ground.hpp"
#include "tokens.hpp"
#include "../skin/framedLook.hpp"
#include "../skin/skinAppliers.hpp"
#include "../skinPrefs.hpp"
#include "../icon/iconMotion.hpp"
#include "../icon/iconSet.hpp"

#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QSvgRenderer>

#include <algorithm>
#include <cmath>
#include <tuple>

namespace stencil::support {

  namespace {
    class RetrowaveLookStrategy final : public DefaultLookStrategy {
     public:
      const SkinTraits& traits() const override { return RETROWAVE_TRAITS; }
      std::optional<stencil::gui::Palette> palette(bool dark) const override { return retrowavePalette(dark); }
      QColor token(const char* css, bool dark) const override { return retrowaveToken(css, dark); }
      QString iconSvg(const QString& name) const override { return retrowaveIconMarkup(name, skinDark(), retrowaveTokensNow().inkLine); }
      QString stylesheet(bool dark, const QString& accentKey) const override { return buildRetrowaveStylesheet(dark, accentKey); }
      // glow.css .is-danger:hover: the row's ink and neon glyph at rest; hovered, an 18% --danger wash in its rule, #ffd6e0.
      DangerRowLook dangerRowLook() const override {
        const RetrowaveTokens& t = retrowaveTokensNow();
        const QColor d = t.danger;
        return {QStringLiteral("\nQMenu::item:default{color:%1;}\nQMenu::item:default:selected,QMenu[accentRows=\"true\"]::item:default:selected"
                               "{color:#ffd6e0;background:rgba(%2,%3,%4,0.18);border:1px solid %5;}")
                    .arg(t.ink.name()).arg(d.red()).arg(d.green()).arg(d.blue()).arg(d.name()),
                t.a, d, {}, false};
      }
      // A row's menu trigger and the current dock are neon tiles, lit by the light as every button (tiles.css).
      std::optional<QString> chatSheet(ChatSheet which, const stencil::gui::Palette&) const override {
        if (which == ChatSheet::ROW_MENU_BUTTON || which == ChatSheet::PLACEMENT_ACTIVE) return QString();
        return std::nullopt;
      }
      std::optional<LogoArt> logoArt(const QColor& accent, bool) const override { return LogoArt{retrowaveLogoSvg(accent), accent}; }
      // tokens.css --dust-accent / --dust-accent-alt: the deeper and the paler shade.
      std::pair<QColor, QColor> particleStops(const QColor& accent, const stencil::gui::Palette&, bool dark) const override {
        const RetrowaveTokens t = retrowaveTokens(accent, dark);
        return {t.b, t.d};
      }
      QColor chatHeaderGlyph(const stencil::gui::Palette& pal) const override { return pal.textMain; }   // its .chat-hbtn in the words' ink
      // resize.css: a grip rests in --border-main and lights in --accent.
      GripInk gripInk(const stencil::gui::Palette& pal, bool dark) const override { return {retrowaveTokensNow(dark).edge, pal.accent}; }
      // tiles.css: a control's glyph is lit in its neon.
      QColor iconInk(const stencil::gui::Palette&, bool dark) const override { return retrowaveTokensNow(dark).a; }
      TabLook tabLook() const override { return TabLook::NEON; }
      // backdrop.css .hints-btn: a lit pill, its "?" in the neon.
      QString statusHintSheet() const override {
        const RetrowaveTokens& t = retrowaveTokensNow();
        return QStringLiteral("QLabel#statusHint{color:%1;font-size:11px;font-weight:600;border:1px solid %2;border-radius:9px;"
                              "background:transparent;}").arg(t.a.name(), rwAlpha(t.a, 0.6).name(QColor::HexArgb));
      }
      // windows.css .tooltip: the panel in a lit neon tube (paintTipLight).
      void restyleTip(TipFrame& l, bool dark) const override {
        const RetrowaveTokens& t = retrowaveTokensNow(dark);
        const RwFace f = rwFace(WidgetKind::WINDOW, RwState(), t);
        l.box = t.panel;
        l.edgePx = 1.5;
        l.radius = f.radius;
        l.shadowBlur = 0;
        for (const RwShadow& s : f.outer) l.glowRoom = std::max(l.glowRoom, int(std::ceil(s.blur)));
      }
      void paintTipLight(QPainter& p, const QRect& box, bool over) const override {
        const RwFace f = rwFace(WidgetKind::WINDOW, RwState(), retrowaveTokensNow());
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        if (over) rwStrokeTube(p, box, f);
        else paintShadows(p, box, f.radius, f.outer);
        p.restore();
      }
      // Tubes: the edge colour ringed in the neon, all neon under the pointer, over the deep track.
      ThumbInk thumbInk() const override {
        const RetrowaveTokens& t = retrowaveTokensNow();
        return {t.edge, t.a, t.deep, t.a};
      }
      // backdrop.css: the bulb's tube burns yellow.
      QPixmap hintBulb(qreal dpr) const override {
        return stencil::gui::themedIcon("lightbulb", QColor(0xff, 0xd9, 0x3d), 14).pixmap(QSize(14, 14), dpr);
      }
      QColor chipNeon(const QColor& accent, bool dark) const override { return retrowaveTokens(accent, dark).a; }
      // tiles.css + glow.css .idle-create-btn: a tile in its 1.5px tube, glyph and words lit in the neon; hot, the tube
      // burns (a 1px ring, 12px and 30px of light, a deeper inner haze) over a face tinted 18% with it.
      std::optional<IdleFace> idleFace(bool hot, int iconPx, qreal dpr, double glyphMs) const override {
        const RetrowaveTokens& t = retrowaveTokensNow();
        const double k = t.glowBase;
        IdleFace face{hot ? rwMix(t.a, 0.18, t.tile) : t.tile, t.a, t.a, 8, idleGlyph(t.a, iconPx, dpr, glyphMs), {}, {}, 1.5};
        const QVector<RwShadow> light = hot ? QVector<RwShadow>{{12 * k, t.a}, {30 * k, rwAlpha(t.a, 0.5)}, {12, rwAlpha(t.a, 0.35), true}}
                                            : QVector<RwShadow>{{8 * k, rwAlpha(t.a, 0.75)}, {9 * k, rwAlpha(t.a, 0.3), true}};
        face.light = [light, hot, a = t.a](QPainter& p, const QRectF& box) {
          paintShadows(p, box.toAlignedRect(), 8, light);
          if (!hot) return;
          p.setRenderHint(QPainter::Antialiasing);
          p.setPen(QPen(a, 1));
          p.setBrush(Qt::NoBrush);
          p.drawRoundedRect(box.adjusted(-0.5, -0.5, 0.5, 0.5), 8.5, 8.5);   // 0 0 0 1px: the ring outside the tube
        };
        face.wordsGlow = [glow = rwAlpha(t.a, 0.65), k, dpr](QPainter& p, const QRectF& words, const QString& label, const QFont& font) {
          const int pad = rwReach(6 * k);
          const QSize size = words.size().toSize();
          const QPixmap halo = rwInkGlow(qHashMulti(size_t(0), label, font.pixelSize(), font.family()), size, pad, dpr, {{6 * k, glow}},
                                         [&](QPainter& q, const QColor& c) {
                                           q.setFont(font);
                                           q.setPen(c);
                                           q.drawText(QRectF(QPointF(pad, pad), QSizeF(size)), Qt::AlignCenter, label);
                                         }, false);
          p.drawPixmap(words.topLeft() - QPointF(pad, pad), halo);
        };
        return face;
      }

     private:
      // The neon `image` glyph (icons.cpp) in the accent, posed `glyphMs` into its hover motion (< 0 its rest).
      static QImage idleGlyph(const QColor& ink, int iconPx, qreal dpr, double glyphMs) {
        if (iconPx <= 0) return QImage();
        const QString name = QStringLiteral("image");
        const stencil::gui::IconMotionSpec* spec = glyphMs >= 0 ? stencil::gui::iconMotionFor(name) : nullptr;
        static QImage rest;   // the card repaints under the moving scene every frame: its resting glyph is drawn once
        static std::tuple<QRgb, int, qreal> restKey;
        const std::tuple<QRgb, int, qreal> key{ink.rgba(), iconPx, dpr};
        if (!spec && !rest.isNull() && restKey == key) return rest;
        const QString inner = spec ? stencil::gui::iconMotionMarkup(name, *spec, glyphMs) : stencil::gui::iconMarkup(name);
        QImage glyph(QSize(iconPx, iconPx) * dpr, QImage::Format_ARGB32_Premultiplied);
        glyph.fill(Qt::transparent);
        QPainter p(&glyph);
        p.setRenderHint(QPainter::Antialiasing);
        QSvgRenderer(stencil::gui::iconSvgDocument(inner, ink).toUtf8()).render(&p, QRectF(glyph.rect()));
        p.end();
        glyph.setDevicePixelRatio(dpr);
        if (!spec) rest = glyph, restKey = key;
        return glyph;
      }
    };

    const SkinLookStrategy& retrowaveLook() {
      static const RetrowaveLookStrategy look;
      return look;
    }
  }  // namespace

  RetrowaveFrames* retrowaveFrames() { return skinFrames<RetrowaveFrames>().data(); }

  void applyRetrowaveLook(bool isOn) { applyFramedLook<RetrowaveFrames>(&retrowaveLook(), isOn); }

}  // namespace stencil::support
