#include "../modalChrome.hpp"
#include "../../skin/SkinLookStrategy.hpp"
#include "../../icon/iconSet.hpp"

#include <QAbstractButton>
#include <QEvent>

namespace stencil::gui {

  namespace {
    // A CTA's glyph wears its own label's ink: the skin sheet's `color` lands in the button's ButtonText at polish, and
    // a light accent turns that near-black (theme.hpp onAccentInk) where a white glyph beside it read as a mismatch
    // (user report). A neon skin keeps its tile's light, as the browser's .ic takes --rw-c.
    class CtaGlyph : public QObject {
     public:
      explicit CtaGlyph(QAbstractButton* btn) : QObject(btn), btn(btn) {
        setObjectName(QStringLiteral("ctaGlyph"));
        btn->installEventFilter(this);
      }

      void set(const QString& name, int px, const char* tokenName) {
        icon = name;
        size = px;
        token = tokenName;
        inked = QColor();
        reink();
      }

     protected:
      bool eventFilter(QObject* watched, QEvent* e) override {
        const QEvent::Type t = e->type();
        // The sheet's `color` reaches the palette as a PaletteChange, after Polish; each re-inks the glyph.
        if (watched == btn && (t == QEvent::Polish || t == QEvent::PaletteChange || t == QEvent::StyleChange)) reink();
        return QObject::eventFilter(watched, e);
      }

     private:
      QColor ink() const {
        if (support::skinTraits().hasNeonGlyphs) return modalCtaInk(token);
        return btn->palette().color(QPalette::Active, QPalette::ButtonText);
      }

      void reink() {
        const QColor c = ink();
        if (c == inked) return;   // setIcon relayouts: only when the ink really moved
        inked = c;
        btn->setIcon(labelIcon(icon, c, size));
      }

      QAbstractButton* btn;
      QString icon;
      int size = 15;
      const char* token = nullptr;
      QColor inked;
    };
  }

  void setCtaIcon(QAbstractButton* btn, const QString& iconName, int size, const char* token) {
    if (!btn) return;
    // By name, not findChild<CtaGlyph*>: the class carries no Q_OBJECT for qobject_cast.
    auto* g = static_cast<CtaGlyph*>(btn->findChild<QObject*>(QStringLiteral("ctaGlyph"), Qt::FindDirectChildrenOnly));
    if (iconName.isEmpty()) {
      delete g;
      btn->setIcon(QIcon());
      return;
    }
    if (!g) g = new CtaGlyph(btn);
    g->set(iconName, size, token);
  }
}  // namespace stencil::gui
