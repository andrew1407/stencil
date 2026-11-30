// The Visuals window's small rows: a speed row (number box + slider over one motion pref) and voice
// input's one knob here, Send-after-pause (ms). Language is fixed to English — change it only via
// stencil.voiceInputLanguage (console/settingsFacade.js).
import { loadVoiceSettings, saveVoiceSettings, clampSilenceMs, SILENCE_MS_DEFAULT } from '../../llm/voice/settings.js';
import { loadToolbarLayout, saveToolbarLayout, isDefaultToolbarLayout } from '../../core/settings/toolbarLayout.js';
import { TOOLBAR_ITEM_IDS } from '../toolbar/arrange.js';

// The slider applies live and the box on change, both through the shared motion setter.
export const wireSpeedRow = ({ range, number, key, app }) => {
  // The bar fills to its thumb (the scrub's --scrub-fill).
  const paint = (v) => {
    range.value = v;
    number.value = Number(v).toFixed(2);
    range.style.setProperty('--scrub-fill', `${((v - range.min) / (range.max - range.min)) * 100}%`);
  };
  range.addEventListener('input', () => paint(app.settings.setMotion(key, range.value)[key]));
  number.addEventListener('change', () => paint(app.settings.setMotion(key, number.value)[key]));
  return { paint };
};

export const wireVoiceSilenceRow = () => {
  const el = document.getElementById('vs-voice-silence');
  el.addEventListener('change', e => {
    e.target.value = clampSilenceMs(e.target.value);
    saveVoiceSettings({ ...loadVoiceSettings(), silenceMs: e.target.value });
  });
  return {
    populate: () => { el.value = loadVoiceSettings().silenceMs; },
    isDefault: () => Number(loadVoiceSettings().silenceMs) === SILENCE_MS_DEFAULT,
    reset: () => saveVoiceSettings({ ...loadVoiceSettings(), silenceMs: SILENCE_MS_DEFAULT }),
  };
};

// Top menu look ▸ Edit… opens its own window over this one (ui/toolbarLook/modal.js).
export const wireToolbarLookRow = (root) => {
  const btn = root.querySelector('#vs-toolbar-look');
  btn?.addEventListener('click', () => document.querySelector('stencil-toolbar-look-modal')?.open(btn));
  // Reset All puts the toolbar back too; an untouched one is not re-announced to its watchers.
  const isDefault = () => isDefaultToolbarLayout(loadToolbarLayout(TOOLBAR_ITEM_IDS), TOOLBAR_ITEM_IDS);
  return { populate: () => {}, isDefault, reset: () => { if (!isDefault()) saveToolbarLayout(null, TOOLBAR_ITEM_IDS); } };
};
