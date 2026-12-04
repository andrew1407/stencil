#pragma once
#include "accentDefaults.hpp"
#include "defaultVisuals.hpp"

#include <QColor>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QSet>
#include <QString>
#include <memory>

class QAction;
class QCheckBox;
class QComboBox;
class QDockWidget;
class QLabel;
class QLineEdit;
class QSpinBox;
class QTimer;
class QToolBar;
class QToolButton;
class QVariantAnimation;
class QWidget;

namespace stencil::gui {

  class DropHintFold;

  // What the first Top-menu-look arrange saw of the built row, kept for every later one (ToolbarBuilderArrange.cpp).
  struct ToolbarArrangeState {
    QHash<QString, QPointer<QWidget>> sections;   // canon id → the built section, custom ones added
    // A slot → the unnamed widgets (a caption, the % sign) riding just before it, or after it at a row's end.
    QHash<QWidget*, QList<QWidget*>> before, after;
    QPointer<QWidget> parking;
    QString applied;   // the stored layout last laid out
  };

  // The toolbar rows' own controls. Browser toolbar.js sections; these set canvas DEFAULTS only —
  // selected-line editing is SelectionPanel's.
  struct ToolbarControls {
    QToolButton* drawModeBtn = nullptr;
    QToolButton* zoomFitBtn = nullptr;
    QCheckBox* showPointsCheck = nullptr;
    QCheckBox* showLinesCheck = nullptr;
    QToolButton* startDrawBtn = nullptr;
    QToolButton* lineColorBtn = nullptr;
    QToolButton* pointColorBtn = nullptr;
    QSpinBox* lineThickness = nullptr;
    QSpinBox* pointSize = nullptr;
    QComboBox* lineStyle = nullptr;
    QComboBox* imageFilter = nullptr;
    // Page fit, and the anchor shown in the crop button's place for the place fits.
    QComboBox *pageFit = nullptr, *pageAnchor = nullptr;
    QToolButton* cropBtn = nullptr;   // the Edit row's, shown in the crop fit only
    QComboBox* compareCombo = nullptr;
    QToolButton* filterColorBtn = nullptr;
    QToolBar* styleToolbar = nullptr;
    QWidget* imageSection = nullptr;
    QSet<QAction*> dangerIcons;
    QToolButton* openImageBtn = nullptr;
    QColor lineColorValue{defaultVisuals::table().color}, filterColorValue{DEFAULT_ACCENT_HEX};

    QCheckBox* allowFormulas = nullptr;
    QWidget* formulaGroup = nullptr;
    QLineEdit* formulaX = nullptr;
    QLineEdit* formulaY = nullptr;
    QLabel* formulaError = nullptr;
    // Commits when typing settles, never per keystroke; browser twin settingsController.wireFormulaInputs, same delay.
    QTimer* formulaCommitTimer = nullptr;

    QToolButton* controlsPill = nullptr;
    qreal pillChevronDeg = 0;
    QVariantAnimation* pillSpinAnim = nullptr;
    QToolBar* headerToolbar = nullptr;
    QWidget* settingsSection = nullptr;
    QWidget* connectionsSection = nullptr;
    QToolButton* panelReopenBtn = nullptr;
    QLabel* statusHint = nullptr;
    QWidget* statusHintSlot = nullptr;   // the bare room it slides open in, so the name beside it glides
    QAction* statusHintAction = nullptr;

    QLabel *imageSizeInfo = nullptr, *incognitoTag = nullptr;
    QWidget* imageInfoBar = nullptr;
    QWidget* imageInfoHost = nullptr;
    QDockWidget* imageInfoDock = nullptr;
    QString imageInfoHeightKey;
    QWidget* dropHint = nullptr;
    QWidget* canvasFoot = nullptr;     // the read-out and the hint's room under the canvas (browser .canvas-foot)
    QWidget* dropHintSlot = nullptr;   // the hint's fixed room under the canvas (setup/DropHintFold)
    DropHintFold* dropHintFold = nullptr;
    QLabel* dropHintText = nullptr;
    QToolButton* logoBtn = nullptr;
    QTimer* logoClickTimer = nullptr;
    bool altHeldForTest = false;
    QWidget* logoFx = nullptr;
    std::unique_ptr<ToolbarArrangeState> arrange;   // Top menu look, made by its first arrange
  };

}  // namespace stencil::gui
