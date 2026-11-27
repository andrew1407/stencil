// The about row the Keyboard Shortcuts and Controls & Shortcuts Info lists end with (addModalAbout,
// modalChrome.hpp): this app's version, the ecosystem, and the source code link with its copy button.
// Browser twin: `.app-about` at the end of `.about-scroll` (browser/css/components/settings/about.css);
// the words are common/config/about.json, the version CMake's project version.
#include "../modalChrome.hpp"
#include "iconMotionTypes.hpp"
#include "iconSet.hpp"
#include "ShimmerOverlay.hpp"

#include <QClipboard>
#include <QDesktopServices>
#include <QFile>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

namespace stencil::gui {

  namespace {
    constexpr int ABOUT_GAP = 14;     // px under the last row's own rule (browser margin-bottom)
    constexpr int ABOUT_ICON = 12;    // px, the chain glyph beside 11px text
    constexpr int COPIED_MS = 1500;   // how long the check stands in for the chain after a copy

    // The link and its copy button take the accent under the pointer or keyboard focus (browser :focus-visible) and
    // nothing else: no sweep, no motion.
    void markHovered(QWidget* w, bool on) {
      w->setProperty("hovered", on);
      w->style()->unpolish(w);
      w->style()->polish(w);
      w->update();
    }

    // One part of the about row, elided to the room its column gets, so it never widens the window.
    class AboutPart : public QLabel {
     public:
      AboutPart(const QString& text, const QString& name, Qt::Alignment align, QWidget* parent) : QLabel(text, parent) {
        setObjectName(name);
        setAlignment(align | Qt::AlignVCenter);
      }
      void makeLink(const QString& target) {
        setProperty("url", target);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);   // an <a>: reached by Tab, opened by Return
      }
      QSize minimumSizeHint() const override { return {0, QLabel::minimumSizeHint().height()}; }

     protected:
      void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setPen(palette().color(foregroundRole()));
        const QRect room = contentsRect();
        p.drawText(room, int(alignment()), fontMetrics().elidedText(text(), Qt::ElideRight, room.width()));
      }
      void enterEvent(QEnterEvent* e) override {
        if (property("url").isValid()) markHovered(this, true);
        QLabel::enterEvent(e);
      }
      void leaveEvent(QEvent* e) override {
        if (property("url").isValid()) markHovered(this, hasFocus());
        QLabel::leaveEvent(e);
      }
      void focusInEvent(QFocusEvent* e) override {
        if (property("url").isValid()) markHovered(this, true);
        QLabel::focusInEvent(e);
      }
      void focusOutEvent(QFocusEvent* e) override {
        if (property("url").isValid()) markHovered(this, underMouse());
        QLabel::focusOutEvent(e);
      }
      void mouseReleaseEvent(QMouseEvent* e) override {
        if (property("url").isValid() && e->button() == Qt::LeftButton && rect().contains(e->position().toPoint())) open();
        QLabel::mouseReleaseEvent(e);
      }
      void keyPressEvent(QKeyEvent* e) override {
        if (property("url").isValid() && (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter)) return open();
        QLabel::keyPressEvent(e);
      }

