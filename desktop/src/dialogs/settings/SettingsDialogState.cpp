#include "SettingsDialog.hpp"
#include <QCheckBox>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QResizeEvent>
#include <QTimer>

#include "colorSwatch.hpp"
#include "../../support/motionPrefs.hpp"
#include "../../support/console/consolePace.hpp"
#include "modalChrome.hpp"
#include "defaultVisuals.hpp"
#include "toolbarLayout.hpp"
#include "../../support/skin/skinDefaults.hpp"
#include <QHBoxLayout>
#include <QScrollArea>
#include <QScrollBar>
#include <vector>

namespace stencil::gui {

  namespace {
    constexpr int ROW_SIDE_PAD = 4;   // modalRow's side margin (browser .vs-row's 4px side padding)
  }  // namespace

  // The column grows with the window in proportion, 180 at the 560 it opens at (browser
  // --vs-ctrl-pct), so a widened window widens the controls rather than the gap before them.
  void SettingsDialog::resizeEvent(QResizeEvent* event) {
    QDialog::resizeEvent(event);
    const int want = qMax(CTRL_W, CTRL_W * width() / MODAL_WIDTH);
    if (want == ctrlW) return;
    ctrlW = want;
    for (QWidget* f : columnFields) {
      auto* well = qobject_cast<QPushButton*>(f);
      if (well && well->property("swatchColor").isValid())
        setColorSwatch(well, well->property("swatchColor").value<QColor>(), QSize(ctrlW, f->height()), true);
      else
        f->setFixedWidth(ctrlW);
    }
  }

  // Rows filter by their label (the browser matches the <label> text); a section
  // whose rows all hid hides too, and an emptied list shows the muted line.
  void SettingsDialog::applyFilter(const QString& query) {
    const QString q = query.trimmed().toLower();
    bool any = false;
    for (Group& g : groups) {
      bool groupAny = false;
      for (const auto& [label, w] : g.rows) {
        const bool match = q.isEmpty() || label.toLower().contains(q);
        w->setVisible(match);
        groupAny = groupAny || match;
      }
      g.title->setVisible(groupAny);
      any = any || groupAny;
    }
    empty->setVisible(!any);
  }

  void SettingsDialog::applyLive() {
    if (speedSettle) speedSettle->stop();   // this apply carries the speed too
    if (onChange) onChange(result());
    syncResetAll();
  }

  // Footer (browser .settings-footer): the live-apply hint beside Reset All. Its right edge steps in by the body's
  // reserved scrollbar gutter and a row's 4px side pad, so Reset All lines up with Edit… above it (browser
  // stencil-visuals-modal .settings-footer).
  void SettingsDialog::buildFooter(ModalChrome& chrome, QScrollArea* body) {
    QHBoxLayout* footer = addModalFooter(chrome, tr("Changes apply live and are saved automatically."));
    if (auto* stack = qobject_cast<QBoxLayout*>(footer->parent()); stack && body) {
      QScrollBar* bar = body->verticalScrollBar();
      bar->ensurePolished();   // the QSS width, before it is measured
      QMargins m = stack->contentsMargins();
      m.setRight(m.right() + bar->sizeHint().width() + ROW_SIDE_PAD);
      stack->setContentsMargins(m);
    }
    resetAll = new QPushButton(tr("Reset All"), this);
    makeModalCta(resetAll, "rotate-ccw");   // browser #vs-reset: the accent-filled CTA
    resetAll->setToolTip("Restore the default visuals (theme accent, line, highlight defaults)");
    resetAll->setAutoDefault(false);
    connect(resetAll, &QPushButton::clicked, this, &SettingsDialog::askResetVisuals);
    footer->addWidget(resetAll);
    syncResetAll();
  }

