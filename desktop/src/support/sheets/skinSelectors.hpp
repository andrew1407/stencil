#pragma once
// The selector lists two or more skin overlays share word for word (resources/qss/<skin>/), each a %TOKEN% the
// overlay names in its place and skinOverlay (skin/skinSheet.hpp) fills; a list one skin words apart stays in its file.
#include <QHash>
#include <QString>

namespace stencil::support {

  inline const QHash<QString, QString>& skinSelectorTokens() {
    static const QHash<QString, QString> lists{
        {"%SCRIPT_FIELDS%",
          "QPlainTextEdit#scriptText, QPlainTextEdit#scriptMenuText, QPlainTextEdit#scriptText:focus, QPlainTextEdit#scriptMenuText:focus,\n"
          "      QPlainTextEdit#scriptText:hover, QPlainTextEdit#scriptMenuText:hover"},
        {"%FIELDS_FOCUS%",
          "QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:editable:focus, QPlainTextEdit:focus,\n"
          "      QTextEdit:focus"},
        {"%CHECK_MARKS%",
          "QCheckBox::indicator, QListWidget#projectsList::indicator, QListWidget#pairShareList::indicator"},
        {"%CHECK_MARKS_ON%",
          "QCheckBox::indicator:checked, QListWidget#projectsList::indicator:checked, QListWidget#pairShareList::indicator:checked"},
        {"%SLIDER_GROOVES%",
          "QSlider::groove:horizontal, QSlider#oiFrameScrub::groove:horizontal, QSlider#motionSpeedSlider::groove:horizontal, QSlider#consoleSpeedSlider::groove:horizontal"},
        {"%SLIDER_FILLS%",
          "QSlider::sub-page:horizontal, QSlider#oiFrameScrub::sub-page:horizontal, QSlider#motionSpeedSlider::sub-page:horizontal, QSlider#consoleSpeedSlider::sub-page:horizontal"},
        {"%SLIDER_KNOBS%",
          "QSlider::handle:horizontal, QSlider#oiFrameScrub::handle:horizontal, QSlider#motionSpeedSlider::handle:horizontal, QSlider#consoleSpeedSlider::handle:horizontal"},
        {"%SLIDER_KNOBS_HOT%",
          "QSlider::handle:horizontal:hover, QSlider#oiFrameScrub::handle:horizontal:hover, QSlider#motionSpeedSlider::handle:horizontal:hover, QSlider#consoleSpeedSlider::handle:horizontal:hover"},
        {"%TILES%",
          "QToolButton, QToolButton:pressed, QToolButton[zoomFit=\"true\"], QToolButton#controlsPill, QToolButton#drawFaceBtn,\n"
          "      QToolButton[nameAffordance=\"true\"], QToolButton[chatAccent=\"true\"], QToolButton[toolFill=\"accent\"],\n"
          "      QToolButton[drawToggle=\"idle\"], QToolButton[toolGhostBox=\"true\"], QPushButton, QPushButton:pressed,\n"
          "      QPushButton[modalDangerGhost=\"true\"], QPushButton[accentCta=\"true\"], QPushButton[successCta=\"true\"], QPushButton#chatSuggestChip, QPushButton#oiChooseBtn, QPushButton#cropLandscapeBtn,\n"
          "      QWidget#selectedLineCard QPushButton#selectedLineDeselect,\n"
          "      QComboBox:!editable, QCheckBox#formulaPill"},
        {"%TILES_CHOSEN%",
          "QToolButton:checked, QToolButton[drawToggle=\"on\"], QToolButton[toolGhostBox=\"true\"]:checked, QCheckBox#formulaPill:checked,\n"
          "      QPushButton[primaryCta=\"true\"]"},
        {"%TILES_HOT%",
          "QToolButton:hover, QToolButton[toolGhostBox=\"true\"]:hover, QToolButton[nameAffordance=\"true\"]:hover,\n"
          "      QToolButton[chatAccent=\"true\"]:hover, QToolButton[drawToggle=\"idle\"]:hover, QPushButton:hover,\n"
          "      QPushButton[accentCta=\"true\"]:hover, QPushButton[successCta=\"true\"]:hover, QWidget#selectedLineCard QPushButton#selectedLineDeselect:hover,\n"
          "      QComboBox:!editable:hover, QCheckBox#formulaPill:hover, QToolButton#controlsPill:hover, QToolButton#controlsPill:pressed"},
        {"%TILES_DEAD%",
          "QToolButton:disabled, QToolButton:checked:disabled, QToolButton[toolFill=\"accent\"]:disabled, QToolButton[toolFill=\"danger\"]:disabled,\n"
          "      QToolButton[drawToggle=\"idle\"]:disabled, QToolButton[drawToggle=\"on\"]:disabled, QToolButton[toolGhostBox=\"true\"]:disabled,\n"
          "      QToolButton[nameAffordance=\"true\"]:disabled, QToolButton[chatAccent=\"true\"]:disabled, QPushButton:disabled,\n"
          "      QPushButton[accentCta=\"true\"]:disabled, QPushButton[successCta=\"true\"]:disabled, QPushButton#dangerButton:disabled,\n"
          "      QPushButton[dangerCta=\"true\"]:disabled, QComboBox:!editable:disabled, QToolButton#drawFaceBtn:disabled"},
        {"%LIST_FIELDS_FOCUS%",
          "QLineEdit#keywordsInput:focus, QPlainTextEdit#chatMenuInput:focus, QLineEdit#projectsRenameEdit:focus,\n"
          "      QLineEdit#searchComboSearch:focus"},
        {"%NEON_TOOLS%",
          "QToolButton, QToolButton:pressed, QToolButton:checked, QToolButton:disabled, QToolButton:checked:disabled,\n"
          "      QToolButton[zoomFit=\"true\"], QToolButton#controlsPill, QToolButton#controlsPill:pressed, QToolButton#drawFaceBtn,\n"
          "      QToolButton[nameAffordance=\"true\"], QToolButton[nameAffordance=\"true\"]:pressed, QToolButton[nameAffordance=\"true\"][open=\"true\"],\n"
          "      QToolButton[nameAffordance=\"true\"]:disabled, QToolButton[chatAccent=\"true\"], QToolButton[chatAccent=\"true\"]:pressed,\n"
          "      QToolButton[chatAccent=\"true\"]:disabled, QToolButton[toolFill=\"accent\"], QToolButton[toolFill=\"accent\"]:pressed,\n"
          "      QToolButton[toolFill=\"danger\"], QToolButton[toolFill=\"danger\"]:pressed, QToolButton[toolFill=\"accent\"]:disabled,\n"
          "      QToolButton[toolFill=\"danger\"]:disabled, QToolButton[drawToggle=\"idle\"], QToolButton[drawToggle=\"idle\"]:pressed,\n"
          "      QToolButton[drawToggle=\"on\"], QToolButton[drawToggle=\"on\"]:pressed, QToolButton[drawToggle=\"idle\"]:disabled,\n"
          "      QToolButton[drawToggle=\"on\"]:disabled, QToolButton[toolGhostBox=\"true\"], QToolButton[toolGhostBox=\"true\"]:pressed,\n"
          "      QToolButton[toolGhostBox=\"true\"]:checked, QToolButton[toolGhostBox=\"true\"]:disabled,\n"
          "      QToolButton[toolGhostBox=\"true\"]:checked:disabled"},
        {"%NEON_PUSHES%",
          "QPushButton, QPushButton:pressed, QPushButton[accentCta=\"true\"], QPushButton:disabled,\n"
          "      QPushButton[accentCta=\"true\"]:disabled, QPushButton[successCta=\"true\"], QPushButton[successCta=\"true\"]:disabled,\n"
          "      QPushButton#dangerButton, QPushButton[dangerCta=\"true\"], QPushButton#dangerButton:disabled,\n"
          "      QPushButton[dangerCta=\"true\"]:disabled, QPushButton[primaryCta=\"true\"], QPushButton[modalDangerGhost=\"true\"],\n"
          "      QPushButton#chatSuggestChip, QPushButton#oiChooseBtn, QPushButton#cropLandscapeBtn"},
        {"%NEON_DEAD%",
          "QToolButton:disabled, QPushButton:disabled, QPushButton[accentCta=\"true\"]:disabled, QPushButton[successCta=\"true\"]:disabled,\n"
          "      QPushButton#dangerButton:disabled, QPushButton[dangerCta=\"true\"]:disabled, QToolButton[toolFill=\"accent\"]:disabled,\n"
          "      QToolButton[toolFill=\"danger\"]:disabled, QToolButton[drawToggle=\"idle\"]:disabled, QToolButton#drawFaceBtn:disabled"}};
    return lists;
  }

}  // namespace stencil::support
