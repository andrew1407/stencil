#include "frames.hpp"
#include "icons.hpp"
#include "sheet.hpp"
#include "config.hpp"
#include "../skin/SkinLookStrategy.hpp"
#include "../skin/skinAppliers.hpp"
#include "../skinPrefs.hpp"

#include <QApplication>
#include <QPointer>
#include <QWidget>

namespace stencil::support {

  namespace {
    class RetrowaveLookStrategy final : public DefaultLookStrategy {
     public:
      const SkinTraits& traits() const override { return RETROWAVE_TRAITS; }
      std::optional<stencil::gui::Palette> palette(bool dark) const override { return retrowavePalette(dark); }
      QColor token(const char* css, bool dark) const override { return retrowaveToken(css, dark); }
      QString iconSvg(const QString& name) const override { return retrowaveIconMarkup(name, skinDark(), retrowaveTokensNow().inkLine); }
      QString stylesheet(bool dark, const QString& accentKey) const override { return buildRetrowaveStylesheet(dark, accentKey); }
      std::optional<LogoArt> logoArt(const QColor& accent, bool) const override { return LogoArt{retrowaveLogoSvg(accent), accent}; }
      // tokens.css --dust-accent / --dust-accent-alt: the deeper and the paler shade.
      std::pair<QColor, QColor> particleStops(const QColor& accent, const stencil::gui::Palette&, bool dark) const override {
        const RetrowaveTokens t = retrowaveTokens(accent, dark);
        return {t.b, t.d};
      }
      GripInk gripInk(const stencil::gui::Palette&, bool dark) const override { return {retrowaveTokensNow(dark).edge, retrowaveTokensNow(dark).a}; }
      // tiles.css: a control's glyph is lit in its neon.
      QColor iconInk(const stencil::gui::Palette&, bool dark) const override { return retrowaveTokensNow(dark).a; }
    };

    const SkinLookStrategy& retrowaveLook() {
      static const RetrowaveLookStrategy look;
      return look;
    }

    QPointer<RetrowaveFrames>& frames() {
      static QPointer<RetrowaveFrames> f;
      return f;
    }
  }  // namespace

  RetrowaveFrames* retrowaveFrames() { return frames().data(); }

  // On, the look and the one paint filter (with its lamps) go in; off, both leave and every window repaints bare.
  void applyRetrowaveLook(bool isOn) {
    if (isOn) {
      installSkinLook(&retrowaveLook());
      if (!frames() && qApp) {
        frames() = new RetrowaveFrames(qApp);
        qApp->installEventFilter(frames());
      }
      return;
    }
    installSkinLook(nullptr);
    if (frames()) {
      qApp->removeEventFilter(frames());
      delete frames().data();
    }
    if (qApp)
      for (QWidget* top : QApplication::topLevelWidgets()) top->update();
  }

}  // namespace stencil::support
