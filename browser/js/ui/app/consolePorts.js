// The view capabilities the window.stencil facade drives: the motion prefs its settings read, the
// window shell's close, the chat bubbles' side, the logo shows and the CLI mode. index.js (the
// composition root) hands them to `createStencil(app, consolePorts)`, so console/ names no ui/ module.
import { motionPrefs, MOTION_MODES, DRAWING_STYLES } from '../motion/motionPrefs.js';
import { lookSynced } from '../../core/settings/tabLook.js';
import { setLookSync } from '../bindings/lookFollow.js';
import { closeOpenModal } from '../base.js';
import { chatSide, setChatSide, applyChatSide, CHAT_SIDE_SWAPPED } from '../chat/layoutPrefs.js';
import { SHOW_NAMES } from '../logo/stageRules.js';
import { activateShow, showActive, setShow } from '../logo/stageTrigger.js';
import { closeLogoStage, markOrigin } from '../logo/stage.js';
import { enterCliMode, exitCliMode } from '../cli/mode.js';

export const consolePorts = Object.freeze({
  motionPrefs, MOTION_MODES, DRAWING_STYLES, closeOpenModal, lookSynced, setLookSync,
  chatSide, setChatSide, applyChatSide, CHAT_SIDE_SWAPPED,
  SHOW_NAMES, activateShow, showActive, setShow, closeLogoStage, markOrigin, enterCliMode, exitCliMode,
});