  // Every row Reset All puts back, with how to tell it is already there: one list, so the check and the reset never
  // drift apart (browser ui/visuals/resetAll.js atDefaults over each row's isDefault).
  std::vector<SettingsDialog::DefaultRow> SettingsDialog::defaultRows() {
    const defaultVisuals::Table& def = defaultVisuals::table();   // the browser's VIS_DEFAULTS (modal.js)
    const support::SkinDefaults look = support::skinDefaults();   // the mode and drawing the skin's under one
    const Settings d;
    const auto same = [](const QString& a, const QString& b) { return a.compare(b, Qt::CaseInsensitive) == 0; };
    const auto near = [](double a, double b) { return qAbs(a - b) < 0.005; };   // the spins' hundredths
    const auto pick = [](QComboBox* box, const QString& key) { box->setCurrentIndex(qMax(0, box->findData(key))); };
    const auto combo = [=](QComboBox* box, const QString& key) -> DefaultRow {
      return {[box, key] { return box->currentData().toString() == key; }, [=] { pick(box, key); }};
    };
    std::vector<DefaultRow> rows;
    const struct { QPushButton* btn; QString* hex; QString def; } wells[] = {
        {color, &colorHex, def.color},         {fillColor, &fillHex, def.fillColor},
        {selGlow, &selGlowHex, def.selGlow},   {hoverRing, &hoverRingHex, def.hoverRing},
        {focusRing, &focusRingHex, def.focusRing},
    };
    for (const auto& w : wells)
      rows.push_back({[=] { return same(*w.hex, w.def); },
                      [this, w] { *w.hex = w.def; setColorSwatch(w.btn, QColor(*w.hex), QSize(ctrlW, CTRL_H), /*withHex=*/true); }});
    rows.push_back({[=] { return near(thickness->value(), def.thickness); }, [=] { thickness->setValue(def.thickness); }});
    rows.push_back({[=] { return near(pointSize->value(), def.pointSize); }, [=] { pointSize->setValue(def.pointSize); }});
    rows.push_back({[=] { return holdDelay->value() == def.holdDrawDelay; }, [=] { holdDelay->setValue(def.holdDrawDelay); }});
    rows.push_back(combo(style, def.style));
    rows.push_back(combo(theme, look.theme));   // Appearance: System, or the face a skin wears
    rows.push_back(combo(accent, look.accent));
    // The motion pair reads what is stored, as a skin may be holding another in force.
    rows.push_back({[=] { return result().drawingAnimations == look.drawing; }, [=] { pick(drawAnim, look.drawing); }});
    rows.push_back({[=] { return result().motionMode == look.motionMode; }, [=] { pick(motionMode, look.motionMode); }});
    rows.push_back({[=] { return multiWindow->isChecked() == d.multiWindow; }, [=] { multiWindow->setChecked(d.multiWindow); }});
    rows.push_back({[=] { return hoverPreview->isChecked() == d.hoverPreview; }, [=] { hoverPreview->setChecked(d.hoverPreview); }});
    rows.push_back({[=] { return near(motionSpeedSpin->value(), d.motionSpeed); }, [=] { setMotionSpeedRow(d.motionSpeed); }});
    rows.push_back({[=] { return near(consoleSpeedSpin->value(), d.consoleSpeed); },
                    [=] { setSpeedPair(consoleSpeedSpin, consoleSpeed, d.consoleSpeed); }});
    rows.push_back(combo(notifyChannel, d.notifyChannel));
    if (menuBarPlace) rows.push_back(combo(menuBarPlace, d.nativeMenuBar ? QStringLiteral("system") : QStringLiteral("window")));
    rows.push_back(combo(pairAccess, d.pairAccess));
    rows.push_back({[=] { return fsEdgeReveal->isChecked() == d.fsEdgeReveal; }, [=] { fsEdgeReveal->setChecked(d.fsEdgeReveal); }});
    rows.push_back({[this] { return support::isDefaultToolbarLayout(support::parseToolbarLayout(toolbarLayoutJson)); },
                    [this] { toolbarLayoutJson.clear(); }});   // "" = the default top menu look
    return rows;
  }

  bool SettingsDialog::atDefaults() {
    if (support::motionOverridden()) return false;
    for (const DefaultRow& row : defaultRows())
      if (!row.isDefault()) return false;
    return true;
  }

  void SettingsDialog::syncResetAll() {
    if (resetAll) resetAll->setEnabled(!atDefaults());
  }

  Settings SettingsDialog::result() const {
    Settings s = base;
    applyTo(s);
    return s;
  }

  // Only the fields these rows edit: the page, the Open In targets and llm* ride through.
  void SettingsDialog::applyTo(Settings& s) const {
    s.themeMode = theme->currentData().toString();
    s.accentColor = accent->currentData().toString();
    s.syncVisuals = syncLook->isChecked();
    s.defaultColor = colorHex;
    s.defaultThickness = thickness->value();
    s.defaultPointSize = pointSize->value();
    s.defaultStyle = style->currentData().toString();
    s.defaultFillColor = fillHex;
    s.selGlowColor = selGlowHex;
    s.hoverRingColor = hoverRingHex;
    s.focusRingColor = focusRingHex;
    s.holdDrawDelay = holdDelay->value();
    // Untouched, the motion rows hand back what is STORED: they were seeded from what is in
    // force, and a skin's stillness must not persist through an unrelated edit.
    s.drawingAnimations = motionTouched ? drawAnim->currentData().toString() : heldDrawAnim;
    s.multiWindow = multiWindow->isChecked();
    s.hoverPreview = hoverPreview->isChecked();
    s.motionMode = motionTouched ? motionMode->currentData().toString() : heldMotionMode;
    s.motionSpeed = support::clampMotionSpeed(motionSpeedSpin->value());
    s.consoleSpeed = support::clampConsoleSpeed(consoleSpeedSpin->value());
    s.notifyChannel = notifyChannel->currentData().toString();
    s.pairAccess = pairAccess->currentData().toString();
    s.fsEdgeReveal = fsEdgeReveal->isChecked();
    s.toolbarLayout = toolbarLayoutJson;
    if (menuBarPlace) s.nativeMenuBar = menuBarPlace->currentData().toString() == QLatin1String("system");
  }
}

