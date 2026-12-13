#include "ToolbarLookBoard.hpp"
#include "../../support/control/FlowLayout.hpp"
#include "iconSet.hpp"
#include "theme.hpp"
#include "../../support/sheets/windowSheets.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"

#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QApplication>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include "../../support/sheets/solidBorders.hpp"

namespace stencil::gui {


  ToolbarLookBoard::ToolbarLookBoard(QWidget* parent) : QWidget(parent) {
    setObjectName("tlBoard");
    flow = new FlowLayout(this, 0, 8, 8);   // with each section's 1px margin: the browser's 10px gap
  }

  void ToolbarLookBoard::setLayoutData(const support::ToolbarLayout& next) {
    layout = next;
    render();
  }

  void ToolbarLookBoard::commit(const support::ToolbarLayout& next) {
    layout = next;
    // Deferred: the press that asked for it is still inside a widget the rebuild deletes.
    QTimer::singleShot(0, this, [this] { render(); });
    emit changed(layout);
  }

  void ToolbarLookBoard::render() {
    pressed = nullptr;
    gap = nullptr;       // its row goes with the rebuild
    carried = nullptr;
    for (QLayoutItem* item; (item = flow->takeAt(0));) {
      if (QWidget* old = item->widget()) { old->hide(); old->deleteLater(); }
      delete item;
    }
    for (const support::ToolbarLayoutSection& sec : layout.sections) flow->addWidget(buildSection(sec));
    plusTile = buildPlus();
    flow->addWidget(plusTile);
    for (int i = 0; i < flow->count(); ++i) flow->itemAt(i)->widget()->show();   // made after the board shows: hidden until told
    updateGeometry();
    QTimer::singleShot(0, this, [this] { refreshPointer(); });   // once the new rows are laid out
  }

  QWidget* ToolbarLookBoard::buildSection(const support::ToolbarLayoutSection& sec) {
    auto* frame = new QFrame(this);
    frame->setObjectName("tlSection");
    frame->setProperty("tlSectionId", sec.id);
    frame->setProperty("off", sec.hidden);
    frame->setAttribute(Qt::WA_Hover);   // the whole section is its handle, and lights up under the pointer
    frame->setCursor(Qt::OpenHandCursor);
    frame->installEventFilter(this);
    auto* col = new QVBoxLayout(frame);
    col->setContentsMargins(8, 6, 8, 8);   // inside the ring and its margin: browser padding 6px 8px 8px
    col->setSpacing(6);
    auto* header = new QWidget(frame);
    header->installEventFilter(this);
    auto* head = new QHBoxLayout(header);
    head->setContentsMargins(0, 0, 0, 0);
    head->setSpacing(4);
    // The menu's own caption (browser .tl-sec-title): sized to its words, no hover of its own, struck through when left out.
    // In the menu's own caption type (styleSectionCaption, browser .ctrl-section-label under a skin).
    const support::SkinLookStrategy::CaptionLook look = support::skinLook().captionLook();
    auto* title = new QLabel(look.upper ? sec.title.toUpper() : sec.title, header);
    title->setObjectName("tlSectionTitle");
    title->setTextFormat(Qt::PlainText);
    title->setAttribute(Qt::WA_TransparentForMouseEvents);
    const double pt = look.px * 72.0 / title->logicalDpiY();
    title->setStyleSheet(stencil::support::solidSheet(look.heavy ? support::viceSectionLabelSheet(pt) : support::sectionLabelSheet(pt, look.weight)));
    QFont caps = title->font();
    caps.setLetterSpacing(QFont::AbsoluteSpacing, look.spacing);
    caps.setCapitalization(look.lower ? QFont::AllLowercase : QFont::MixedCase);
    caps.setStrikeOut(sec.hidden);
    title->setFont(caps);
    auto* pencil = new QToolButton(header);
    pencil->setObjectName("tlRename");
    // The menu's own rename square (QToolButton[nameAffordance]): the accent fill, its ink on it.
    pencil->setIcon(themedIcon("pencil", onAccentInk(palette().color(QPalette::Highlight)), 14));
    pencil->setToolTip(tr("Rename section"));
    pencil->setAccessibleName(tr("Rename %1").arg(sec.title));
    connect(pencil, &QToolButton::clicked, this, [this, id = sec.id, header] { rename(id, header); });
    pencil->setAttribute(Qt::WA_TransparentForMouseEvents, sec.hidden);   // left out, it is not renamed: the click is the section's
    head->addWidget(title);
    head->addWidget(pencil);
    head->addStretch(1);
    col->addWidget(header);
    // Items flow: a long section takes the board's width and wraps under its one caption.
    auto* items = new QWidget(frame);
    items->setObjectName("tlItems");
    items->installEventFilter(this);
    auto* row = new FlowLayout(items, 0, 6, 6);
    row->setLineSizeHint(true);
    for (const support::ToolbarLayoutItem& it : sec.items)
      if (QWidget* b = buildItem(sec, it)) row->addWidget(b);
    col->addWidget(items);
    ease(frame, sec.hidden ? SECTION_OFF_OPACITY : 1.0, false);
    return frame;
  }

