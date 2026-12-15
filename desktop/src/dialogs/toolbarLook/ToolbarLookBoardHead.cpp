#include "ToolbarLookBoard.hpp"
#include "iconSet.hpp"
#include "theme.hpp"
#include "../../support/control/dblReset.hpp"
#include "../../support/control/reveal/controlReveal.hpp"
#include "../../support/modal/modalReveal.hpp"
#include "../../support/sheets/solidBorders.hpp"
#include "../../support/sheets/windowSheets.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"

#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QStyle>
#include <QTimer>
#include <QToolButton>

// A section's head on the Top menu look board: its caption, the pencil, the title's colour and its reset, and the
// rename field with its ✓/✗ (the projects' own name editor). Browser twin: ui/toolbarLook/boardHead.js.
namespace stencil::gui {

  namespace {
    constexpr int HEAD_GLYPH = 14;

    // The caption's type, in the section's own colour when it has one (browser .tl-sec-title's inline colour); a
    // skin's light round it (retrowave/glow.cpp) reads the same `sectionColor`.
    void inkCaption(QLabel* title, const QString& color) {
      const support::SkinLookStrategy::CaptionLook look = support::skinLook().captionLook();
      const double pt = look.px * 72.0 / title->logicalDpiY();
      title->setProperty("sectionColor", color);
      title->setStyleSheet(support::solidSheet(support::sectionCaptionSheet(pt, look.heavy, look.weight, color)));
    }

    QColor chipInk(const QWidget* w) { return onAccentInk(w->palette().color(QPalette::Highlight)); }

    // The menu's own name square (QToolButton[nameAffordance]): the accent fill, its ink on it.
    QToolButton* headChip(QWidget* header, const char* name, const char* glyph, const QString& tip) {
      auto* b = new QToolButton(header);
      b->setObjectName(QLatin1String(name));
      b->setProperty("tlHead", true);
      b->setIcon(themedIcon(QLatin1String(glyph), chipInk(header), HEAD_GLYPH));
      b->setToolTip(tip);
      b->setCursor(Qt::PointingHandCursor);
      return b;
    }

    QToolButton* headChipOf(QWidget* frame, const char* name) { return frame->findChild<QToolButton*>(QLatin1String(name)); }
  }  // namespace

  QWidget* ToolbarLookBoard::buildHead(const support::ToolbarLayoutSection& sec, QWidget* frame) {
    auto* header = new QWidget(frame);
    header->installEventFilter(this);
    auto* head = new QHBoxLayout(header);
    head->setContentsMargins(0, 0, 0, 0);
    head->setSpacing(4);
    // The menu's own caption (browser .tl-sec-title): sized to its words, no hover of its own, struck through when left out.
    const support::SkinLookStrategy::CaptionLook look = support::skinLook().captionLook();
    auto* title = new QLabel(look.upper ? sec.title.toUpper() : sec.title, header);
    title->setObjectName("tlSectionTitle");
    title->setTextFormat(Qt::PlainText);
    title->setAttribute(Qt::WA_TransparentForMouseEvents);
    inkCaption(title, sec.color);
    QFont caps = title->font();
    caps.setLetterSpacing(QFont::AbsoluteSpacing, look.spacing);
    caps.setCapitalization(look.lower ? QFont::AllLowercase : QFont::MixedCase);
    caps.setStrikeOut(sec.hidden);
    title->setFont(caps);
    auto* pencil = headChip(header, "tlRename", "pencil", tr("Rename section"));
    pencil->setAccessibleName(tr("Rename %1").arg(sec.title));
    connect(pencil, &QToolButton::clicked, this, [this, id = sec.id, header] { rename(id, header); });
    auto* palette = headChip(header, "tlColor", "palette", tr("Title color — double-click for the default"));
    palette->setAccessibleName(tr("Color of %1").arg(sec.title));
    support::wireColorChip(palette, [this, id = sec.id, palette] { pickColor(id, palette); }, [this, id = sec.id] { recolor(id, {}); });
    auto* reset = headChip(header, "tlColorReset", "rotate-ccw", tr("Default title color"));
    reset->setAccessibleName(tr("Default color for %1").arg(sec.title));
    reset->setVisible(!sec.color.isEmpty());
    connect(reset, &QToolButton::clicked, this, [this, id = sec.id] { recolor(id, {}); });
    // Left out, it is not renamed or recoloured: its head's clicks are the section's.
    for (QToolButton* b : {pencil, palette, reset}) b->setAttribute(Qt::WA_TransparentForMouseEvents, sec.hidden);
    head->addWidget(title);
    head->addWidget(pencil);
    head->addWidget(palette);
    head->addWidget(reset);
    head->addStretch(1);
    return header;
  }

  // In place, never a rebuild: the reset chip comes or goes in the motion in force.
  void ToolbarLookBoard::recolor(const QString& sectionId, const QString& color) {
    const support::ToolbarLayout next = support::colorToolbarSection(layout, sectionId, color);
    const bool isSame = next == layout;
    layout = next;
    const support::ToolbarLayoutSection* sec = sectionData(sectionId);
    for (QWidget* frame : sec ? findChildren<QWidget*>("tlSection") : QList<QWidget*>()) {
      if (frame->property("tlSectionId").toString() != sectionId) continue;
      if (auto* title = frame->findChild<QLabel*>("tlSectionTitle")) inkCaption(title, sec->color);
      if (QToolButton* reset = headChipOf(frame, "tlColorReset"); reset && reset->isVisibleTo(frame) == sec->color.isEmpty())
        revealControls(reset, !sec->color.isEmpty());
    }
    if (!isSame) emit changed(layout);
  }

