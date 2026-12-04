#include "map.hpp"
#include "frames.hpp"
#include "icons.hpp"
#include "sheet.hpp"
#include "inks.hpp"
#include "../skin/framedLook.hpp"
#include "../skin/skinAppliers.hpp"
#include "../skinPrefs.hpp"

#include <QAbstractButton>
#include <QPainter>
#include <QStyle>

namespace stencil::support {

  namespace {
    class ViceLookStrategy final : public DefaultLookStrategy {
     public:
      const SkinTraits& traits() const override { return VICE_TRAITS; }
      std::optional<stencil::gui::Palette> palette(bool dark) const override { return vicePalette(dark); }
      QColor token(const char* css, bool dark) const override { return viceToken(css, dark); }
      QString iconSvg(const QString& name) const override { return viceIconSvg(name); }
      QImage iconImage(const QString& name, bool, int scale) const override { return viceIconImage(name, scale); }
      QString stylesheet(bool dark, const QString& accentKey) const override { return buildViceStylesheet(dark, accentKey); }
      // logo.js: the S and the rim in the accent, the rest the mark's own.
      std::optional<LogoArt> logoArt(const QColor& accent, bool) const override { return LogoArt{viceLogoSvg(accent), QColor()}; }
      // tokens.css --dust-accent / --dust-accent-alt: the pink and the sky.
      std::pair<QColor, QColor> particleStops(const QColor& accent, const stencil::gui::Palette&, bool dark) const override {
        const ViceTokens t = viceTokens(accent, dark);
        return {t.pink, t.sky};
      }
      // tokens.css --border-main transparent: a resizer's bar unseen at rest, the pink lit (coord/panel.css :hover::before).
      GripInk gripInk(const stencil::gui::Palette&, bool) const override {
        QColor rest = viceTokensNow().pink;
        rest.setAlpha(0);
        return {rest, viceTokensNow().pink};
      }
      QColor iconInk(const stencil::gui::Palette&, bool) const override { return viceTokensNow().ink; }
      bool addIconStates(QIcon* icon, const QString& name, int size, qreal dpr, int gap) const override {
        return addViceIconStates(icon, name, size, dpr, gap);
      }
      QString iconKey() const override { return viceTokensNow().pink.name(); }   // the chosen sheen's third stop
      // A chosen tile Qt does not see checked draws its glyph's On pixmap.
      bool drawItemPixmap(QPainter* p, const QRect& r, int align, const QPixmap& pm) const override {
        auto* b = dynamic_cast<QAbstractButton*>(p->device());
        if (!b || !isViceChosenUnchecked(b) || b->icon().isNull()) return false;
        const QPixmap on = b->icon().pixmap(pm.deviceIndependentSize().toSize(), pm.devicePixelRatio(), QIcon::Normal, QIcon::On);
        if (on.isNull()) return false;
        p->drawPixmap(QStyle::alignedRect(Qt::LeftToRight, Qt::Alignment(align), on.deviceIndependentSize().toSize(), r), on);
        return true;
      }
    };

    const SkinLookStrategy& viceLook() {
      static const ViceLookStrategy look;
      return look;
    }
  }  // namespace

  ViceFrames* viceFrames() { return skinFrames<ViceFrames>().data(); }

  void applyViceLook(bool isOn) { applyFramedLook<ViceFrames>(&viceLook(), isOn); }

}  // namespace stencil::support