     private:
      void open() { QDesktopServices::openUrl(QUrl(property("url").toString())); }
    };

    // The flat chain button that copies the repository URL; a check answers the copy for a moment.
    class AboutCopy : public QToolButton {
     public:
      AboutCopy(const QString& target, std::function<void(const QString&, bool)> say, QWidget* parent) : QToolButton(parent) {
        setObjectName(QStringLiteral("modalAboutCopy"));
        setProperty(NO_SHIMMER_PROPERTY, true);
        setProperty(NO_ICON_MOTION_PROPERTY, true);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setToolTip(QStringLiteral("Copy source code link"));
        setFixedSize(ABOUT_ICON + 4, ABOUT_ICON + 4);
        revert->setObjectName(QStringLiteral("modalAboutCopied"));
        revert->setSingleShot(true);
        revert->setInterval(COPIED_MS);   // a second copy restarts it: the check stays its full time
        connect(revert, &QTimer::timeout, this, [this] { mark(QStringLiteral("link"), QStringLiteral("Copy source code link")); });
        connect(this, &QToolButton::clicked, this, [this, target, say] {
          QGuiApplication::clipboard()->setText(target);
          const bool copied = QGuiApplication::clipboard()->text() == target;   // a refused clipboard keeps what it had
          if (say) say(copied ? QStringLiteral("Source code link copied")
                              : QStringLiteral("Copy failed — the system refused the clipboard"), !copied);
          if (!copied) return;
          mark(QStringLiteral("check"), QStringLiteral("Link copied"));
          revert->start();
        });
      }

     protected:
      void enterEvent(QEnterEvent* e) override {
        markHovered(this, true);
        QToolButton::enterEvent(e);
      }
      void leaveEvent(QEvent* e) override {
        markHovered(this, hasFocus());
        QToolButton::leaveEvent(e);
      }
      void focusInEvent(QFocusEvent* e) override {
        markHovered(this, true);
        QToolButton::focusInEvent(e);
      }
      void focusOutEvent(QFocusEvent* e) override {
        markHovered(this, underMouse());
        QToolButton::focusOutEvent(e);
      }
      void keyPressEvent(QKeyEvent* e) override {   // a <button>: Return clicks it, as Space does
        if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) return click();
        QToolButton::keyPressEvent(e);
      }
      void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        QRect box(0, 0, ABOUT_ICON, ABOUT_ICON);
        box.moveCenter(rect().center());
        p.drawPixmap(box, themedIcon(glyph, palette().color(foregroundRole()), ABOUT_ICON).pixmap(ABOUT_ICON, ABOUT_ICON));
      }

     private:
      void mark(const QString& name, const QString& tip) {
        glyph = name;
        setToolTip(tip);
        update();
      }
      QString glyph = QStringLiteral("link");
      QTimer* revert = new QTimer(this);
    };
  }  // namespace

  QWidget* addModalAbout(ModalScrollBody& body, std::function<void(const QString& text, bool fail)> say) {
    QFile file(QStringLiteral(":/config/about.json"));
    const QJsonObject about = file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
    const QString repo = about.value(QStringLiteral("repository")).toString();
    body.layout->addStretch(1);   // a short list leaves the row at the body's bottom edge
    auto* bar = new QWidget(body.content);
    bar->setObjectName(QStringLiteral("modalAboutBar"));
    auto* column = new QVBoxLayout(bar);
    column->setContentsMargins(0, ABOUT_GAP, 0, 0);
    auto* grid = new QGridLayout;
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(12);
    column->addLayout(grid);
    const QString part = QStringLiteral("modalAbout");
    auto* version = new AboutPart(QStringLiteral("v") + QStringLiteral(STENCIL_DESKTOP_VERSION), part, Qt::AlignLeft, bar);
    version->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto* ecosystem = new AboutPart(about.value(QStringLiteral("ecosystem")).toString(), QStringLiteral("modalAboutEco"),
                                    Qt::AlignHCenter, bar);
    auto* source = new QWidget(bar);
    source->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto* sourceRow = new QHBoxLayout(source);
    sourceRow->setContentsMargins(0, 0, 0, 0);
    sourceRow->setSpacing(4);
    sourceRow->addStretch(1);
    auto* link = new AboutPart(QStringLiteral("source code"), QStringLiteral("modalAboutLink"), Qt::AlignRight, source);
    link->makeLink(repo);
    sourceRow->addWidget(link);
    sourceRow->addWidget(new AboutCopy(repo, std::move(say), source));
    // Browser `grid-template-columns: 1fr auto 1fr`: the ecosystem sits at the row's true centre.
    grid->addWidget(version, 0, 0);
    grid->addWidget(ecosystem, 0, 1);
    grid->addWidget(source, 0, 2);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(2, 1);
    body.layout->addWidget(bar);
    return bar;
  }

}  // namespace stencil::gui
