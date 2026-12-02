#pragma once
#include <QHash>
#include <QList>
#include <QString>
#include <functional>

#include "toolbarLayout.hpp"

class QAction;
class QHBoxLayout;
class QLabel;
class QToolButton;
class QToolBar;
class QWidget;

namespace stencil::gui {

  class MainWindow;

  // A section's caption in the skin's dress: the browser's spaced capitals, or aqua's plain 11px
  // bold (css/aqua/chrome.css .ctrl-section-label). Re-run on every skin change.
  void styleSectionCaption(QLabel* label);

  // Builds the editor's toolbar rows (browser toolbar.js) into the window's ToolbarControls and
  // wires each control to the window. Runs once, from the constructor.
  class ToolbarBuilder {
   public:
    explicit ToolbarBuilder(MainWindow& w) : w(w) {}

    void buildToolbar();
    // Call order preserves the addToolBar/addToolBarBreak row sequencing.
    void buildMainToolbar();
    void buildHeaderRow();
    void buildLogoStage();
    void buildToolSectionsRow();
    void buildFormulaFields();
    void buildPageFitCombos();
    QToolBar* toolRow() const;
    QWidget* makeToolSection(const QString& title, const QList<QAction*>& actions,
                             const QList<QWidget*>& extras = {}, const QList<QWidget*>& leading = {});
    void buildProjectNameGroup(QToolBar* bar);
    // The "?" comes or goes by its slot's width, the name beside it sliding (browser toolbar.js slideHint).
    void slideStatusHint(bool show);
    void wireShareButtonMenu();
    void buildNameCopyChip(QHBoxLayout* nameLay, const std::function<void(QToolButton*)>& sizeToRow);
    void buildPageFormulaToolbar();
    void buildStyleToolbar();
    void buildDrawViewToolbar();
    void buildImageInfoBar();
    // What dragging an icon does (app/drag): only the chat, dialog, canvas and zoom icons drag.
    void buildIconDrags();

    bool sectionButtonVisible(QAction* act, QToolButton* btn) const;

    // Visuals ▸ Top menu look (ToolbarBuilderArrange.cpp; browser ui/toolbar/arrange.js): the real widgets
    // move, an excluded one waits in a hidden holder. Each item's widgets in moving order; null where not built.
    QHash<QString, QList<QWidget*>> toolbarItemWidgets() const;
    void arrangeToolbar(const support::ToolbarLayout& layout);
    // The stored layout, when it differs from the one last laid out; an untouched toolbar is left exactly as built.
    void arrangeSavedToolbar();

   private:
    MainWindow& w;
  };

}  // namespace stencil::gui
