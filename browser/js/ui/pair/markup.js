// The Pairing window's markup: the status band (verification code, peers, Disconnect), then the
// Host, Join and Advanced (STUN address) tabs on Open Image's strip. Wired by ui/pair/modal.js.
import { icon } from '../icons.js';

const status = () => `
                <div class="pair-status" id="pair-status-band" style="display:none">
                    <div class="pair-status-line"><span id="pair-status">Not paired</span>
                        <span class="pair-status-end">
                            <span class="pair-verify" id="pair-verify-wrap" hidden data-title="Verification code — the host's Pairing window shows these same eight digits beside this device. If they differ, someone is between you: disconnect.">Code <strong id="pair-verify"></strong></span>
                            <button id="pair-leave" class="danger btn-icon-text" data-title="End the pairing · A host keeps its projects; a guest keeps only what it made its own">${icon('x', { size: 14 })}<span>Disconnect</span></button>
                        </span>
                    </div>
                </div>`;

const hostPanel = () => `
                <div class="pair-panel" data-panel="host">
                    <label class="vs-inline-check pair-follow" data-title="Every guest opens what this editor opens, and clears when it clears; what it opens is shared"><input type="checkbox" id="pair-follow" checked> Guests follow my editor</label>
                    <label class="vs-inline-check pair-follow" data-title="One assistant chat for this editor and every guest: each guest sees this editor's chat, what it already holds too, and its own chat is set aside; this editor's assistant answers everyone. A viewer may ask, but not change anything"><input type="checkbox" id="pair-chat-share"> Share the assistant chat</label>
                    <div class="pair-section-row" id="pair-guests-head" hidden>
                        <button type="button" class="pair-fold" id="pair-guests-fold" aria-expanded="true" aria-controls="pair-guests">${icon('chevron-down', { size: 14 })}<span class="vs-section">Connected guests</span><span class="pair-share-count" id="pair-guests-count"></span></button>
                    </div>
                    <ul class="pair-guest-list" id="pair-guests" hidden></ul>
                    <div class="pair-section-row">
                        <button type="button" class="pair-fold" id="pair-share-fold" aria-expanded="true" aria-controls="pair-share-list">${icon('chevron-down', { size: 14 })}<span class="vs-section">Projects to share</span><span class="pair-share-count" id="pair-share-count"></span></button>
                        <button type="button" id="pair-share-all" class="btn-icon-text" data-title="Tick every project, or untick them all" data-disabled-reason="No saved projects to tick">${icon('check', { size: 14 })}<span>Select all</span></button>
                    </div>
                    <div class="pair-share-list" id="pair-share-list"><!-- filled by JS --></div>
                    <div class="pair-actions" id="pair-host-actions">
                        <button id="pair-host-start" class="btn-icon-text" data-title="Share the ticked projects with the guests you let in">${icon('peers', { size: 14 })}<span>Start hosting</span></button>
                    </div>
                    <div class="pair-section-row">
                        <button type="button" class="pair-fold" id="pair-tabs-fold" aria-expanded="true" aria-controls="pair-tabs">${icon('chevron-down', { size: 14 })}<span class="vs-section">Tabs in this browser</span><span class="pair-share-count" id="pair-tabs-count"></span></button>
                        <button id="pair-tabs-refresh" class="btn-icon-text" data-title="Look for other Stencil tabs of this browser">${icon('refresh', { size: 14 })}<span>Refresh</span></button>
                    </div>
                    <ul class="pair-tabs-list" id="pair-tabs"><li class="pair-empty">No other tabs found</li></ul>
                    <div class="pair-section-row">
                        <div class="vs-section">Guests by code</div>
                        <button id="pair-invite-new" class="btn-icon-text" data-title="Make an invite code and copy it — send it to the other Stencil" data-disabled-reason="No room for another guest; cancel an invite first">${icon('plus', { size: 14 })}<span>New invite</span></button>
                    </div>
                    <div class="pair-invites" id="pair-invites"><!-- one card per open invite, filled by JS --></div>
                </div>`;

