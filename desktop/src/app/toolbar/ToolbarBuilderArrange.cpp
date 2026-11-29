// ToolbarBuilder's Top menu look pass: lays the tool row out by a saved layout. Browser twin: ui/toolbar/arrange.js.
#include "MainWindow.hpp"
#include "ToolbarBuilder.hpp"
#include "../../support/control/WrapRow.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSpinBox>
#include <QToolButton>

namespace stencil::gui {

  namespace {
    QToolButton* buttonFor(QWidget* scope, QAction* a) {
      if (!scope || !a) return nullptr;
      for (QToolButton* b : scope->findChildren<QToolButton*>())
        if (b->defaultAction() == a) return b;
      return nullptr;
    }
    template <typename... T> QList<QWidget*> L(T*... ws) { return {static_cast<QWidget*>(ws)...}; }
    bool isRow(const QWidget* wdg) { return wdg && wdg->property("toolRow").toBool(); }
    // The widget standing in a row for `wdg`: a captioned checkbox's wrapper, say.
    QWidget* slotOf(QWidget* wdg, const QWidget* parking) {
      while (wdg && wdg->parentWidget() && !isRow(wdg->parentWidget()) && wdg->parentWidget() != parking) wdg = wdg->parentWidget();
      return wdg;
    }
    QWidget* rowOf(QWidget* section) {
      for (QWidget* c : section->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly))
        if (isRow(c)) return c;
      return nullptr;
    }
    // Moved without changing whether it is shown: a reparent alone would hide it.
    void moveInto(QWidget* wdg, QWidget* parent, QHBoxLayout* row = nullptr, int at = -1) {
      const bool wasShown = !wdg->isHidden();
      if (QWidget* old = wdg->parentWidget(); old && old->layout()) old->layout()->removeWidget(wdg);
      if (wdg->parentWidget() != parent) wdg->setParent(parent);
      if (row) row->insertWidget(at, wdg, 0, Qt::AlignVCenter);
      wdg->setVisible(wasShown);
    }
  }  // namespace

  QHash<QString, QList<QWidget*>> ToolbarBuilder::toolbarItemWidgets() const {
    QWidget* scope = w.findChild<QToolBar*>("mainToolbar");
    const auto act = [&](QAction* a) {
      QToolButton* b = buttonFor(scope, a);
      if (!b && w.tools.arrange) b = buttonFor(w.tools.arrange->parking, a);
      return QList<QWidget*>{b};
    };
    const auto both = [&](QAction* a, QAction* b) { return act(a) + act(b); };
    return {
      {"saveImage", act(w.acts.saveImage)}, {"copyImage", act(w.acts.copyImage)}, {"shareImage", act(w.acts.shareImage)},
      {"openIn", act(w.acts.openIn)}, {"openImage", L(w.tools.openImageBtn) + act(w.acts.openAnother)},
      {"copyProject", act(w.acts.copyProject)},
      {"description", act(w.acts.description)}, {"keywords", act(w.acts.keywords)}, {"links", act(w.acts.links)},
      {"projects", act(w.acts.projects)}, {"saveProject", act(w.acts.saveProjectFile)}, {"openProject", act(w.acts.openProjectFile)},
      {"liveSync", act(w.acts.stencilLiveSync)}, {"deleteProject", act(w.acts.deleteProjectFile)},
      {"connect", act(w.acts.connect)}, {"pair", act(w.acts.pair)}, {"chat", act(w.acts.chat)},
      {"filter", L(w.tools.imageFilter, w.tools.filterColorBtn)}, {"pageFit", L(w.tools.pageFit, w.tools.pageAnchor, w.tools.cropBtn)},
      {"flip", act(w.acts.flipImage)}, {"rotateLeft", act(w.acts.rotateLeft)}, {"rotateRight", act(w.acts.rotateRight)},
      {"undo", act(w.acts.undo)}, {"redo", act(w.acts.redo)}, {"blankColor", L(w.nameBar.blankColorBtn)},
      {"lineColor", L(w.tools.lineColorBtn)}, {"lineThickness", L(w.tools.lineThickness)}, {"lineStyle", L(w.tools.lineStyle)},
      {"pointColor", L(w.tools.pointColorBtn)}, {"pointSize", L(w.tools.pointSize)},
      {"drawToggle", L(w.tools.startDrawBtn)}, {"drawMode", L(w.tools.drawModeBtn)},
      {"compare", L(w.tools.compareCombo)}, {"showPoints", L(w.tools.showPointsCheck)}, {"showLines", L(w.tools.showLinesCheck)},
      {"clearLines", act(w.acts.clearAll)},
      {"zoom", L(w.tools.zoomFitBtn) + both(w.acts.zoomOut, w.acts.zoomIn) + L(w.zoom)},
      {"pageSize", L(w.units.pageSize)}, {"units", L(w.units.unitCombo, w.units.customGroup)},
      {"formula", L(w.tools.allowFormulas, w.tools.formulaGroup)},
      {"console", act(w.acts.console)}, {"script", act(w.acts.script)}, {"copyLayout", act(w.acts.copyLayout)},
      {"downloadJson", act(w.acts.downloadJson)}, {"uploadJson", act(w.acts.uploadJson)}, {"clearProject", act(w.acts.clearProject)},
      {"incognito", act(w.acts.incognito)}, {"fullscreen", act(w.acts.fullscreen)}, {"theme", act(w.acts.theme)},
      {"shortcuts", act(w.acts.shortcuts)}, {"visuals", act(w.acts.settings)}, {"help", act(w.acts.info)},
    };
  }

  // The first call reads the row as built: which section is which, and what unnamed widget (a caption,
  // the % sign) rides before which item, or after the last one.
  static ToolbarArrangeState& stateFor(QWidget& host, std::unique_ptr<ToolbarArrangeState>& held, WrapRow* wrap,
                                       const QSet<QWidget*>& owned) {
    if (held) return *held;
    held = std::make_unique<ToolbarArrangeState>();
    ToolbarArrangeState& st = *held;
    st.parking = new QWidget(&host);
    st.parking->setObjectName("toolbarParking");
    st.parking->hide();
    for (int i = 0; i < wrap->getFlow()->count(); ++i) {
      QWidget* sec = wrap->getFlow()->itemAt(i)->widget();
      const QLabel* label = sec ? sec->findChild<QLabel*>("sectionLabel") : nullptr;
      if (!label) continue;
      const QString title = label->property("sectionTitle").toString();
      for (const auto& def : support::toolbarCanon().sections)
        if (def.title == title) st.sections.insert(def.id, sec);
      QWidget* row = rowOf(sec);
      QList<QWidget*> pending;
      QWidget* last = nullptr;
      for (int k = 0; row && k < row->layout()->count(); ++k) {
        QWidget* c = row->layout()->itemAt(k)->widget();
        if (!c) continue;
        if (!owned.contains(c)) { pending.push_back(c); continue; }
        st.before[c] += pending;
        pending.clear();
        last = c;
      }
      if (last) st.after[last] += pending;
    }
    return st;
  }

  void ToolbarBuilder::arrangeToolbar(const support::ToolbarLayout& layout) {
    auto* wrap = wrapRowIn(w.findChild<QToolBar*>("mainToolbar"));
    if (!wrap) return;
    const QHash<QString, QList<QWidget*>> parts = toolbarItemWidgets();
    const QWidget* parked = w.tools.arrange ? w.tools.arrange->parking.data() : nullptr;
    QHash<QString, QList<QWidget*>> slotMap;
    QSet<QWidget*> owned;
    for (auto it = parts.begin(); it != parts.end(); ++it)
      for (QWidget* p : it.value())
        if (QWidget* s = p ? slotOf(p, parked) : nullptr; s && !slotMap[it.key()].contains(s)) { slotMap[it.key()].push_back(s); owned.insert(s); }
    ToolbarArrangeState& st = stateFor(w, w.tools.arrange, wrap, owned);

    QList<QWidget*> seps, placed;
    for (QLayoutItem* item; (item = wrap->getFlow()->takeAt(0));) {
      if (QWidget* c = item->widget(); c && c->objectName() == QLatin1String("toolWrapSep")) seps.push_back(c);
      delete item;
    }
    for (const support::ToolbarLayoutSection& sec : layout.sections) {
      QWidget* section = st.sections.value(sec.id);
      if (!section) {
        st.sections.insert(sec.id, section = makeToolSection(sec.title, {}));
        section->setVisible(true);   // a child made after its window shows starts hidden
      }
      if (auto* label = section->findChild<QLabel*>("sectionLabel")) {
        label->setProperty("sectionTitle", sec.title);
        styleSectionCaption(label);
      }
      QWidget* row = rowOf(section);
      auto* lay = qobject_cast<QHBoxLayout*>(row ? row->layout() : nullptr);
      int at = 0;
      for (const support::ToolbarLayoutItem& item : sec.items) {
        for (QWidget* s : slotMap.value(item.id)) {
          const QList<QWidget*> run = st.before.value(s) + QList<QWidget*>{s} + st.after.value(s);
          for (QWidget* c : run) {
            if (item.hidden || sec.hidden || !lay) moveInto(c, st.parking);
            else moveInto(c, row, lay, at++);
          }
        }
      }
      if (sec.hidden || at == 0) { moveInto(section, st.parking); continue; }
      if (!placed.isEmpty()) {
        QWidget* sep = seps.isEmpty() ? makeWrapSeparator(wrap) : seps.takeFirst();
        sep->setVisible(true);
        moveInto(sep, wrap);
        wrap->add(sep);
      }
      moveInto(section, wrap);
      wrap->add(section);
      placed.push_back(section);
    }
    for (QWidget* sep : seps) moveInto(sep, st.parking);
    for (auto it = st.sections.begin(); it != st.sections.end(); ++it)
      if (it.value() && !placed.contains(it.value())) moveInto(it.value(), st.parking);
    wrap->remeasure();
    wrap->updateGeometry();
  }

  void ToolbarBuilder::arrangeSavedToolbar() {
    if (w.tools.arrange ? w.tools.arrange->applied == w.settings.toolbarLayout : w.settings.toolbarLayout.isEmpty()) return;
    arrangeToolbar(support::parseToolbarLayout(w.settings.toolbarLayout));
    if (w.tools.arrange) w.tools.arrange->applied = w.settings.toolbarLayout;
  }

}  // namespace stencil::gui
