#include "ToolbarLookDialog.hpp"
#include "ToolbarLookBoard.hpp"
#include "../../support/modal/modalChrome.hpp"
#include "../../support/modal/modalReveal.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QToolTip>
#include <QVBoxLayout>
#include <QGuiApplication>
#include <QScreen>

namespace stencil::gui {

  namespace {
    constexpr int WIDE_PX = 1280;   // browser .tl-modal: as wide as the window allows, up to this
    constexpr int SIDE_GAP_PX = 40;
    // As wide as the editor window allows: it opens over the narrow Settings dialog, so the room is that
    // dialog's own owner's (or the screen's when nothing owns it).
    int roomBeside(const QWidget* parent) {
      const QWidget* host = parent ? parent->window() : nullptr;
      while (host && qobject_cast<const QDialog*>(host) && host->parentWidget()) host = host->parentWidget()->window();
      const QScreen* screen = host ? host->screen() : QGuiApplication::primaryScreen();
      const int screenRoom = screen ? screen->availableGeometry().width() : WIDE_PX;
      return host && !qobject_cast<const QDialog*>(host) ? qMin(host->width(), screenRoom) : screenRoom;
    }
  }  // namespace

  ToolbarLookDialog::ToolbarLookDialog(const QString& json, QWidget* parent)
      : QDialog(parent), saved(support::parseToolbarLayout(json)) {
    setWindowTitle(tr("Top menu look"));
    ModalChrome chrome = installModalChrome(this, "layers", tr("Top menu look"));
    ModalScrollBody body = makeModalScrollBody(chrome);
    auto* hint = new QLabel(tr("Drag sections and icons to reorder them, or an icon into another section. "
                               "Click one to leave it out of the menu; click again to bring it back. "
                               "Double-click a section to bring back everything in it."), body.content);
    hint->setObjectName("tlHint");
    hint->setWordWrap(true);
    hint->setContentsMargins(0, 0, 0, 12);   // browser .tl-hint margin-bottom
    body.layout->addWidget(hint);
    boardView = new ToolbarLookBoard(body.content);
    boardView->setLayoutData(saved);
    body.layout->addWidget(boardView);
    body.layout->addStretch(1);
    connect(boardView, &ToolbarLookBoard::changed, this, [this] { sync(); });
    connect(boardView, &ToolbarLookBoard::refused, this, [this](const QString& why) {
      QToolTip::showText(QCursor::pos(), why, this);
    });

    QHBoxLayout* footer = addModalFooter(chrome);
    reset = new QPushButton(tr("Reset All"), this);
    reset->setObjectName("toolbarLookReset");
    makeModalCta(reset, "rotate-ccw");
    reset->setToolTip(tr("Put every section and icon back where it started"));
    reset->setAutoDefault(false);
    connect(reset, &QPushButton::clicked, this, &ToolbarLookDialog::askReset);
    footer->insertWidget(0, reset);
    auto* cancel = new QPushButton(tr("Cancel"), this);
    makeModalCta(cancel, "x");
    cancel->setAutoDefault(false);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    footer->addWidget(cancel);
    save = new QPushButton(tr("Save"), this);
    save->setObjectName("toolbarLookSave");
    makeModalCta(save, "check");
    markModalPrimary(save);
    save->setAutoDefault(false);
    connect(save, &QPushButton::clicked, this, &QDialog::accept);
    footer->addWidget(save);
    sync();

    sizeModalTall(this, qBound(MODAL_WIDTH, roomBeside(parent) - SIDE_GAP_PX, WIDE_PX));
  }

  void ToolbarLookDialog::sync() {
    save->setEnabled(boardView->layoutData() != saved);
    reset->setEnabled(!support::isDefaultToolbarLayout(boardView->layoutData()));
  }

  void ToolbarLookDialog::askReset() {
    ConfirmSpec spec;
    spec.title = tr("Reset the top menu look");
    spec.message = tr("Put every section and icon of the top menu back where it started, with its first name, and show them all?");
    spec.confirmLabel = tr("Reset");
    spec.confirmIcon = QStringLiteral("rotate-ccw");
    spec.danger = true;
    if (!confirmModal(this, spec)) return;
    boardView->setLayoutData(support::defaultToolbarLayout());
    sync();
  }

  QString ToolbarLookDialog::result() const { return support::toolbarLayoutJson(boardView->layoutData()); }

}  // namespace stencil::gui