  void ToolbarLookBoard::toggleItem(const QString& id) {
    if (support::isLockedToolbarItem(id)) { emit refused(tr("That icon opens this window, so it always stays in the menu")); return; }
    support::ToolbarLayout next = layout;
    for (auto& s : next.sections)
      for (auto& it : s.items)
        if (it.id == id) it.hidden = !it.hidden;
    layout = next;
    restyle(id);
    emit changed(layout);
  }

  void ToolbarLookBoard::showWhole(const QString& sectionId) {
    support::ToolbarLayout next = layout;
    for (auto& s : next.sections) {
      if (s.id != sectionId) continue;
      s.hidden = false;
      for (auto& it : s.items) it.hidden = false;
    }
    if (next == layout) return;
    layout = next;
    restyle(sectionId);
    emit changed(layout);
  }

  const support::ToolbarLayoutSection* ToolbarLookBoard::sectionData(const QString& id) const {
    const auto sec = std::find_if(layout.sections.begin(), layout.sections.end(), [&](const auto& s) { return s.id == id; });
    return sec == layout.sections.end() ? nullptr : &*sec;
  }

  void ToolbarLookBoard::toggleSection(const QString& id) {
    support::ToolbarLayout next = layout;
    for (auto& s : next.sections) {
      if (s.id != id) continue;
      const bool isLocked = std::any_of(s.items.begin(), s.items.end(), [](const auto& it) { return support::isLockedToolbarItem(it.id); });
      if (!s.hidden && isLocked) {
        emit refused(tr("This section holds the icon that opens this window, so it always stays in the menu"));
        return;
      }
      s.hidden = !s.hidden;
    }
    layout = next;
    restyle(id);
    emit changed(layout);
  }

  // The caption becomes a field: Enter or leaving it keeps the name, Escape puts the old one back.
  void ToolbarLookBoard::rename(const QString& sectionId, QWidget* header) {
    const support::ToolbarLayoutSection* sec = sectionData(sectionId);
    if (!sec || sec->hidden) return;   // a left-out section is not renamed
    auto* field = new QLineEdit(sec->title, header);
    field->setObjectName("tlRenameField");
    field->setMaxLength(support::toolbarCanon().titleMaxLength);
    field->setAccessibleName(tr("Section name"));
    auto* head = static_cast<QHBoxLayout*>(header->layout());
    if (QLayoutItem* first = head->itemAt(0); first && first->widget()) first->widget()->hide();
    head->insertWidget(0, field);
    field->installEventFilter(this);
    field->setFocus();
    field->selectAll();
    // A press anywhere else in the window ends it, the name kept: focus does not leave for a press on a plain widget.
    renaming = field;
    qApp->installEventFilter(this);
    connect(field, &QObject::destroyed, this, [this] { qApp->removeEventFilter(this); });
    connect(field, &QLineEdit::editingFinished, this, [this, sectionId, field] {
      if (field->property("tlCancelled").toBool()) return;
      field->setProperty("tlCancelled", true);   // editingFinished fires again as focus leaves
      const QString t = field->text().simplified();
      support::ToolbarLayout next = layout;
      for (auto& s : next.sections)
        if (s.id == sectionId && !t.isEmpty()) s.title = t;
      if (next == layout) QTimer::singleShot(0, this, [this] { render(); });
      else commit(next);
    });
  }

  void ToolbarLookBoard::changeEvent(QEvent* e) {
    QWidget::changeEvent(e);
    if (e->type() == QEvent::PaletteChange) QTimer::singleShot(0, this, [this] { render(); });
  }

}  // namespace stencil::gui
