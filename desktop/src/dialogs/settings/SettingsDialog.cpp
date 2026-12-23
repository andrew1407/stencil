#include "../../support/control/dblReset.hpp"
#include "colorDrag.hpp"
#include "../../support/menu/SearchCombo.hpp"
#include "../../support/aqua/AquaCheckDelegate.hpp"
#include "SettingsDialog.hpp"
#include "defaultVisuals.hpp"
#include "../../support/skin/skinDefaults.hpp"
#include "colorSwatch.hpp"
#include "../../support/swatch/accent.hpp"
#include "../../support/swatch/tileRows.hpp"
#include "../../support/modal/modalChrome.hpp"   // the browser modal shell + .vs-row rows
#include "../../support/modal/modalReveal.hpp"
#include "../../support/motionPrefs.hpp"
#include "theme.hpp"
#include <QCheckBox>
#include <QComboBox>
#include <QListView>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QDoubleSpinBox>

namespace stencil::gui {

  namespace {
    constexpr const char* DEF_NOTIFY_CHANNEL = "toast";
  }  // namespace

  SettingsDialog::SettingsDialog(const Settings& current, QWidget* parent)
      : QDialog(parent), base(current), colorHex(current.defaultColor),
        fillHex(current.defaultFillColor), selGlowHex(current.selGlowColor),
        hoverRingHex(current.hoverRingColor), focusRingHex(current.focusRingColor) {
    setWindowTitle("Visuals & Settings");
    ModalChrome chrome = installModalChrome(this, "palette", tr("Visuals & Settings"));
    search = addModalSearchBar(chrome, tr("Search settings…"));
    search->setToolTip("Filter the settings by name");
    ModalScrollBody body = makeModalScrollBody(chrome);
    Rows r;
    r.host = body.content;
    r.col = body.layout;
    r.mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    r.mono.setPixelSize(12);

    buildAppearanceRows(r, current);
    buildMotionRows(r, current);
    buildNotifyRows(r, current);
    buildDrawingRows(r, current);

    // The AI assistant's own rows (provider, endpoint, model, key) live in the chat
    // dock's Assistant dialog, as the browser's do — not here (modal.js).

    empty = modalEmptyLabel(tr("No matching settings."), r.host);
    empty->hide();
    r.col->addWidget(empty);
    r.col->addStretch(1);

    buildFooter(chrome, body.scroll);
    // What a double-click puts each row back to (support/control/dblReset.hpp).
    // Appearance, accent and motion: the skin's look while one is on (support/skin/skinDefaults.hpp).
    const Settings d;
    const support::SkinDefaults look = support::skinDefaults();
    for (const auto& [w, v] : std::initializer_list<std::pair<QWidget*, QVariant>>{
             {theme, look.theme}, {accent, look.accent},
             {style, d.defaultStyle}, {drawAnim, look.drawing},
             {multiWindow, d.multiWindow}, {hoverPreview, d.hoverPreview},
             {motionMode, look.motionMode},
             {notifyChannel, QString(DEF_NOTIFY_CHANNEL)}, {thickness, d.defaultThickness},
             {pointSize, d.defaultPointSize}, {holdDelay, d.holdDrawDelay}})
      support::setResetDefault(w, v);

    connect(search, &QLineEdit::textChanged, this, [this](const QString& q) { applyFilter(q); });
    insetModalSpinText(this);
    // The browser's max-height: 82vh shell; the sections scroll inside it.
    sizeModalTall(this, MODAL_WIDTH);
  }

  // Sections and rows register themselves for the search filter as they are built.
  void SettingsDialog::addSection(Rows& r, const QString& text) {
    QLabel* l = modalSectionLabel(text, r.host, groups.isEmpty());
    r.col->addWidget(l);
    groups.push_back({l, {}});
  }

  // Every control lands in the column at the column's size; checkboxes and the
  // assistant button keep their own shape, right-aligned in the same slot.
  void SettingsDialog::addRow(Rows& r, const QString& label, QWidget* field, bool column) {
    if (column) {
      field->setFixedSize(ctrlW, CTRL_H);
      columnFields.push_back(field);
    }
    QWidget* w = modalRow(r.host, label, field, /*grow=*/false);
    w->setMinimumHeight(CTRL_H + 14);   // a full control's row, its 7px padding each side: a check's lines up (user report)
    if (auto* caption = w->findChild<QLabel*>()) {   // the row's tip, as the browser label's data-title
      caption->setToolTip(field->toolTip());
      caption->setProperty(support::CAPTION_FIELD_PROPERTY, QVariant::fromValue<QObject*>(field));
    }
    r.col->addWidget(w);
    groups.last().rows.push_back({label, w});
  }

  QComboBox* SettingsDialog::addCombo(Rows& r, const QString& tip) {
    auto* c = new SearchComboBox(r.host, /*searchable=*/false);
    c->setToolTip(tip);
    return c;
  }

