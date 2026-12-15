#include "ToolbarLookBoard.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QCursor>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QWindow>

// The board's drags, run by the board itself rather than the platform's drag-and-drop, so the closed hand
// stays on for the whole of one and the carried picture follows the pointer: while it runs a dashed gap
// stands where the drop would land (ToolbarLookBoardSlot.cpp). Browser twin: ui/toolbarLook/boardDrag.js.
namespace stencil::gui {

  namespace {
    constexpr int GHOST_SHADOW_PX = 24;   // the lifted picture's shadow (browser .tl-ghost)

    // An item drags itself; anything else on a section — its caption, its gaps, its wrapped rows — drags the section.
    QWidget* dragSourceOf(QWidget* w) {
      if (w && w->objectName() == QLatin1String("tlItem")) return w;
      for (; w; w = w->parentWidget())
        if (w->objectName() == QLatin1String("tlSection")) return w;
      return nullptr;
    }
  }  // namespace

  // A rebuilt row (a drop, a rename, a reset) under a pointer that has not moved is not hovered: Qt enters on a move.
  // The window's own Leave then Enter re-enters what is there, its cursor with it, as the browser's :hover does.
  void ToolbarLookBoard::refreshPointer() {
    QWindow* handle = window()->windowHandle();
    const QPoint global = QCursor::pos();
    QWidget* under = QApplication::widgetAt(global);
    if (ghost || !handle || !under || !isAncestorOf(under) || QGuiApplication::mouseButtons() != Qt::NoButton) return;
    if (under->underMouse()) return;
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(handle, &leave);
    const QPointF local = handle->mapFromGlobal(QPointF(global));
    QEnterEvent enter(local, local, QPointF(global));
    QCoreApplication::sendEvent(handle, &enter);
  }

  ToolbarLookBoard::~ToolbarLookBoard() {
    if (ghost) QApplication::restoreOverrideCursor();
  }

  void ToolbarLookBoard::startDrag(QWidget* source) {
    const bool isItem = source->objectName() == QLatin1String("tlItem");
    dragKind = isItem ? QStringLiteral("item") : QStringLiteral("section");
    dragId = source->property(isItem ? "tlItemId" : "tlSectionId").toString();
    if (auto* b = qobject_cast<QToolButton*>(source)) b->setDown(false);
    grabOffset = pressAt - source->mapToGlobal(QPoint());
    // The carried picture floats over the whole window, never hit by the pointer.
    ghost = new QLabel(window());
    ghost->setPixmap(source->grab());
    ghost->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto* shadow = new QGraphicsDropShadowEffect(ghost);
    shadow->setBlurRadius(GHOST_SHADOW_PX);
    shadow->setOffset(0, 8);
    shadow->setColor(QColor(0, 0, 0, 100));
    ghost->setGraphicsEffect(shadow);
    ghost->adjustSize();
    ghost->show();
    ghost->raise();
    openGap(source, dragKind);   // the carried one leaves its row; a dashed gap holds its place
    pressed = nullptr;
    pressedVia = nullptr;
    QApplication::setOverrideCursor(Qt::ClosedHandCursor);
    grabMouse();
    grabKeyboard();   // Escape puts it back
    followPointer(pressAt);
  }

  void ToolbarLookBoard::followPointer(const QPoint& global) {
    if (!ghost) return;
    ghost->move(ghost->parentWidget()->mapFromGlobal(global - grabOffset));
    if (const std::optional<Spot> spot = spotAt(mapFromGlobal(global), dragKind, dragId)) moveGap(*spot);
  }

  // `drop` lands it where the gap stands; otherwise everything goes back as it was.
  void ToolbarLookBoard::endDrag(bool drop) {
    if (!ghost) return;
    ghost->deleteLater();
    ghost = nullptr;   // first: letting the mouse go may report here again
    releaseMouse();
    releaseKeyboard();
    QApplication::restoreOverrideCursor();
    const std::optional<Spot> spot = drop ? gapSpot() : std::nullopt;
    support::ToolbarLayout next = spot ? layoutFor(*spot, dragKind, dragId) : layout;
    // The locked icon's section always shows, as the stored layout has it: a drop into a left-out one brings it back.
    for (auto& s : next.sections)
      if (std::any_of(s.items.begin(), s.items.end(), [](const auto& it) { return support::isLockedToolbarItem(it.id); })) s.hidden = false;
    if (next == layout) { closeGap(); return; }
    // Moved: the deferred rebuild replaces every widget, so the carried one stays out of sight until then.
    if (gap) gap->hide();
    carried = nullptr;
    commit(next);
  }

  void ToolbarLookBoard::mouseMoveEvent(QMouseEvent* e) {
    if (ghost) followPointer(e->globalPosition().toPoint());
    else QWidget::mouseMoveEvent(e);
  }

  void ToolbarLookBoard::mouseReleaseEvent(QMouseEvent* e) {
    if (ghost && e->button() == Qt::LeftButton) endDrag(true);
    else QWidget::mouseReleaseEvent(e);
  }

  void ToolbarLookBoard::keyPressEvent(QKeyEvent* e) {
    if (ghost && e->key() == Qt::Key_Escape) endDrag(false);
    else QWidget::keyPressEvent(e);
  }

  // Its grab taken, the board hidden or its window left mid-drag: no release follows, so the drag goes back.
  bool ToolbarLookBoard::event(QEvent* e) {
    const QEvent::Type t = e->type();
    if (ghost && (t == QEvent::UngrabMouse || t == QEvent::Hide || t == QEvent::WindowDeactivate)) endDrag(false);
    return QWidget::event(e);
  }

