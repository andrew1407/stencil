// The drawing sections: the defaults new lines take, hold-to-draw, the highlight rings, then Top menu look.
#include "ToolbarLookDialog.hpp"
#include "../../support/modal/modalReveal.hpp"
#include "../../support/modal/modalChrome.hpp"
#include "SettingsDialog.hpp"
#include "../../support/control/lineLimits.hpp"
#include "defaultVisuals.hpp"
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QSpinBox>

namespace stencil::gui {

  void SettingsDialog::buildDrawingRows(Rows& r, const Settings& current) {
    // Drawing defaults (applied to new lines)
    addSection(r, tr("Drawing defaults (applied to new lines)"));

    addWell(r, color, colorHex, "Default color for newly drawn lines — click to change",
         "Default line color", defaultVisuals::table().color);
    addRow(r, tr("Line color"), color);

    const support::lineLimits::Table& limits = support::lineLimits::table();
    thickness = new QDoubleSpinBox(r.host);
    thickness->setRange(limits.thickMin, limits.thickMax);
    thickness->setDecimals(0);   // the browser field is an integer
    thickness->setValue(current.defaultThickness);
    thickness->setToolTip("Default stroke thickness for new lines (px)");
    addRow(r, tr("Line thickness"), thickness);
    connect(thickness, &QAbstractSpinBox::editingFinished, this, [this] { applyLive(); });

    pointSize = new QDoubleSpinBox(r.host);
    pointSize->setRange(limits.pointMin, limits.pointMax);
    pointSize->setDecimals(0);
    pointSize->setValue(current.defaultPointSize);
    pointSize->setToolTip("Default point size for new lines (px)");
    addRow(r, tr("Point size"), pointSize);
    connect(pointSize, &QAbstractSpinBox::editingFinished, this, [this] { applyLive(); });

    style = addCombo(r, tr("Default stroke style for new lines"));
    style->addItem("Solid", "solid");
    style->addItem("Dashed", "dashed");
    style->addItem("Dotted", "dotted");
    {
      const int idx = style->findData(current.defaultStyle);
      style->setCurrentIndex(idx >= 0 ? idx : 0);
    }
    addRow(r, tr("Line style"), style);
    connect(style, &QComboBox::activated, this, [this] { applyLive(); });

    addWell(r, fillColor, fillHex, "Fill applied to newly locked areas — click to change",
         "Area fill color", defaultVisuals::table().fillColor);
    addRow(r, tr("Area fill (new locked areas)"), fillColor);

    addSection(r, tr("Drawing behavior"));

    holdDelay = new QSpinBox(r.host);
    holdDelay->setRange(100, 3000);  // clamp mirrors CanvasWidget::setHoldDrawDelay
    holdDelay->setSingleStep(50);
    holdDelay->setValue(current.holdDrawDelay);
    holdDelay->setToolTip("Press-and-hold delay before hold-to-draw places a point");
    addRow(r, tr("Hold-to-draw delay (ms)"), holdDelay);
    connect(holdDelay, &QAbstractSpinBox::editingFinished, this, [this] { applyLive(); });

    addSection(r, tr("Highlight styles"));

    addWell(r, selGlow, selGlowHex, "Selected line/point glow — click to change",
         "Selection glow color", defaultVisuals::table().selGlow);
    addRow(r, tr("Selected line/point glow"), selGlow);
    addWell(r, hoverRing, hoverRingHex, "Point hover ring — click to change",
         "Point hover ring color", defaultVisuals::table().hoverRing);
    addRow(r, tr("Point hover ring"), hoverRing);
    addWell(r, focusRing, focusRingHex, "Focused/clicked point ring — click to change",
         "Point focus ring color", defaultVisuals::table().focusRing);
    addRow(r, tr("Point focus ring"), focusRing);
    buildToolbarLookRow(r, current);
  }

  // Its own window over this one; Save there applies live like every other row (browser vs-toolbar-look).
  void SettingsDialog::buildToolbarLookRow(Rows& r, const Settings& current) {
    toolbarLayoutJson = current.toolbarLayout;
    addSection(r, tr("Top menu"));
    auto* edit = new QPushButton(tr("Edit…"), r.host);
    edit->setObjectName(QStringLiteral("toolbarLookEdit"));
    makeModalCta(edit, "pencil");
    edit->setAutoDefault(false);
    edit->setToolTip(tr("Reorder, rename, leave out or regroup the sections and icons of the top menu"));
    addRow(r, tr("Top menu look"), edit, /*column=*/false);
    groups.last().rows.last().second->setProperty("listEnd", true);   // the list's last row: no rule of its own
    connect(edit, &QPushButton::clicked, this, [this, edit] {
      ToolbarLookDialog dlg(toolbarLayoutJson, this);
      support::revealDialog(dlg, edit);
      if (dlg.exec() != QDialog::Accepted) return;
      toolbarLayoutJson = dlg.result();
      applyLive();
    });
  }

  void SettingsDialog::askResetVisuals() {
    ConfirmSpec spec;
    spec.title = tr("Reset visuals");
    spec.message = tr("Put every visual setting back to its default, the top menu look included?");
    spec.confirmLabel = tr("Reset");
    spec.confirmIcon = QStringLiteral("rotate-ccw");
    spec.danger = true;
    spec.beforeClose = [this] { resetVisuals(); };   // the confirm leaves in the default motion it restores
    confirmModal(this, spec);
  }

}
