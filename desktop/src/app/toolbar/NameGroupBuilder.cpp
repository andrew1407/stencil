#include "MainWindow.hpp"
#include "windowSheets.hpp"
#include "ProjectTitleController.hpp"
#include "NameGroupBuilder.hpp"
#include "theme.hpp"
#include "../../support/motion/ShimmerOverlay.hpp"
#include "tipContent.hpp"
#include "colorDrag.hpp"
#include "../../support/control/dblReset.hpp"
#include "windowMotion.hpp"
#include "../../support/control/reveal/revealNeon.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QToolBar>
#include <QToolButton>
#include "../../support/sheets/solidBorders.hpp"

// MainWindow's toolbar assembly: the project-name field and its affordances.

namespace stencil::gui {

  namespace {
    constexpr int HINT_SLIDE_MS = 320;   // the status hint's slot opening or shutting
    // The gold server / host mark before the name, shown by ProjectTitleController (browser #project-remote-badge).
    QLabel* remoteBadge(QWidget* parent) {
      auto* badge = new QLabel(parent);
      badge->setObjectName("projectRemoteBadge");
      badge->setFixedSize(13, 13);
      badge->hide();
      return badge;
    }

    // In a bare slot, closed: the label's fixed size cannot slide, the slot's width can.
    QWidget* hintSlot(QWidget* parent, QLabel* hint) {
      hint->setAlignment(Qt::AlignCenter);
      hint->setFixedSize(18, 18);
      hint->setCursor(Qt::WhatsThisCursor);   // browser .hints-btn cursor: help
      auto* slot = new QWidget(parent);
      auto* row = new QHBoxLayout(slot);
      row->setContentsMargins(0, 0, 0, 0);
      row->addWidget(hint, 0, Qt::AlignLeft | Qt::AlignVCenter);
      slot->setMaximumWidth(0);
      return slot;
    }

    // Fixed 26px chips (the hover reveal would grow the header row otherwise); QSS half:
    // QToolButton[nameAffordance] in theme.cpp.
    void sizeToRow(QToolButton* b) {
      // Built after the sweep that installs the shimmer across the toolbar rows, so it is added by
      // hand here.
      installHoverShimmer(b);
      b->setFixedSize(NAME_CHIP_BOX, NAME_CHIP_BOX);
      b->setIconSize(QSize(NAME_CHIP_GLYPH, NAME_CHIP_GLYPH));
      b->setProperty("nameAffordance", true);
    }

    // Width must stay free to animate: revealControls slides maximumWidth from 0, and a fixed size
    // pins the minimum too.
    void letItSlide(QToolButton* b) {
      b->setMinimumWidth(0);
      b->setFixedHeight(NAME_CHIP_BOX);
      b->setMaximumWidth(NAME_CHIP_BOX);
    }
  }  // namespace

