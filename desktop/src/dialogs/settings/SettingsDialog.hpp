#pragma once
#include "fileStore.hpp"
#include <QDialog>
#include <QFont>
#include <QVector>
#include <functional>
#include <vector>

class QComboBox;
class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QSlider;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTimer;
class QVBoxLayout;
class QWidget;

// Settings editor — the browser's "Visuals & Settings" modal (js/ui/visuals/modal.js):
// the shared shell, its search box, .vs-section captions over hairline .vs-row rows,
// and a footer hint beside Reset All. Live-apply, like the browser — no Save/Cancel,
// just Close. The same rows as the browser's; the AI-assistant rows are commit/discard
// and live in AssistantSettingsDialog (the chat dock's gear).

class QScrollArea;

namespace stencil::gui {

  struct ModalChrome;

  class SettingsDialog : public QDialog {
    Q_OBJECT
   public:
    explicit SettingsDialog(const Settings& current, QWidget* parent = nullptr);
    Settings result() const;   // applyTo() over the settings the dialog opened with
    // Writes the rows' values into `s`, leaving every field they do not edit as it is.
    void applyTo(Settings& s) const;
    // Another window's change as this one took it: every row shows `s`, none applies.
    void follow(const Settings& s);
    // Fired with result() on every change — MainWindow wires this to applySettings().
    void setOnChange(std::function<void(const Settings&)> cb) { onChange = std::move(cb); }
    // Resting on a Main theme row previews that preset app-wide, never stored; "" ends the preview (browser picker.js).
    void setAccentPreview(std::function<void(const QString&)> cb) { accentPreview = std::move(cb); }

   signals:
    void visualsReset();                    // Reset All was applied (the owner toasts it)

   protected:
    void resizeEvent(QResizeEvent* event) override;

   private:
    // The ctor's build context, handed down the buildXRows chain: the scroll body rows land
    // in, and the one mono font a colour well writes its hex in.
    struct Rows {
      QWidget* host = nullptr;
      QVBoxLayout* col = nullptr;
      QFont mono;
    };
    void addSection(Rows& r, const QString& text);
    void addRow(Rows& r, const QString& label, QWidget* field, bool column = true);
    QComboBox* addCombo(Rows& r, const QString& tip);
    // `def` is what a double-click puts back (the browser's VIS_DEFAULTS).
    void addWell(Rows& r, QPushButton*& btn, QString& hex, const QString& tip,
                 const QString& title, const QString& def);
    void addCheck(Rows& r, QCheckBox*& box, bool on, const QString& tip);
    // Section builders, in the order the browser's modal lists them.
    void buildAppearanceRows(Rows& r, const Settings& current);
    void buildMotionRows(Rows& r, const Settings& current);
    // A speed as a number and a slider in hundredths, kept in step (browser vs-motion-speed / vs-console-speed).
    QWidget* buildSpeedPair(Rows& r, QDoubleSpinBox*& spin, QSlider*& slider, const char* name,
                            double min, double max, double step, double current);
    static void setSpeedPair(QDoubleSpinBox* spin, QSlider* slider, double speed);   // both, without either echoing
    void setMotionSpeedRow(double speed) { setSpeedPair(motionSpeedSpin, motionSpeed, speed); }
    void buildNotifyRows(Rows& r, const Settings& current);
    void buildDrawingRows(Rows& r, const Settings& current);
    void buildToolbarLookRow(Rows& r, const Settings& current);   // the list's last: Top menu look ▸ Edit…