  // The picker tries each colour on the caption alone; a cancel puts the stored one back.
  void ToolbarLookBoard::pickColor(const QString& sectionId, QWidget* chip) {
    const support::ToolbarLayoutSection* sec = sectionData(sectionId);
    QLabel* title = chip->parentWidget()->findChild<QLabel*>("tlSectionTitle");
    if (!sec || !title) return;
    const QColor from = sec->color.isEmpty() ? title->palette().color(QPalette::WindowText) : QColor(sec->color);
    QPointer<QLabel> guard(title);
    const QColor picked = support::pickColorAnimated(from, window(), tr("Section title color"), chip, QRect(),
        [guard](const QColor& c) { if (guard) inkCaption(guard, c.name()); });
    const support::ToolbarLayoutSection* stored = sectionData(sectionId);   // looked up again: the picker ran a loop
    const QString color = picked.isValid() ? picked.name() : stored ? stored->color : QString();
    // The picker's close flies into this row under its fading backdrop: the reset chip comes or goes after, not unseen
    // beneath it (user report). ms: the close flight (modal CLOSE_MS 360) and a beat past it.
    const int pickerGoneMs = support::motionReduced() ? 0 : support::motionMs(420);
    QTimer::singleShot(pickerGoneMs, this, [this, sectionId, color] { recolor(sectionId, color); });
  }

  // The caption and its chips give way to a field and its ✓/✗: ✓ only for a changed name that is not empty, Enter = ✓,
  // Escape or ✗ drop it, a press away keeps a name that is one.
  void ToolbarLookBoard::rename(const QString& sectionId, QWidget* header) {
    const support::ToolbarLayoutSection* sec = sectionData(sectionId);
    if (!sec || sec->hidden) return;   // a left-out section is not renamed
    const QString was = sec->title;
    auto* head = static_cast<QHBoxLayout*>(header->layout());
    // The field takes the caption's place at the chips' height (dialogs.qss) and the section keeps its width: nothing
    // moves. The rebuild that ends the rename lets go of it.
    if (QWidget* frame = header->parentWidget()) frame->setFixedWidth(frame->width());
    for (QWidget* w : header->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) w->hide();
    auto* field = new QLineEdit(was, header);
    field->setObjectName("tlRenameField");
    field->setMaxLength(support::toolbarCanon().titleMaxLength);
    field->setAccessibleName(tr("Section name"));
    auto* ok = headChip(header, "tlRenameOk", "check", tr("Save name (Enter)"));
    auto* cancel = headChip(header, "tlRenameCancel", "x", tr("Cancel (Esc)"));
    for (QToolButton* b : {ok, cancel}) {
      b->setProperty("tlRenameChip", true);
      b->setFocusPolicy(Qt::NoFocus);   // the field keeps the caret while its ✓/✗ are pressed
      b->hide();
    }
    field->setMinimumWidth(0);
    head->insertWidget(0, field, 1);
    head->setStretch(head->count() - 1, 0);   // the trailing stretch gives its room to the field
    head->insertWidget(1, ok);
    head->insertWidget(2, cancel);
    revealControls(ok, true);
    revealControls(cancel, true);
    field->installEventFilter(this);
    field->show();   // a child laid into a shown header appears a turn later, and a hidden one takes no focus
    // A press on ✓/✗ gives click focus to their nearest ancestor that takes it: the head, which hands it back to the field.
    header->setFocusPolicy(Qt::ClickFocus);
    header->setFocusProxy(field);
    field->setFocus();
    field->selectAll();
    const auto typed = [field] { return field->text().simplified(); };
    const auto revalidate = [field, ok, typed, was] {
      const QString t = typed();
      ok->setEnabled(!t.isEmpty() && t != was);
      ok->setToolTip(t.isEmpty() ? tr("A section needs a name") : t == was ? tr("No change") : tr("Save name (Enter)"));
      field->setProperty("invalid", t.isEmpty());
      field->style()->unpolish(field);
      field->style()->polish(field);
    };
    revalidate();
    connect(field, &QLineEdit::textChanged, field, revalidate);
    // A press anywhere else in the window ends it, the name kept: focus does not leave for a press on a plain widget.
    renaming = field;
    qApp->installEventFilter(this);
    connect(field, &QObject::destroyed, this, [this] { qApp->removeEventFilter(this); });
    const auto finish = [this, sectionId, field, typed](bool keep) {
      field->setProperty("tlCancelled", true);   // editingFinished fires again as focus leaves
      const QString t = keep ? typed() : QString();
      support::ToolbarLayout next = layout;
      for (auto& s : next.sections)
        if (s.id == sectionId && !t.isEmpty()) s.title = t;
      if (next == layout) QTimer::singleShot(0, this, [this] { render(); });
      else commit(next);
    };
    connect(field, &QLineEdit::editingFinished, this, [field, typed, finish] {
      if (field->property("tlCancelled").toBool()) return;
      if (typed().isEmpty() && field->hasFocus()) return;   // Enter on an empty name: ✓ is dim, the field stays
      finish(true);
    });
    connect(ok, &QToolButton::clicked, this, [finish] { finish(true); });
    connect(cancel, &QToolButton::clicked, this, [finish] { finish(false); });
  }

}  // namespace stencil::gui
