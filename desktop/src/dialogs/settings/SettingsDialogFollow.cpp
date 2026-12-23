// The Visuals rows of a dialog standing open in one window as another window's change lands (its look with Settings::syncVisuals):
// each shows the new value, none applies. Browser twin: ui/visuals/modal.js populate() on onLookSync.
#include "SettingsDialog.hpp"
#include "colorSwatch.hpp"
#include "../../support/motionPrefs.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QListView>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>

#include <tuple>

namespace stencil::gui {

  namespace {
    // A colour no preset has gets the accent list's one hidden "Custom" row, as the dialog opens with.
    int rowOf(QComboBox* box, const QString& key) {
      const int at = box->findData(key);
      if (at >= 0 || !key.startsWith(QLatin1Char('#')) || !QColor(key).isValid()) return qMax(0, at);
      box->addItem(QStringLiteral("Custom"), key);
      if (auto* view = qobject_cast<QListView*>(box->view())) view->setRowHidden(box->count() - 1, true);
      return box->count() - 1;
    }
    void put(QComboBox* box, const QString& key) {
      const QSignalBlocker quiet(box);
      box->setCurrentIndex(rowOf(box, key));
    }
    template <typename Box, typename Value>
    void putValue(Box* box, Value value) {
      const QSignalBlocker quiet(box);
      box->setValue(value);
    }
    void put(QCheckBox* box, bool on) {
      const QSignalBlocker quiet(box);
      box->setChecked(on);
      box->update();
    }
  }  // namespace

  void SettingsDialog::follow(const Settings& s) {
    base = s;
    put(syncLook, s.syncVisuals);
    put(theme, s.themeMode);
    put(accent, s.accentColor);
    put(style, s.defaultStyle);
    put(multiWindow, s.multiWindow);
    put(hoverPreview, s.hoverPreview);
    put(fsEdgeReveal, s.fsEdgeReveal);
    put(notifyChannel, s.notifyChannel);   // no look, but a stale row would hand its old value back with the next edit
    put(pairAccess, s.pairAccess);
    if (menuBarPlace) put(menuBarPlace, s.nativeMenuBar ? QStringLiteral("system") : QStringLiteral("window"));
    putValue(thickness, s.defaultThickness);
    putValue(pointSize, s.defaultPointSize);
    putValue(holdDelay, s.holdDrawDelay);
    setMotionSpeedRow(s.motionSpeed);
    setSpeedPair(consoleSpeedSpin, consoleSpeed, s.consoleSpeed);
    motionTouched = false;   // the pair shows what is in force and hands back what is stored, as on opening
    heldMotionMode = s.motionMode;
    heldDrawAnim = s.drawingAnimations;
    put(motionMode, support::motionModeKey(support::motionMode()));
    put(drawAnim, support::drawingStyleKey(support::drawingStyle()));
    toolbarLayoutJson = s.toolbarLayout;
    const std::tuple<QPushButton*, QString*, QString> wells[] = {{color, &colorHex, s.defaultColor},
        {fillColor, &fillHex, s.defaultFillColor}, {selGlow, &selGlowHex, s.selGlowColor},
        {hoverRing, &hoverRingHex, s.hoverRingColor}, {focusRing, &focusRingHex, s.focusRingColor}};
    for (const auto& [well, hex, value] : wells) {
      *hex = value;
      setColorSwatch(well, QColor(value), QSize(ctrlW, well->height()), /*withHex=*/true);
    }
    syncResetAll();
  }

}  // namespace stencil::gui