const joinPanel = () => `
                <div class="pair-panel" data-panel="join" style="display:none">
                    <input type="text" id="pair-offer-in" class="pair-field pair-code" placeholder="Paste the host's invite code" aria-label="Invite code" autocomplete="off" spellcheck="false">
                    <div class="pair-actions">
                        <button id="pair-join" class="btn-icon-text" data-title="Answer the invite — then send the answer code back">${icon('link', { size: 14 })}<span>Join</span></button>
                        <button id="pair-offer-paste" class="btn-icon-text" data-title="Paste the host's invite code from the clipboard">${icon('paste', { size: 14 })}<span>Paste</span></button>
                    </div>
                    <div class="pair-answer-out" id="pair-answer-wrap" style="display:none">
                        <p class="pair-note">Send this answer back to the host:</p>
                        <input type="text" id="pair-answer-out" class="pair-field pair-code" readonly aria-label="Answer code">
                        <div class="pair-actions">
                            <button id="pair-answer-copy" class="btn-icon-text" data-title="Copy the answer code">${icon('copy', { size: 14 })}<span>Copy answer code</span></button>
                            <button id="pair-join-cancel" class="btn-icon-text danger" data-title="Stop waiting for the host">${icon('x', { size: 14 })}<span>Cancel</span></button>
                        </div>
                    </div>
                </div>`;

const advancedPanel = () => `
                <div class="pair-panel" data-panel="advanced" style="display:none">
                    <input type="text" id="pair-stun" class="pair-field" placeholder="STUN address, e.g. stun:stun.example.org:3478" aria-label="STUN address">
                    <p class="pair-note">Empty: the same machine and the same network only. A STUN address lets two networks meet; it learns both addresses.</p>
                    <div class="pair-section-row">
                        <div class="vs-section">TURN relay</div>
                        <button id="pair-turn-forget" class="btn-icon-text" data-title="Forget the relay's login now" data-disabled-reason="No relay login is held">${icon('trash', { size: 14 })}<span>Forget</span></button>
                    </div>
                    <input type="text" id="pair-turn" class="pair-field" placeholder="TURN address, e.g. turn:turn.example.org:3478" aria-label="TURN address" autocomplete="off" spellcheck="false">
                    <div class="pair-turn-login">
                        <input type="text" id="pair-turn-user" class="pair-field" placeholder="Username" aria-label="TURN username" autocomplete="off" spellcheck="false">
                        <input type="password" id="pair-turn-pass" class="pair-field" placeholder="Password" aria-label="TURN password" autocomplete="new-password">
                    </div>
                    <p class="pair-note">Only when nothing direct gets through: a relay you run or rent carries the pairing, still encrypted end to end. Held for this session only; never saved, never sent to the other side.</p>
                </div>`;

export const pairModalInner = () => `
        <div class="app-modal pair-modal">
            <div class="settings-header">
                <h2>${icon('peers', { size: 18 })} Pairing</h2>
                <button class="app-modal-close btn-icon-text" id="pair-close">${icon('x', { size: 14 })}<span>Close</span></button>
            </div>
            <div class="settings-body" data-panel-scope>
${status()}
                <stencil-tabs active-class="is-active" style="display:contents">
                <div class="oi-tabs" role="tablist">
                    <button class="oi-tab is-active" data-tab="host" role="tab" type="button" data-title="Share projects and let guests in">${icon('server', { size: 14 })}<span>Host</span></button>
                    <button class="oi-tab" data-tab="join" role="tab" type="button" data-title="Join a host with its invite code">${icon('link', { size: 14 })}<span>Join</span></button>
                    <button class="oi-tab" data-tab="advanced" role="tab" type="button" data-title="A STUN address, to pair across networks">${icon('gear', { size: 14 })}<span>Advanced</span></button>
                </div>
                </stencil-tabs>
${hostPanel()}
${joinPanel()}
${advancedPanel()}
            </div>
            <div class="settings-footer">
                <span class="footer-hint">Pairing connects two Stencils directly, no server between — on this machine or this network.</span>
            </div>
        </div>
    `;