  // What the board watches on its parts, in order; the first that takes the event ends it.
  bool ToolbarLookBoard::eventFilter(QObject* obj, QEvent* event) {
    using Watch = bool (ToolbarLookBoard::*)(QWidget*, QEvent*);
    static constexpr Watch WATCHES[] = {&ToolbarLookBoard::endRenameAway, &ToolbarLookBoard::cancelRename,
                                        &ToolbarLookBoard::passHover, &ToolbarLookBoard::showWholeOnDouble,
                                        &ToolbarLookBoard::trackPointer};
    auto* w = qobject_cast<QWidget*>(obj);
    for (const Watch watch : WATCHES)
      if (w && (this->*watch)(w, event)) return true;
    return QWidget::eventFilter(obj, event);
  }

  // A press anywhere else in the window ends an open rename, the new name kept (editingFinished on focus out).
  bool ToolbarLookBoard::endRenameAway(QWidget* w, QEvent* event) {
    if (!renaming || event->type() != QEvent::MouseButtonPress || w->window() != window() || w == renaming || renaming->isAncestorOf(w)
        || w->property("tlRenameChip").toBool())   // its own ✓/✗ answer it
      return false;
    renaming->clearFocus();
    renaming = nullptr;
    return isAncestorOf(w);   // on the board the press only ends the rename; a button elsewhere still answers
  }

  bool ToolbarLookBoard::cancelRename(QWidget* w, QEvent* event) {
    auto* field = qobject_cast<QLineEdit*>(w);
    if (!field || event->type() != QEvent::KeyPress || static_cast<QKeyEvent*>(event)->key() != Qt::Key_Escape) return false;
    field->setProperty("tlCancelled", true);   // the old name stays; the dialog stays open
    QTimer::singleShot(0, this, [this] { setLayoutData(layout); });
    return true;
  }

  // A section lights its caption wherever on it the pointer is (QSS does not re-style a child on its parent's hover);
  // an item hands its hover to its pointer-less glyph, so the menu's icon motion plays.
  bool ToolbarLookBoard::passHover(QWidget* w, QEvent* event) {
    const bool isEnter = event->type() == QEvent::Enter;
    if ((!isEnter && event->type() != QEvent::Leave) || ghost) return false;
    if (w->objectName() == QLatin1String("tlSection"))
      if (QWidget* title = w->findChild<QWidget*>("tlSectionTitle")) {
        title->setProperty("lit", isEnter);
        title->style()->unpolish(title);
        title->style()->polish(title);
      }
    if (w->objectName() == QLatin1String("tlItem"))
      for (QToolButton* glyph : w->findChildren<QToolButton*>("tlGlyph")) {
        QEnterEvent enter{QPointF(), QPointF(), QPointF()};
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(glyph, isEnter ? static_cast<QEvent*>(&enter) : &leave);
      }
    return false;
  }

  // A double click anywhere on a section shows it and everything in it (its first click already toggled). Taken here,
  // an icon never sees the second press, so it does not toggle again.
  bool ToolbarLookBoard::showWholeOnDouble(QWidget* w, QEvent* event) {
    if (event->type() != QEvent::MouseButtonDblClick || static_cast<QMouseEvent*>(event)->button() != Qt::LeftButton || ghost
        || qobject_cast<QLineEdit*>(w) || w->property("tlHead").toBool())   // a word in the field; a palette's double resets
      return false;
    QWidget* sec = w;
    while (sec && sec->objectName() != QLatin1String("tlSection")) sec = sec->parentWidget();
    if (!sec) return false;
    pressed = nullptr;
    pressedVia = nullptr;
    showWhole(sec->property("tlSectionId").toString());
    return true;
  }

  // A press, a drag once it travels, or a click on a section's own body, which shows or hides it.
  bool ToolbarLookBoard::trackPointer(QWidget* w, QEvent* event) {
    const auto* mouse = dynamic_cast<QMouseEvent*>(event);
    if (!mouse || ghost) return false;
    const QPoint global = mouse->globalPosition().toPoint();
    if (event->type() == QEvent::MouseButtonPress && mouse->button() == Qt::LeftButton) {
      // The innermost widget takes the press; the same press bubbling up to its section is not a new one.
      if (pressedVia && w->isAncestorOf(pressedVia) && pressAt == global) return false;
      pressed = dragSourceOf(w);
      pressedVia = w;
      pressAt = global;
      return false;
    }
    if (event->type() == QEvent::MouseMove && pressed && pressedVia == w && (mouse->buttons() & Qt::LeftButton)
        && (global - pressAt).manhattanLength() >= QApplication::startDragDistance()) {
      startDrag(pressed);
      return true;
    }
    if (event->type() != QEvent::MouseButtonRelease || !pressed) return false;
    // Whichever of its parts reports the release (its caption row, gaps or free space); items and the pencil answer their own.
    const bool isSectionClick = pressed->objectName() == QLatin1String("tlSection") && !qobject_cast<QAbstractButton*>(w)
        && QRect(pressed->mapToGlobal(QPoint()), pressed->size()).contains(global);
    const QString id = isSectionClick ? pressed->property("tlSectionId").toString() : QString();
    pressed = nullptr;
    pressedVia = nullptr;
    if (!id.isEmpty()) toggleSection(id);
    return false;
  }

}  // namespace stencil::gui