  // Project name field + inline-rename ✓/✗ (browser topbar): ✓ only for a changed, valid (non-
  // empty, ≤80, unique) name.
  void NameGroupBuilder::buildProjectNameGroup(QToolBar* tbName) {
    // One container (browser .project-name-field): hover is its gap-free rect, so sweeping between
    // field and chips never replays the reveal.
    hooks.nameBar->group = new QWidget(&w);
    auto* nameLay = new QHBoxLayout(hooks.nameBar->group);
    nameLay->setContentsMargins(0, 0, 0, 0);
    nameLay->setSpacing(8);   // browser .project-name-field's gap
    nameLay->addWidget(hooks.nameBar->remoteBadge = remoteBadge(hooks.nameBar->group));
    hooks.nameBar->field = new QLineEdit(hooks.nameBar->group);
    hooks.nameBar->field->setObjectName("projectNameField");   // theme.cpp: no hover ring on a title
    hooks.nameBar->field->setPlaceholderText("No project");
    hooks.nameBar->field->setToolTip(QString());   // no tooltip on the name field (the ✎ button has its own)
    hooks.nameBar->field->setMinimumWidth(150);
    hooks.nameBar->field->setMaximumWidth(300);
    // A QLineEdit is Expanding by default and would stretch across the row; a trailing spacer
    // absorbs the rest.
    hooks.nameBar->field->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    hooks.nameBar->field->setEnabled(false);
    hooks.nameBar->field->setReadOnly(true);  // browser-like: read-only until edit mode (✎ / double-click)
    nameLay->addWidget(hooks.nameBar->field);
    // "?" status hint, a label (browser #hints-btn), after ✎/🎨 in browser order.
    hooks.tools->statusHint = new QLabel(&w);
    hooks.tools->statusHint->setObjectName("statusHint");
    hooks.tools->statusHint->setText(QStringLiteral("?"));
    hooks.tools->statusHint->setProperty("neonRadius", 9.0);   // its Neon rim round, as its pill is
    hooks.tools->statusHint->setFocusPolicy(Qt::NoFocus);
    hooks.tools->statusHint->setAttribute(Qt::WA_TransparentForMouseEvents, false);   // hover still shows the tip
    hooks.tools->statusHint->setStyleSheet(stencil::support::solidSheet(support::statusHintSheet()));
    hooks.nameBar->edit = new QToolButton(hooks.nameBar->group);
    hooks.nameBar->edit->setToolButtonStyle(Qt::ToolButtonIconOnly);
    sizeToRow(hooks.nameBar->edit);
    hooks.nameBar->edit->setAutoRaise(true);
    hooks.nameBar->edit->setToolTip("Rename project");
    setTipHotkey(hooks.nameBar->edit, hooks.acts->renameProject);   // browser #project-name-edit: its chord as the keycap
    hooks.nameBar->edit->setEnabled(false);
    nameLay->addWidget(hooks.nameBar->edit);
    QObject::connect(hooks.nameBar->edit, &QToolButton::clicked, &w, [this] { hooks.projectTitle()->enterNameEdit(); });
    hooks.nameBar->colorBtn = new QToolButton(hooks.nameBar->group);
    hooks.nameBar->colorBtn->setToolButtonStyle(Qt::ToolButtonIconOnly);
    sizeToRow(hooks.nameBar->colorBtn);
    hooks.nameBar->colorBtn->setAutoRaise(true);
    hooks.nameBar->colorBtn->setToolTip("Project color — paints the project name");
    hooks.nameBar->colorBtn->setEnabled(false);
    nameLay->addWidget(hooks.nameBar->colorBtn);
    buildNameCopyChip(nameLay, sizeToRow);
    // The menu runs its own loop and closes before the picker opens (deferred): no stray grab dismisses it.
    support::wireColorChip(hooks.nameBar->colorBtn, [this] { hooks.projectHost->flows.showProjectColorMenu(); },
                           [this] { hooks.projectHost->flows.setActiveProjectColor(QString()); });
    support::ColorSwatch projectColor{[this] { return hooks.projectHost->flows.projectNameColor(); },
                                      [this](const QColor& c) { hooks.projectHost->flows.setActiveProjectColor(c.name()); },
                                      /*withAlpha=*/false, [this] { return hooks.projectTitle()->takesProjectColor(); }};
    projectColor.preview = [this](const QColor& c) { hooks.projectTitle()->previewProjectColor(c.name()); };
    projectColor.unpreview = [this] { hooks.projectTitle()->previewProjectColor(QString()); };
    support::installColorDrag(hooks.nameBar->colorBtn, projectColor);
    // Shown for a colour drag's whole life, as the browser's html.color-dragging reveals #project-color-btn.
    support::watchColorDrags(hooks.nameBar->colorBtn, [this](bool on) {
      hooks.nameBar->colorDrag = on;
      if (!on) hooks.projectTitle()->previewProjectColor(QString());
      hooks.projectTitle()->refreshProjectNameButtons();
    });
    hooks.tools->statusHintSlot = hintSlot(&w, hooks.tools->statusHint);
    hooks.tools->statusHintAction = tbName->addWidget(hooks.tools->statusHintSlot);
    hooks.tools->statusHintAction->setVisible(false);
    hooks.nameBar->colorBtn->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(hooks.nameBar->colorBtn, &QToolButton::customContextMenuRequested, &w,
                     [this](const QPoint&) { hooks.projectHost->flows.setActiveProjectColor(QString()); });
    buildNameEditChips(nameLay);
    tbName->addWidget(hooks.nameBar->group);
    { auto* sp = new QWidget(&w); sp->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred); tbName->addWidget(sp); }
    // The per-project colour control lives in the Project menu (acts.projectColor).
    wireNameField();
  }

  void NameGroupBuilder::buildNameEditChips(QHBoxLayout* nameLay) {
    hooks.nameBar->accept = new QToolButton(hooks.nameBar->group);
    hooks.nameBar->accept->setToolButtonStyle(Qt::ToolButtonIconOnly);
    // Hover text and the keycap suffix are shared with the browser's toolbar.js (#project-name-
    // accept / #project-name-cancel).
    hooks.nameBar->accept->setToolTip("Save name (Enter)");
    sizeToRow(hooks.nameBar->accept);   // ✓/✗ replace ✎/🎨 in edit mode — same box, no jump
    letItSlide(hooks.nameBar->accept);
    hooks.nameBar->accept->setVisible(false);
    nameLay->addWidget(hooks.nameBar->accept);
    hooks.nameBar->cancel = new QToolButton(hooks.nameBar->group);
    hooks.nameBar->cancel->setToolButtonStyle(Qt::ToolButtonIconOnly);
    hooks.nameBar->cancel->setToolTip("Cancel (Esc)");
    sizeToRow(hooks.nameBar->cancel);
    letItSlide(hooks.nameBar->cancel);
    hooks.nameBar->cancel->setVisible(false);
    nameLay->addWidget(hooks.nameBar->cancel);
  }

  void NameGroupBuilder::wireNameField() {
    // textEdited fires only on user edits, so updateProjectTitle() never re-triggers validation.
    QObject::connect(hooks.nameBar->field, &QLineEdit::textEdited, &w,
                     [this](const QString&) { hooks.projectTitle()->refreshProjectNameButtons(); });
    QObject::connect(hooks.nameBar->field, &QLineEdit::returnPressed, &w, [this] {
      if (hooks.nameBar->editing) hooks.projectTitle()->commitProjectName();  // commit (no-op if unchanged) + leave edit mode
    });
    QObject::connect(hooks.nameBar->accept, &QToolButton::clicked, &w, [this] { hooks.projectTitle()->commitProjectName(); });
    QObject::connect(hooks.nameBar->cancel, &QToolButton::clicked, &w, [this] { hooks.projectTitle()->cancelProjectName(); });
    // Escape cancels, focus-out reverts — both via the event filter below.
    hooks.nameBar->field->installEventFilter(&w);
    // The container is the hover region; children still get their own Enter/Leave, so all four
    // recompute via updateNameHover.
    hooks.nameBar->group->installEventFilter(&w);
    hooks.nameBar->edit->installEventFilter(&w);
    hooks.nameBar->colorBtn->installEventFilter(&w);
  }

  // The copy chip after 🎨 (browser #project-name-copy-btn): a click copies the name, a right-click
  // lists its stencil:// links (app/project/copy/ProjectCopyShare.cpp).
  void NameGroupBuilder::buildNameCopyChip(QHBoxLayout* nameLay, const std::function<void(QToolButton*)>& sizeToRow) {
    QToolButton* chip = hooks.nameBar->copyBtn = new QToolButton(hooks.nameBar->group);
    chip->setToolButtonStyle(Qt::ToolButtonIconOnly);
    sizeToRow(chip);
    chip->setAutoRaise(true);
    chip->setToolTip("Copy project name — right-click for its links");
    chip->setEnabled(false);
    nameLay->addWidget(chip);
    QObject::connect(chip, &QToolButton::clicked, &w, [this] {
      const QString name = hooks.nameBar->field ? hooks.nameBar->field->text().trimmed() : QString();
      if (!name.isEmpty()) hooks.projectHost->copy.copyToClipboard(CopyRequest{}, support::ShareItem::NAME, name);
    });
    chip->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(chip, &QToolButton::customContextMenuRequested, &w, [this, chip](const QPoint& at) {
      hooks.projectHost->copy.showNameMenu(chip, chip->mapToGlobal(at));
    });
    chip->installEventFilter(&w);
  }
  void NameGroupBuilder::slideStatusHint(bool show) {
    QWidget* slot = hooks.tools->statusHintSlot;
    QAction* room = hooks.tools->statusHintAction;
    if (!slot || !room) return;
    const int to = show ? hooks.tools->statusHint->width() : 0;
    if ((slot->maximumWidth() == to && room->isVisible() == show) || slot->property("hintSlideTo").toInt() == to + 1) return;
    slot->setProperty("hintSlideTo", to + 1);   // the target in flight (+1: 0 means none)
    if (show) room->setVisible(true);   // its slot opens from 0 and is taken away once closed: hidden, nothing shows
    const auto landed = [slot, room, show] { slot->setProperty("hintSlideTo", 0); if (!show) room->setVisible(false); };
    if (!slot->isVisible() || support::motionReduced()) { slot->setMaximumWidth(to); landed(); return; }
    // Neon traces its rim in or out as the name's buttons do (browser revealControls' neonFx over the slot).
    if (QLabel* hint = hooks.tools->statusHint; support::isNeonMotion() && hint->width() > 6)
      playNeonReveal(hint, show, show ? NEON_REVEAL_IN_MS : NEON_REVEAL_OUT_MS, hint->grab(),
                     QRect(hint->mapTo(hint->window(), QPoint(0, 0)), hint->size()), {}, nullptr);
    QPointer<QWidget> guard(slot);
    startExtentSlide(slot, slot->maximumWidth(), to, HINT_SLIDE_MS,
                     [guard](int v) { if (guard) guard->setMaximumWidth(v); },
                     [guard, landed] { if (guard) landed(); },
                     show ? QEasingCurve::OutCubic : QEasingCurve::InOutCubic);
  }

}  // namespace stencil::gui
