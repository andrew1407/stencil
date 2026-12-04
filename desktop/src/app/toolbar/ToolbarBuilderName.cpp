#include "MainWindow.hpp"
#include "windowSheets.hpp"
#include "ProjectTitleController.hpp"
#include "ToolbarBuilder.hpp"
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
  }  // namespace

  // Project name field + inline-rename ✓/✗ (browser topbar): ✓ only for a changed, valid (non-
  // empty, ≤80, unique) name.
  void ToolbarBuilder::buildProjectNameGroup(QToolBar* tbName) {
    // One container (browser .project-name-field): hover is its gap-free rect, so sweeping between
    // field and chips never replays the reveal.
    w.nameBar.group = new QWidget(&w);
    auto* nameLay = new QHBoxLayout(w.nameBar.group);
    nameLay->setContentsMargins(0, 0, 0, 0);
    nameLay->setSpacing(8);   // browser .project-name-field's gap
    nameLay->addWidget(w.nameBar.remoteBadge = remoteBadge(w.nameBar.group));
    w.nameBar.field = new QLineEdit(w.nameBar.group);
    w.nameBar.field->setObjectName("projectNameField");   // theme.cpp: no hover ring on a title
    w.nameBar.field->setPlaceholderText("No project");
    w.nameBar.field->setToolTip(QString());   // no tooltip on the name field (the ✎ button has its own)
    w.nameBar.field->setMinimumWidth(150);
    w.nameBar.field->setMaximumWidth(300);
    // A QLineEdit is Expanding by default and would stretch across the row; a trailing spacer
    // absorbs the rest.
    w.nameBar.field->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    w.nameBar.field->setEnabled(false);
    w.nameBar.field->setReadOnly(true);  // browser-like: read-only until edit mode (✎ / double-click)
    nameLay->addWidget(w.nameBar.field);
    // "?" status hint, a label (browser #hints-btn), after ✎/🎨 in browser order.
    w.tools.statusHint = new QLabel(&w);
    w.tools.statusHint->setObjectName("statusHint");
    w.tools.statusHint->setText(QStringLiteral("?"));
    w.tools.statusHint->setProperty("neonRadius", 9.0);   // its Neon rim round, as its pill is
    w.tools.statusHint->setFocusPolicy(Qt::NoFocus);
    w.tools.statusHint->setAttribute(Qt::WA_TransparentForMouseEvents, false);   // hover still shows the tip
    w.tools.statusHint->setStyleSheet(support::statusHintSheet());
    // Fixed 26px chips (the hover reveal would grow the header row otherwise); QSS half:
    // QToolButton[nameAffordance] in theme.cpp.
    const auto sizeToRow = [](QToolButton* b) {
      // Built after the sweep that installs the shimmer across the toolbar rows, so it is added by
      // hand here.
      installHoverShimmer(b);
      b->setFixedSize(NAME_CHIP_BOX, NAME_CHIP_BOX);
      b->setIconSize(QSize(NAME_CHIP_GLYPH, NAME_CHIP_GLYPH));
      b->setProperty("nameAffordance", true);
    };
    w.nameBar.edit = new QToolButton(w.nameBar.group);
    w.nameBar.edit->setToolButtonStyle(Qt::ToolButtonIconOnly);
    sizeToRow(w.nameBar.edit);
    w.nameBar.edit->setAutoRaise(true);
    w.nameBar.edit->setToolTip("Rename project");
    setTipHotkey(w.nameBar.edit, w.acts.renameProject);   // browser #project-name-edit: its chord as the keycap
    w.nameBar.edit->setEnabled(false);
    nameLay->addWidget(w.nameBar.edit);
    QObject::connect(w.nameBar.edit, &QToolButton::clicked, &w, [this] { w.projectTitle->enterNameEdit(); });
    w.nameBar.colorBtn = new QToolButton(w.nameBar.group);
    w.nameBar.colorBtn->setToolButtonStyle(Qt::ToolButtonIconOnly);
    sizeToRow(w.nameBar.colorBtn);
    w.nameBar.colorBtn->setAutoRaise(true);
    w.nameBar.colorBtn->setToolTip("Project color — paints the project name");
    w.nameBar.colorBtn->setEnabled(false);
    nameLay->addWidget(w.nameBar.colorBtn);
    buildNameCopyChip(nameLay, sizeToRow);
    // The menu runs its own loop and closes before the picker opens (deferred): no stray grab dismisses it.
    support::wireColorChip(w.nameBar.colorBtn, [this] { w.projectHost.flows.showProjectColorMenu(); },
                           [this] { w.projectHost.flows.setActiveProjectColor(QString()); });
    support::installColorDrag(w.nameBar.colorBtn, {[this] { return w.projectHost.flows.projectNameColor(); },
                                                   [this](const QColor& c) { w.projectHost.flows.setActiveProjectColor(c.name()); }});
    w.tools.statusHintSlot = hintSlot(&w, w.tools.statusHint);
    w.tools.statusHintAction = tbName->addWidget(w.tools.statusHintSlot);
    w.tools.statusHintAction->setVisible(false);
    w.nameBar.colorBtn->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(w.nameBar.colorBtn, &QToolButton::customContextMenuRequested, &w,
                     [this](const QPoint&) { w.projectHost.flows.setActiveProjectColor(QString()); });
    w.nameBar.accept = new QToolButton(w.nameBar.group);
    w.nameBar.accept->setToolButtonStyle(Qt::ToolButtonIconOnly);
    // Hover text and the keycap suffix are shared with the browser's toolbar.js (#project-name-
    // accept / #project-name-cancel).
    w.nameBar.accept->setToolTip("Save name (Enter)");
    sizeToRow(w.nameBar.accept);   // ✓/✗ replace ✎/🎨 in edit mode — same box, no jump
    // Width must stay free to animate: revealControls slides maximumWidth from 0, and a fixed size
    // pins the minimum too.
    const auto letItSlide = [](QToolButton* b) {
      b->setMinimumWidth(0);
      b->setFixedHeight(NAME_CHIP_BOX);
      b->setMaximumWidth(NAME_CHIP_BOX);
    };
    letItSlide(w.nameBar.accept);
    w.nameBar.accept->setVisible(false);
    nameLay->addWidget(w.nameBar.accept);
    w.nameBar.cancel = new QToolButton(w.nameBar.group);
    w.nameBar.cancel->setToolButtonStyle(Qt::ToolButtonIconOnly);
    w.nameBar.cancel->setToolTip("Cancel (Esc)");
    sizeToRow(w.nameBar.cancel);
    letItSlide(w.nameBar.cancel);
    w.nameBar.cancel->setVisible(false);
    nameLay->addWidget(w.nameBar.cancel);
    tbName->addWidget(w.nameBar.group);
    { auto* sp = new QWidget(&w); sp->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred); tbName->addWidget(sp); }
    // The per-project colour control lives in the Project menu (acts.projectColor).
    // textEdited fires only on user edits, so updateProjectTitle() never re-triggers validation.
    QObject::connect(w.nameBar.field, &QLineEdit::textEdited, &w,
                     [this](const QString&) { w.projectTitle->refreshProjectNameButtons(); });
    QObject::connect(w.nameBar.field, &QLineEdit::returnPressed, &w, [this] {
      if (w.nameBar.editing) w.projectTitle->commitProjectName();  // commit (no-op if unchanged) + leave edit mode
    });
    QObject::connect(w.nameBar.accept, &QToolButton::clicked, &w, [this] { w.projectTitle->commitProjectName(); });
    QObject::connect(w.nameBar.cancel, &QToolButton::clicked, &w, [this] { w.projectTitle->cancelProjectName(); });
    // Escape cancels, focus-out reverts — both via the event filter below.
    w.nameBar.field->installEventFilter(&w);
    // The container is the hover region; children still get their own Enter/Leave, so all four
    // recompute via updateNameHover.
    w.nameBar.group->installEventFilter(&w);
    w.nameBar.edit->installEventFilter(&w);
    w.nameBar.colorBtn->installEventFilter(&w);
  }

  // The copy chip after 🎨 (browser #project-name-copy-btn): a click copies the name, a right-click
  // lists its stencil:// links (app/project/copy/ProjectCopyShare.cpp).
  void ToolbarBuilder::buildNameCopyChip(QHBoxLayout* nameLay, const std::function<void(QToolButton*)>& sizeToRow) {
    QToolButton* chip = w.nameBar.copyBtn = new QToolButton(w.nameBar.group);
    chip->setToolButtonStyle(Qt::ToolButtonIconOnly);
    sizeToRow(chip);
    chip->setAutoRaise(true);
    chip->setToolTip("Copy project name — right-click for its links");
    chip->setEnabled(false);
    nameLay->addWidget(chip);
    QObject::connect(chip, &QToolButton::clicked, &w, [this] {
      const QString name = w.nameBar.field ? w.nameBar.field->text().trimmed() : QString();
      if (!name.isEmpty()) w.projectHost.copy.copyToClipboard(CopyRequest{}, support::ShareItem::NAME, name);
    });
    chip->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(chip, &QToolButton::customContextMenuRequested, &w, [this, chip](const QPoint& at) {
      w.projectHost.copy.showNameMenu(chip, chip->mapToGlobal(at));
    });
    chip->installEventFilter(&w);
  }
  void ToolbarBuilder::slideStatusHint(bool show) {
    QWidget* slot = w.tools.statusHintSlot;
    QAction* room = w.tools.statusHintAction;
    if (!slot || !room) return;
    const int to = show ? w.tools.statusHint->width() : 0;
    if ((slot->maximumWidth() == to && room->isVisible() == show) || slot->property("hintSlideTo").toInt() == to + 1) return;
    slot->setProperty("hintSlideTo", to + 1);   // the target in flight (+1: 0 means none)
    if (show) room->setVisible(true);   // its slot opens from 0 and is taken away once closed: hidden, nothing shows
    const auto landed = [slot, room, show] { slot->setProperty("hintSlideTo", 0); if (!show) room->setVisible(false); };
    if (!slot->isVisible() || support::motionReduced()) { slot->setMaximumWidth(to); landed(); return; }
    // Neon traces its rim in or out as the name's buttons do (browser revealControls' neonFx over the slot).
    if (QLabel* hint = w.tools.statusHint; support::isNeonMotion() && hint->width() > 6)
      playNeonReveal(hint, show, show ? NEON_REVEAL_IN_MS : NEON_REVEAL_OUT_MS, hint->grab(),
                     QRect(hint->mapTo(hint->window(), QPoint(0, 0)), hint->size()), {}, nullptr);
    QPointer<QWidget> guard(slot);
    startExtentSlide(slot, slot->maximumWidth(), to, HINT_SLIDE_MS,
                     [guard](int v) { if (guard) guard->setMaximumWidth(v); },
                     [guard, landed] { if (guard) landed(); },
                     show ? QEasingCurve::OutCubic : QEasingCurve::InOutCubic);
  }

}  // namespace stencil::gui