    // Opens an animated picker anchored on `btn` and takes the chosen color.
    void pickColorInto(QPushButton* btn, QString& hex, const QString& title);
    // Writes `color` into `hex`, repaints the swatch, and applies live: a pick, or a well dropped on it.
    void takeColor(QPushButton* btn, QString& hex, const QColor& color);
    void applyLive();  // fires onChange with the current result()
    void applyFilter(const QString& query);
    void resetVisuals();   // the browser's VIS_DEFAULTS + the default accent
    void buildFooter(ModalChrome& chrome, QScrollArea* body);   // the live-apply hint beside Reset All
    // A row Reset All puts back: whether it already holds its default, and how to put it back.
    static constexpr int CTRL_H = 30;   // the browser's ONE control column height (--vs-ctrl-h)
    struct DefaultRow { std::function<bool()> isDefault; std::function<void()> reset; };
    std::vector<DefaultRow> defaultRows();
    bool atDefaults();         // nothing Reset All would change
    void syncResetAll();       // Reset All is off while everything is at its default (browser #vs-reset)
    void askResetVisuals();   // Reset All: confirmed first, as the browser's #vs-reset

    // A section caption and the rows under it, for the search filter.
    struct Group {
      QLabel* title = nullptr;
      QVector<QPair<QString, QWidget*>> rows;   // label text, row widget
    };
    QVector<Group> groups;
    QLabel* empty = nullptr;
    QLineEdit* search = nullptr;

    // The motion rows SHOW what is in force — a skin may be holding the interface still over
    // the stored switches — so an untouched dialog hands the stored ones back unchanged.
    QString heldMotionMode;
    QString heldDrawAnim = QStringLiteral("particles");
    bool motionTouched = false;

    std::function<void(const Settings&)> onChange;
    std::function<void(const QString&)> accentPreview;
    Settings base;  // preserves fields this dialog doesn't edit (formulas, llm*…)
    QComboBox* theme = nullptr;
    QComboBox* accent = nullptr;
    QPushButton* color = nullptr;
    QDoubleSpinBox* thickness = nullptr;
    QDoubleSpinBox* pointSize = nullptr;
    QComboBox* style = nullptr;
    QPushButton* fillColor = nullptr;      // area fill for newly-locked shapes
    QSpinBox* holdDelay = nullptr;
    QComboBox* drawAnim = nullptr;         // particles | neon | transition | none (browser vs-draw-anim)
    QCheckBox* syncLook = nullptr;         // one look in every window (browser vs-sync-look)
    QCheckBox* multiWindow = nullptr;      // windows side by side (browser vs-multi-window)
    QCheckBox* hoverPreview = nullptr;     // a rested hover on a selector's row previews it (browser vs-hover-preview)
    QComboBox* motionMode = nullptr;       // particles | water | fire | slide | none (browser vs-motion-mode)
    QDoubleSpinBox* motionSpeedSpin = nullptr;   // the animation speed (browser vs-motion-speed)
    QSlider* motionSpeed = nullptr;              // …and the same in hundredths
    QDoubleSpinBox* consoleSpeedSpin = nullptr;  // the console text speed (browser vs-console-speed)
    QSlider* consoleSpeed = nullptr;
    QTimer* speedSettle = nullptr;   // the full apply once a dragged or key-held speed rests
    QComboBox* notifyChannel = nullptr;    // toast | system (browser vs-notify-channel)
    QComboBox* pairAccess = nullptr;       // view | edit: a new guest's access (browser vs-pair-access)
    QCheckBox* fsEdgeReveal = nullptr;     // fullscreen's edge reveals (browser vs-fs-edge-reveal)
    QComboBox* menuBarPlace = nullptr;     // system | window → nativeMenuBar; desktop-only, none on Windows
    QPushButton* selGlow = nullptr;        // selection highlight glow
    QPushButton* hoverRing = nullptr;      // point hover ring
    QPushButton* focusRing = nullptr;      // focused/clicked point ring
    QString colorHex;
    QString fillHex;
    QString selGlowHex;
    QString hoverRingHex;
    QString focusRingHex;
    QString toolbarLayoutJson;   // Top menu look, as stored ("" = the canon); its window edits it
    QPushButton* resetAll = nullptr;
    QList<QWidget*> columnFields;   // every control sized to the column
    // The browser's ONE control column (--vs-ctrl-w), and its width now, scaled with the window.
    static constexpr int CTRL_W = 180;
    static constexpr int SPEED_SETTLE_MS = 250;   // ms the speed rests before the whole-window apply
    int ctrlW = CTRL_W;
  };

}