  void SettingsDialog::addWell(Rows& r, QPushButton*& btn, QString& hex, const QString& tip,
                               const QString& title, const QString& def) {
    btn = new QPushButton(r.host);
    btn->setFont(r.mono);
    setColorSwatch(btn, QColor(hex), QSize(ctrlW, CTRL_H), /*withHex=*/true);
    btn->setToolTip(tip);
    support::wireColorChip(btn, [this, &hex, title, b = btn] { pickColorInto(b, hex, title); },
                           [this, &hex, def, b = btn] { takeColor(b, hex, QColor(def)); });
    support::installColorDrag(btn, {[&hex] { return QColor(hex); },
                                    [this, &hex, b = btn](const QColor& c) { takeColor(b, hex, c); }});
  }

  void SettingsDialog::addCheck(Rows& r, QCheckBox*& box, bool on, const QString& tip) {
    box = new QCheckBox(r.host);
    box->setObjectName(QStringLiteral("captionCheck"));   // its caption is the row label
    box->setChecked(on);
    box->setToolTip(tip);
    connect(box, &QCheckBox::toggled, this, [this] { applyLive(); });
  }

  // App appearance (browser order: Main theme, then Appearance)
  void SettingsDialog::buildAppearanceRows(Rows& r, const Settings& current) {
    addSection(r, tr("App appearance"));

    accent = addCombo(r, tr("Accent color used for highlights across the app"));
    accent->setProperty(support::SWATCH_ROWS_PROPERTY, true);
    static_cast<SearchComboBox*>(accent)->setListDelegate(new support::AccentTileDelegate(accent));   // addCombo builds one
    // Brand-accent presets (theme.hpp) - violet first/default, the same choices as the browser and
    // extension dropdowns. Each item carries a rounded colour swatch icon.
    const auto swatch = [](const QColor& c) { return support::accentSwatchIcon(c); };
    for (const AccentPreset& a : accentPresets())
      accent->addItem(swatch(QColor(a.hex)), a.label, a.key);
    {
      const int idx = accent->findData(current.accentColor);
      if (idx >= 0) {
        accent->setCurrentIndex(idx);
      } else if (current.accentColor.startsWith('#') && QColor(current.accentColor).isValid()) {
        // A custom (non-preset) accent is set ONLY from the header logo, never here: add a "Custom" entry
        // so the COLLAPSED combo reflects it, but HIDE that row in the popup.
        accent->addItem(swatch(QColor(current.accentColor)), "Custom", current.accentColor);
        const int customIdx = accent->count() - 1;
        accent->setCurrentIndex(customIdx);
        if (auto* view = qobject_cast<QListView*>(accent->view()))
          view->setRowHidden(customIdx, true);
      } else {
        accent->setCurrentIndex(0);
      }
    }
    addRow(r, tr("Main theme"), accent);
    // activated(), not currentIndexChanged(): only a real user pick, not the
    // setCurrentIndex() above (every combo row below follows the same rule).
    connect(accent, &QComboBox::activated, this, [this] { applyLive(); });
    static_cast<SearchComboBox*>(accent)->setPreview([this](const QString& key) {   // the committed key back = the preview ends
      if (accentPreview) accentPreview(key == accent->currentData().toString() ? QString() : key);
    });

    theme = addCombo(r, tr("Light/dark appearance — System follows the OS scheme"));
    // Tri-state theme to match the browser: System (auto) follows the OS scheme.
    theme->addItem("System (follow the OS)", "system");
    theme->addItem("Light", "light");
    theme->addItem("Dark", "dark");
    {
      const int idx = theme->findData(current.themeMode);
      theme->setCurrentIndex(idx >= 0 ? idx : 0);
    }
    addRow(r, tr("Appearance"), theme);
    connect(theme, &QComboBox::activated, this, [this] { applyLive(); });

    addCheck(r, syncLook, current.syncVisuals,
             "On: every Stencil window wears one look — the theme, the accent, the skin, the motion, the top menu and the drawing "
             "defaults — and a change in one shows in all. Off: a change stays in this window and its dialogs");
    syncLook->setObjectName(QStringLiteral("syncLookCheck"));
    addRow(r, tr("Sync visuals across windows"), syncLook, /*column=*/false);
    support::setResetDefault(syncLook, Settings().syncVisuals);
  }

  void SettingsDialog::resetVisuals() {
    for (const DefaultRow& row : defaultRows()) row.reset();
    motionTouched = true;   // a reset is the user's own pick: it ends a skin's session override
    support::clearMotionOverride();
    applyLive();
    emit visualsReset();
  }

  void SettingsDialog::pickColorInto(QPushButton* btn, QString& hex, const QString& title) {
    // Anchored on the swatch button that was clicked.
    const QColor c = support::pickColorAnimated(QColor(hex), this, title, btn);
    if (c.isValid()) takeColor(btn, hex, c);
  }

  void SettingsDialog::takeColor(QPushButton* btn, QString& hex, const QColor& color) {
    hex = color.name().toUpper();
    setColorSwatch(btn, color, QSize(ctrlW, CTRL_H), /*withHex=*/true);
    applyLive();
  }
}
