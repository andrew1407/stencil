// ── Markup: the Visuals & Settings modal ────────────────────────────────────
// The searchable rows of visual defaults: accent mount, motion mode, drawing colours.
import { icon } from '../icons.js';
import { MOTION_MODE_LABELS, DRAWING_STYLE_LABELS, MOTION_SPEED, CONSOLE_SPEED } from '../motion/motionPrefs.js';
import { NOTIFY_CHANNEL_LABELS } from '../../core/settings/notifyChannel.js';
import { SILENCE_MS_MIN, SILENCE_MS_MAX } from '../../llm/voice/settings.js';
import { THICKNESS_RANGE, POINT_SIZE_RANGE } from '../../core/settings/limits.js';

export const visualsModalInner = () => `
        <div class="app-modal">
            <div class="settings-header">
                <h2>${icon('palette', { size: 18 })} Visuals &amp; Settings</h2>
                <button class="app-modal-close btn-icon-text" id="visuals-close">${icon('x', { size: 14 })}<span>Close</span></button>
            </div>
            <div class="modal-search-bar">
                <input type="text" id="vs-search" class="modal-search" placeholder="Search settings…">
            </div>
            <div class="settings-body">
                <div class="vs-section">App appearance</div>
                <div class="vs-row"><label>Main theme</label>
                    <div id="vs-accent" class="vs-ctrl"></div>
                </div>
                <div class="vs-row"><label>Appearance</label>
                    <span class="vs-ctrl"><select id="vs-appearance">
                        <option value="system">System (follow the OS)</option>
                        <option value="light">Light</option>
                        <option value="dark">Dark</option>
                    </select></span>
                </div>
                <div class="vs-row"><label for="vs-sync-look" data-title="On: every open tab wears one look — theme, colors, motion, speeds, drawing defaults and the top menu — and follows a change made in any. Off: a change stays in this tab">Sync visuals across tabs</label>
                    <span class="vs-ctrl vs-ctrl-check"><input type="checkbox" id="vs-sync-look"></span>
                </div>
                <div class="vs-section">Motion</div>
                <div class="vs-row"><label for="vs-multi-window" data-title="Keep several windows open side by side: nothing is dimmed or blurred, a click outside closes none, and the app stays usable behind them">Multiple windows</label>
                    <span class="vs-ctrl vs-ctrl-check"><input type="checkbox" id="vs-multi-window"></span>
                </div>
                <div class="vs-row"><label for="vs-hover-preview" data-title="On: resting the pointer on an item of an open list previews it on the image. Off: a click picks it — drag an item onto the image to preview it there, and release to apply">Preview on hover in selectors</label>
                    <span class="vs-ctrl vs-ctrl-check"><input type="checkbox" id="vs-hover-preview"></span>
                </div>
                <div class="vs-row"><label data-title="How a line draws as you add its points">Drawing animation</label>
                    <span class="vs-ctrl"><select id="vs-draw-anim" data-cs-skip>
                        ${DRAWING_STYLE_LABELS.map(([v, label]) => `<option value="${v}">${label}</option>`).join('')}
                    </select></span>
                </div>
                <div class="vs-row"><label>Interface animation</label>
                    <span class="vs-ctrl"><select id="vs-motion-mode" data-cs-skip>
                        ${MOTION_MODE_LABELS.map(([v, label]) => `<option value="${v}">${label}</option>`).join('')}
                    </select></span>
                </div>
                <div class="vs-row"><label>Animation speed</label>
                    <span class="vs-ctrl vs-speed"><input type="number" id="vs-motion-speed-value" class="vs-speed-num" aria-label="Animation speed" min="${MOTION_SPEED.min}" max="${MOTION_SPEED.max}" step="${MOTION_SPEED.step}"><input type="range" id="vs-motion-speed" class="vs-range" min="${MOTION_SPEED.min}" max="${MOTION_SPEED.max}" step="${MOTION_SPEED.step}"></span>
                </div>
                <div class="vs-row"><label data-title="How fast the console reveals what it prints: 1 shows it at once">Console text speed</label>
                    <span class="vs-ctrl vs-speed"><input type="number" id="vs-console-speed-value" class="vs-speed-num" aria-label="Console text speed" min="${CONSOLE_SPEED.min}" max="${CONSOLE_SPEED.max}" step="${CONSOLE_SPEED.step}"><input type="range" id="vs-console-speed" class="vs-range" min="${CONSOLE_SPEED.min}" max="${CONSOLE_SPEED.max}" step="${CONSOLE_SPEED.step}"></span>
                </div>
                <div class="vs-section">Notifications</div>
                <div class="vs-row"><label data-title="In the app: the notice stack in the corner. Browser notifications: the browser's own, shown even when this tab is in the background — asks for permission once">Show notifications</label>
                    <span class="vs-ctrl"><select id="vs-notify-channel">
                        ${NOTIFY_CHANNEL_LABELS.map(([v, label]) => `<option value="${v}">${label}</option>`).join('')}
                    </select></span>
                </div>
                <div class="vs-section">Fullscreen</div>
                <div class="vs-row"><label for="vs-fs-edge-reveal" data-title="On: hovering an edge brings in the tool rows, the points list and an unpinned chat. Off: nothing comes in, and an open chat stays until you close it">Reveal panels at the edges</label>
                    <span class="vs-ctrl vs-ctrl-check"><input type="checkbox" id="vs-fs-edge-reveal"></span>
                </div>
                <div class="vs-section">Pairing</div>
                <div class="vs-row"><label for="vs-pair-access" data-title="What a guest you let in may do until you change it on its row · Viewer: looks at and opens the shared projects · Editor: also edits them">New guests join as</label>
                    <span class="vs-ctrl"><select id="vs-pair-access"><option value="view">Viewer</option><option value="edit">Editor</option></select></span>
                </div>
                <div class="vs-section">Drawing defaults (applied to new lines)</div>
                <div class="vs-row"><label>Line color</label><label class="vs-ctrl vs-color"><input type="color" id="vs-line-color"><span class="vs-hex"></span></label></div>
                <div class="vs-row"><label>Line thickness</label><span class="vs-ctrl"><input type="number" id="vs-thickness" ${THICKNESS_RANGE}></span></div>
                <div class="vs-row"><label>Point size</label><span class="vs-ctrl"><input type="number" id="vs-point" ${POINT_SIZE_RANGE}></span></div>
                <div class="vs-row"><label>Line style</label>
                    <span class="vs-ctrl"><select id="vs-style"><option value="solid">Solid</option><option value="dashed">Dashed</option><option value="dotted">Dotted</option></select></span>
                </div>
                <div class="vs-row"><label>Area fill (new locked areas)</label><label class="vs-ctrl vs-color"><input type="color" id="vs-fill"><span class="vs-hex"></span></label></div>
                <div class="vs-section">Drawing behavior</div>
                <div class="vs-row"><label>Hold-to-draw delay (ms)</label><span class="vs-ctrl"><input type="number" id="vs-hold-delay" min="100" max="3000" step="50"></span></div>
                <div class="vs-section">Voice input</div>
                <div class="vs-row"><label data-title="How long a pause ends what you are saying and sends it — dictation in the chat and the hands-free voice chat both use it">Send after a pause of (ms)</label>
                    <span class="vs-ctrl"><input type="number" id="vs-voice-silence" min="${SILENCE_MS_MIN}" max="${SILENCE_MS_MAX}" step="100"></span></div>
                <div class="vs-section">Highlight styles</div>
                <div class="vs-row"><label>Selected line/point glow</label><label class="vs-ctrl vs-color"><input type="color" id="vs-sel-glow"><span class="vs-hex"></span></label></div>
                <div class="vs-row"><label>Point hover ring</label><label class="vs-ctrl vs-color"><input type="color" id="vs-hover-ring"><span class="vs-hex"></span></label></div>
                <div class="vs-row"><label>Point focus ring</label><label class="vs-ctrl vs-color"><input type="color" id="vs-focus-ring"><span class="vs-hex"></span></label></div>
                <div class="vs-section">Top menu</div>
                <div class="vs-row"><label for="vs-toolbar-look" data-title="Reorder, rename, leave out or regroup the sections and icons of the top menu">Top menu look</label>
                    <span class="vs-ctrl vs-ctrl-end"><button type="button" id="vs-toolbar-look" class="btn-icon-text" data-hk-title="openToolbarLook" data-title="Edit the top menu look">${icon('pencil', { size: 14 })}<span>Edit…</span></button></span></div>
            </div>
            <div class="settings-footer">
                <span class="footer-hint">Changes apply live and are saved automatically.</span>
                <button id="vs-reset" class="btn-icon-text">${icon('rotate-ccw', { size: 14 })}<span>Reset All</span></button>
            </div>
        </div>
    `;
