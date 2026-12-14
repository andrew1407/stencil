#include "MainWindow.hpp"
#include "ThemePainter.hpp"
#include "ShortcutsDialog.hpp"
#include "../../support/motion/HoverSlide.hpp"
#include "../../support/uiTimings.hpp"
#include "iconSet.hpp"
#include "../../support/motionPrefs.hpp"
#include "../../support/skinPrefs.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "../../support/skin/skinDefaults.hpp"
#include "../../support/swatch/accent.hpp"
#include "theme.hpp"

#include <QPushButton>
#include <QVBoxLayout>
#include <QStyle>
#include <QPainter>

// The logo's accent-preset popover and its hover preview.

namespace stencil::gui {

  namespace {
    // A FIRST-CLASS popover dialog (not a QMenu), so the popover system's Alt-peek/glide/linger rules apply. Presets from theme.cpp accentPresets.
    // The Settings dropdown's swatch recipe; the CURRENT accent's ✓ is baked into its chip in the chip's OWN ink (browser accent/picker.js).
    QIcon accentSwatchIcon(const QColor& c, bool current, bool lit = false) {
      const bool isPixel = support::skinTraits().hasPixelSwatch;
      if (!isPixel) {
        return support::accentSwatchIcon(c, [c, current](QPainter& p) {
          if (!current) return;
          p.setBrush(Qt::NoBrush);
          const QPointF pts[3] = {{4.4, 8.3}, {6.9, 10.7}, {11.4, 5.3}};
          p.setPen(QPen(onAccentInk(c), 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
          p.drawPolyline(pts, 3);
        }, lit);
      }
      const qreal dpr = 2.0;   // the pixel ✓ needs the room
      QPixmap pm(QSize(16, 16) * dpr);
      pm.setDevicePixelRatio(dpr);
      pm.fill(Qt::transparent);
      QPainter p(&pm);
      p.setPen(QPen(QColor(Qt::black), 1));
      p.setBrush(c);
      p.drawRect(1, 1, 13, 13);
      if (current) {
        // The isPixel's own green ✓ art, never the chip's ink (browser: icon('check') under webcore).
        const QPixmap tick = themedIcon("check", QColor(), 11, dpr).pixmap(QSize(11, 11), dpr);
        p.drawPixmap(QRectF(2.5, 2.5, 11, 11), tick, QRectF(tick.rect()));
      }
      p.end();
      return QIcon(pm);
    }

    // One lit row (browser .logo-accent-menu): the pointer's, else the current preset's.
    void relightAccentRows(QWidget* pop, const QWidget* hovered) {
      for (QPushButton* r : pop->findChildren<QPushButton*>()) {
        const bool lit = hovered ? r == hovered : r->property("currentAccent").toBool();
        // feelstencil shows no chip: its lit row is a tile of its own colour (support/swatch/tileRows.hpp).
        r->setIconSize(support::swatchesHidden() ? QSize(0, 16) : QSize(16, 16));
        if (r->property("lit").toBool() == lit) continue;
        r->setProperty("lit", lit);
        if (support::skinTraits().hasShiningSwatch)   // the lit row's chip in its shining rim (support/swatch/accent.hpp)
          r->setIcon(accentSwatchIcon(QColor(accentPrimary(r->property("accentKey").toString())),
                                      r->property("currentAccent").toBool(), lit));
        r->style()->unpolish(r);
        r->style()->polish(r);
      }
    }
  }  // namespace

  // Move the ✓ in an OPEN popover to the accent settings now hold (browser toolbar.js onAccentMoved twin). Touches only the row icons.
  void ThemePainter::remarkAccentPopover() {
    // The popover being exec'd may sit under the overlay layer, so it is not looked up by parent.
    QDialog* pop = hooks.popover->openDialog();
    if (!pop || pop->objectName() != QLatin1String("accentPopover")) return;
    for (QPushButton* r : pop->findChildren<QPushButton*>()) {
      const QString rowKey = r->property("accentKey").toString();
      if (rowKey.isEmpty()) continue;
      const bool now = rowKey == hooks.settings->accentColor;   // a custom #… accent marks nothing
      if (r->property("currentAccent").toBool() == now) continue;
      r->setIcon(accentSwatchIcon(QColor(accentPrimary(rowKey)), now, r->property("lit").toBool()));
      r->setProperty("currentAccent", now);
      r->style()->unpolish(r);   // qss/app/modals.qss washes the current row by this property
      r->style()->polish(r);
    }
    QPushButton* hovered = nullptr;
    for (QPushButton* r : pop->findChildren<QPushButton*>()) if (r->underMouse()) hovered = r;
    relightAccentRows(pop, hovered);
  }

  void ThemePainter::previewAccent(const QString& key) {
    if (!accentPreviewActive) { accentPreviewSaved = hooks.settings->accentColor; accentPreviewActive = true; }
    if (key == hooks.settings->accentColor) return;
    hooks.settings->accentColor = key;
    hooks.applyTheme(false);   // floods the palette out of the logo, exactly as a real change does
  }

  void ThemePainter::cycleAccentPreset() {
    const auto& presets = accentPresets();
    if (presets.empty()) return;
    int idx = -1;
    for (size_t i = 0; i < presets.size(); ++i)
      if (presets[i].key == hooks.settings->accentColor) { idx = static_cast<int>(i); break; }
    // A custom colour resets to the default, the skin's under one (browser ui/logo/accent.js).
    commitAccent(idx < 0 ? support::skinDefaults().accent : presets[(idx + 1) % presets.size()].key);
  }

  void ThemePainter::commitAccent(const QString& key) {
    accentPreviewActive = false;   // a pick commits; no close or leave may revert it
    auto next = *hooks.settings;
    next.accentColor = key;
    hooks.applySettings(next, true);   // the click-cycle's apply + persist path; re-marks the ✓ via applyTheme
  }

  void ThemePainter::endAccentPreview() {
    if (!accentPreviewActive) return;
    accentPreviewActive = false;
    if (hooks.settings->accentColor == accentPreviewSaved) return;
    hooks.settings->accentColor = accentPreviewSaved;
    hooks.applyTheme(false);   // …and floods back to the committed accent on leave
  }

  namespace {
    // A hop between rows is not a leave; the preview waits for the pointer to settle so the accent flood fires once. Browser twin: accent/picker.js.
    class AccentHoverFilter : public QObject {
     public:
      AccentHoverFilter(QObject* parent, QWidget* popover,
                        std::function<void(const QString&)> onEnter, std::function<void()> onLeave)
          : QObject(parent), popover(popover), enter(std::move(onEnter)), leave(std::move(onLeave)) {
        timer.setSingleShot(true);
        timer.setInterval(support::uiTimings().previewHoverMs);   // rested-intent delay
        QObject::connect(&timer, &QTimer::timeout, this, [this] { if (!pending.isEmpty()) enter(pending); });
      }

     protected:
      bool eventFilter(QObject* o, QEvent* e) override {
        if (e->type() == QEvent::Enter) {
          auto* w = qobject_cast<QWidget*>(o);
          const QString key = w ? w->property("accentKey").toString() : QString();
          if (key.isEmpty()) return QObject::eventFilter(o, e);
          if (support::hoverPreview()) { pending = key; timer.start(); }   // previews once rested, unless the setting is off
          relightAccentRows(popover, w);
        } else if (e->type() == QEvent::Leave && popover) {
          const QPoint p = popover->mapFromGlobal(QCursor::pos());
          if (!popover->rect().contains(p)) {   // truly left
            timer.stop();
            pending.clear();
            leave();
            relightAccentRows(popover, nullptr);
          }
        }
        return QObject::eventFilter(o, e);
      }
      QWidget* popover;
      std::function<void(const QString&)> enter;
      std::function<void()> leave;
      QTimer timer;
      QString pending;
    };
  }  // namespace

  void ThemePainter::openAccentPicker() {
    QDialog dlg(&w);
    dlg.setObjectName(QStringLiteral("accentPopover"));
    // The browser's .accent-dd-opt hover and selected rows; another skin lights its rows its own way, by [lit].
    dlg.setProperty("pickRows", support::skin() == support::Skin::DEFAULT);
    // Resting on a row previews it app-wide (no persist); leaving without a pick reverts.
    auto* hover = new AccentHoverFilter(&dlg, &dlg,
        [this](const QString& key) { previewAccent(key); }, [this] { endAccentPreview(); });
    dlg.installEventFilter(hover);
    auto* col = new QVBoxLayout(&dlg);
    const int inset = support::skinTraits().accentMenuInsetPx;
    col->setContentsMargins(inset, inset, inset, inset);
    col->setSpacing(1);
    // Rows are built once and RE-MARKED in place whenever the accent moves: picking must not rebuild or move the popover.
    for (const AccentPreset& a : accentPresets()) {
      const bool current = a.key == hooks.settings->accentColor;   // a custom #… accent marks nothing
      auto* row = new QPushButton(&dlg);
      row->setObjectName(QStringLiteral("accentRow-") + a.key);
      row->setFlat(true);
      row->setCursor(Qt::PointingHandCursor);
      row->setIconSize(QSize(16, 16));
      row->setIcon(accentSwatchIcon(QColor(a.hex), current));
      row->setText(a.label);
      row->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
      row->setProperty("accentKey", a.key);         // observable by the GUI test
      row->setProperty("currentAccent", current);
      row->installEventFilter(hover);   // Enter previews this preset (see AccentHoverFilter)
      // The browser row's `transform: translateX(2px)`; after the preview filter so the preview sees Enter first.
      installHoverSlide(row);
      QObject::connect(row, &QPushButton::clicked, &dlg, [this, key = a.key] {
        commitAccent(key);
        // A pick CLOSES the popover (hovering already previews live). Browser twin: the logo menu.
        hooks.popover->dismiss();
      });
      col->addWidget(row);
    }
    relightAccentRows(&dlg, nullptr);
    hooks.execMaybePopover(dlg, nullptr);
    endAccentPreview();   // closed while a row was still hovered → back to the committed accent
  }

}  // namespace stencil::gui
