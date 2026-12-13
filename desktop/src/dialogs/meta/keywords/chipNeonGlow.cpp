#include "chipNeon.hpp"

#include "../../../support/motionPrefs.hpp"
#include "../../../support/retrowave/glow.hpp"

#include <QEvent>
#include <QGraphicsOpacityEffect>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QPointer>
#include <QVariantAnimation>
#include <QWidget>
#include <utility>

namespace stencil::gui {

  namespace {
    // The word's text-shadow (8px): its glyphs in the neon, blurred, the size of the label (.kw-chip-name clips it).
    QPixmap textGlow(const QLabel* label, const QColor& neon) {
      const QRect in = label->contentsRect();
      const auto ink = [label, in](QPainter& p, const QColor& c) {
        p.setFont(label->font());
        p.setPen(c);
        p.drawText(in, static_cast<int>(label->alignment()), label->text());
      };
      const size_t key = qHashMulti(3, label->text(), label->font(), int(label->alignment()), in.x(), in.y(), in.width(), in.height());
      return support::rwInkGlow(key, label->size(), 0, label->devicePixelRatioF(), {{8, neon}}, ink, /*extend=*/false);   // clear past the label
    }

    // The light round one chip, over the row in its host; it also lays the word's glow under the word's own paint.
    class ChipNeonGlow : public QWidget {
     public:
      ChipNeonGlow(QWidget* host, QWidget* chip, QGraphicsOpacityEffect* veil, bool in)
          : QWidget(host), chip(chip), veil(veil), label(chip->findChild<QLabel*>()), in(in),
            neon(chipNeonColor(chip->palette().color(QPalette::Highlight))) {
        setObjectName(QStringLiteral("chipNeonGlow"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        if (label) {
          glowText = textGlow(label, neon);
          label->installEventFilter(this);
        }
        setT(0.0);
        raise();
        show();
      }

      void setT(double t) {
        frame = chipNeonAt(in, t);
        if (veil) veil->setOpacity(frame.opacity);
        if (chip) setGeometry(chip->geometry().adjusted(-CHIP_NEON_REACH, -CHIP_NEON_REACH, CHIP_NEON_REACH, CHIP_NEON_REACH));
        if (label) label->update();
        update();
      }

      void finish() {
        if (label) {
          label->removeEventFilter(this);
          label->update();
        }
        hide();
      }

     protected:
      bool eventFilter(QObject* o, QEvent* e) override {
        if (o == label.data() && e->type() == QEvent::Paint && frame.glow > 0 && !glowText.isNull()) {
          QPainter p(label.data());
          p.setOpacity(frame.glow);
          p.drawPixmap(QPointF(0, 0), glowText);
        }
        return false;
      }

      // The halo at full strength is drawn once per chip size it is lit at; a frame lays it at its glow, the rim on top.
      void paintEvent(QPaintEvent*) override {
        if (!chip) return;
        const QRectF box = QRectF(chip->geometry()).translated(-QPointF(pos()));
        const bool lit = frame.glow > 0 && frame.opacity > 0;   // a leave's dark tail shrinks the chip every frame
        if (lit && (halo.isNull() || haloSize != chip->size())) {
          const qreal dpr = devicePixelRatioF();
          halo = QImage((QSizeF(size()) * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
          halo.setDevicePixelRatio(dpr);
          halo.fill(Qt::transparent);
          QPainter hp(&halo);
          paintChipNeonHalo(hp, box, neon, ChipNeonFrame{1.0, 1.0, 0.0});
          haloSize = chip->size();
        }
        QPainter p(this);
        if (lit) {
          p.setOpacity(frame.glow * frame.opacity);
          p.drawImage(QPointF(0, 0), halo);
          p.setOpacity(1.0);
        }
        paintChipNeonHalo(p, box, neon, ChipNeonFrame{frame.opacity, 0.0, frame.rim});
      }

     private:
      QPointer<QWidget> chip;
      QPointer<QGraphicsOpacityEffect> veil;
      QPointer<QLabel> label;
      bool in;
      QColor neon;
      QPixmap glowText;
      QImage halo;
      QSize haloSize;
      ChipNeonFrame frame;
    };
  }  // namespace

  bool playChipNeon(QWidget* host, QWidget* chip, QGraphicsOpacityEffect* veil, bool in, int ms,
                    std::function<void()> done) {
    if (!host || !chip || !veil) return false;
    auto* glow = new ChipNeonGlow(host, chip, veil, in);
    auto* anim = new QVariantAnimation(glow);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    QObject::connect(anim, &QVariantAnimation::valueChanged, glow, [glow](const QVariant& v) { glow->setT(v.toDouble()); });
    QObject::connect(anim, &QVariantAnimation::finished, glow, [glow, done = std::move(done)] {
      glow->setT(1.0);
      glow->finish();
      if (done) done();
      glow->deleteLater();
    });
    support::startTuned(anim, ms, QAbstractAnimation::DeleteWhenStopped);
    return true;
  }

}  // namespace stencil::gui
