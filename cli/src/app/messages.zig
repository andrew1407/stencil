//! The console's user-facing message strings, one named constant each — handlers.zig
//! carries the logic and names the message, not the wording. Same `logo.err/note/print`
//! call shape: tests/pins/*.txt pin what several of these render to, byte for byte.

pub const upload_needs_path = "upload needs a path or URL — e.g. '/upload photo.png' (or copy an image and run a bare '/upload')\n";
pub const source_upload_needs_url = "source-upload needs a URL — e.g. '/source-upload https://example.com'\n";
pub const source_upload_usage = "source-upload takes '<url> [index=0] [format=all] [minW=-1] [maxW=-1] [minH=-1] [maxH=-1]'\n";
pub const scraping = "scraping {s}…\n";
pub const blank_usage = "blank takes '[format] [w h] [color]' (a page format and explicit dims are exclusive) — e.g. '/blank 800 600 white' or '/blank b5 pink'\n";
pub const save_needs_path = "save needs an output path — e.g. '/save out.png' (or a bare '/save' to push to the active server project)\n";
pub const could_not_write_layout = "could not write layout to {s} ({s})\n";
pub const wrote_layout = "wrote {s} (layout)\n";
pub const delete_needs_path = "delete needs a .stencil path — e.g. '/delete project.stencil'\n";
pub const delete_no_urls = "delete only removes local files, not URLs\n";
pub const delete_not_stencil = "delete only removes .stencil project files (got '{s}')\n";
pub const delete_escapes_cwd = "refusing to delete a path that escapes the working directory: '{s}'\n";
pub const could_not_delete = "could not delete {s} ({s})\n";
pub const deleted = "deleted {s}\n";
pub const formulas_state = "formulas {s}: x -> {s}, y -> {s}\n";
pub const formulas_off = "formulas off (expressions kept)\n";
pub const formulas_cleared = "formulas cleared\n";
pub const out_of_memory = "out of memory\n";
pub const invalid_formula = "invalid {c} formula: {s}\n";
pub const formula_usage = "usage: /formula [x|y <expr> | on | off | clear]   (e.g. '/formula x x*2 + 1')\n";
pub const format_custom_needs_dims = "custom takes width + height in cm (0.1–500) — e.g. '/format custom 21 29.7'\n";
pub const format_set_custom = "page format set to custom ({d}×{d}cm)\n";
pub const unknown_page_format = "unknown page format '{s}' — type '/format' to list them\n";
pub const format_takes_one_name = "/format takes one name — e.g. '/format b5' (or '/format custom <w> <h>')\n";
pub const format_set = "page format set to {s} ({d}×{d}cm)\n";
pub const fit_set = "page fit set to {s}{s}{s}\n";
pub const unknown_page_fit = "unknown page fit '{s}' — type '/fit' to list the fits and anchors\n";
pub const unknown_page_anchor = "unknown page anchor '{s}' — type '/fit' to list them\n";

pub const connect_needs_url = "connect needs a server URL — e.g. '/connect http://host:8090 [token]'\n";
pub const already_connected = "already connected to {s}\n";
pub const connected = "connected to {s}\n";
pub const connected_by_link = "connected to {s} ({s})\n";
pub const no_server_connections = "no server connections — use '/connect <url>'\n";
pub const disconnected = "disconnected from {s}\n";
pub const not_connected_to = "not connected to {s}\n";
pub const reconnected_count = "reconnected {d}/{d} server(s)\n";
pub const not_connected_connect_first = "not connected to {s} — '/connect' first\n";
pub const reconnect_failed = "reconnect to {s} failed ({s})\n";
pub const reconnected = "reconnected to {s}\n";
pub const connections_usage = "usage: /connections [admin|session]\n";
pub const no_filtered_connections = "no {s} connections (of {d})\n";
pub const connections_count = "connections ({d}):\n";
pub const projects_on = "projects on {s} ({d}):\n";
pub const projects_across = "projects across {d} servers ({d}):\n";
pub const none_row = "  (none)\n";
pub const fetch_hint = "use '/fetch <name>' to open a project\n";
pub const no_active_server_project = "no active server project — '/fetch <name>' first\n";
pub const project_server_disconnected = "the active project's server is not connected — '/reconnect' first\n";
pub const could_not_read_project_color = "could not read the project colour ({s})\n";
pub const invalid_color_or_clear = "invalid colour '{s}' — give a '#rrggbb' / name, or 'clear'\n";
pub const project_color_cleared = "project colour cleared (neutral grey)\n";
pub const could_not_read_blank_color = "could not read the blank colour ({s})\n";
pub const blank_color_not_blank = "blank colour: (this project is not a blank image)\n";
pub const not_a_blank_project = "this project is not a blank image — nothing to recolour\n";
pub const invalid_color = "invalid colour '{s}' — give a '#rrggbb' / name\n";
pub const description_too_long = "description too long ({d} bytes) — keep it under 2000\n";
pub const project_description_cleared = "project description cleared\n";
pub const project_description_set = "project description set\n";
pub const could_not_set_project_color = "could not set the project colour ({s})\n";
pub const could_not_rename_project = "could not rename the project ({s})\n";
pub const could_not_set_blank_color = "could not set the blank colour ({s})\n";
pub const could_not_set_description = "could not set the description ({s})\n";

pub const keywords_none = "keywords for \"{s}\": (none)\n";
pub const keywords_head = "keywords for \"{s}\":";
pub const could_not_update_keywords = "could not update keywords ({s})\n";
pub const could_not_query_server = "could not query {s} ({s})\n";
pub const no_project_named_anywhere = "no project named \"{s}\" on any connected server\n";
pub const could_not_read_keywords = "could not read keywords for \"{s}\" ({s})\n";
pub const keywords_usage = "usage: /keywords <project>\n";
pub const keywords_search_usage = "usage: /keywords-search <keyword...>\n";
pub const could_not_list_projects = "could not list projects on {s} ({s})\n";
pub const no_keyword_matches = "no projects match those keywords\n";
pub const keywords_edit_usage = "usage: /keywords-{s} <project | [\"a\",\"b\"]> <keyword...>\n";
pub const rename_needs_name = "give a new name — e.g. '/rename MyProject'\n";
pub const renamed = "renamed to \"{s}\"\n";
pub const invalid_duration = "invalid duration '{s}'\n";
pub const expiry_cleared = "expiration cleared — project kept forever\n";
pub const expires = "expires {s}\n";
pub const expire_usage = "usage: /expire <duration> — set when the active server project expires\n";
pub const expire_usage_unit = "  a unit alone (one of it): {s}\n";
pub const expire_usage_count = "  a count + unit (either order): 'days 23' | 'months 3' | '3 weeks'\n";
pub const expire_usage_off = "  keep forever: {s}\n";
pub const could_not_set_expiry = "could not set the project expiry ({s})\n";
pub const color_none = "{s}: (none — neutral grey)\n";
pub const no_connections = "no connections — '/connect <url>' first\n";
pub const fetch_usage = "usage: /fetch <name> [url] — e.g. '/fetch MyProject'\n";
pub const fetch_needs_url = "multiple servers connected — give a URL: '/fetch {s} <url>'\n";
pub const server_lookup_failed = "server lookup failed ({s})\n";
pub const no_project_named_on = "no project named \"{s}\" on {s}\n";
pub const could_not_download_image = "could not download image ({s})\n";
pub const could_not_decode_image = "could not decode server image ({s})\n";
pub const fetched_sync = "fetched \"{s}\" from {s} (sync {s})\n";
pub const sync_usage = "sync takes 'on', 'off', or nothing (to toggle)\n";
pub const sync_state = "sync {s}\n";
pub const sync_no_project = "  (no active server project yet — use '/fetch <name>')\n";
pub const chat_history_cleared = "chat history cleared\n";
pub const chat_file_deleted = "  (server chat file deleted)\n";
pub const chat_usage = "chat takes 'on', 'off', 'show', or 'clear'\n";
pub const chat_state = "chat {s} ({d} saved turns)\n";
pub const chat_on_note = "  saved into the .stencil project on /save; on a server project, readable by everyone it is shared with\n";

pub const script_usage = "usage: /script <directives…>  (';' separates statements, e.g. /script @crop 25%;@filter bw)\n";
pub const script_run_needs_path = "usage: /script-run <file.stc>\n";
pub const script_unreadable = "could not read that script\n";
pub const script_failed = "the script stopped partway — nothing was applied\n";
pub const script_op_unresolved = "the script stopped at op {d} (@{s}): its lengths resolve to nothing on this image, or its layout cannot be read — nothing was applied\n";
pub const script_no_edits = "that script recorded no edit here\n";
pub const script_source_ignored = "/script ignores @source — the ops apply to the loaded image\n";
pub const script_save_ignored = "/script ignores @save — use '/save <path>' to write the result\n";
pub const script_frame_ignored = "/script ignores @frame — the console edits the loaded image\n";
pub const exec_usage = "usage: /exec <action> <args> — actions: crop | rotate | flip | filter | apply (e.g. '/exec rotate 1')\n";
pub const crop_usage = "usage: /crop <spec> [album] — edges x1= x2= y1= y2= with %, px, cm/mm/in (3/4in fractions too), or a bare pixel delta; omit an edge to keep the image bound\n";
pub const crop_usage_example = "       e.g. '/crop x1=10% x2=90% y1=10% y2=90%' (add 'album' to derive a missing axis from the page, landscape)\n";
pub const rotate_usage = "usage: /rotate <int> — quarter-turns: 1 = 90° cw, 2 = 180°, -1 = 90° ccw, 3 = 270° (e.g. '/rotate -1')\n";
pub const layout_refused = "could not read layout '{s}' ({s})\n";
pub const apply_needs_path = "apply needs a path or URL to a layout JSON — e.g. '/apply notes.json'\n";
pub const rotate_needs_int = "rotate needs an integer (quarter-turns), e.g. '/rotate -1'\n";
pub const rotate_full_turn = "rotate {d} is a full turn — no change\n";
pub const unknown_filter = "unknown filter \"{s}\" — 'bw', 'sepia', 'invert', 'contour', 'none', or a colour\n";

pub const reset_done = "reset to original\n";
pub const unknown_theme = "unknown theme '{s}' — type '/theme' to list them, or give a colour like #ff5623\n";
pub const theme_set = "theme set to {s} ({s})\n";
pub const mouse_full_screen_only = "mouse control is only available in --console-full-screen\n";
pub const mouse_usage = "usage: /mouse [on|off] (bare toggles) — off lets you select text\n";
pub const mouse_on = "mouse on — click the logo to theme, drag to select (Ctrl-S copies), wheel to scroll\n";
pub const mouse_off = "mouse off — you can select/copy text natively now; '/mouse on' to re-enable clicks\n";
pub const reveal_full_screen_only = "reveal speed is only available in --console-full-screen\n";
pub const reveal_usage = "usage: /reveal-speed [{d} … {d}] — {d} slowest, {d} instant (default {d})\n";
pub const reveal_instant = "{s} {d} — output appears instantly\n";

pub const eggs_full_screen_only = "that one only works in --console-full-screen\n";
pub const bluescreen_title = "{s}{s} Stencil {s}\n\n";
pub const bluescreen_body =
    \\A fatal exception 0E has occurred at 0028:57E4C11. The current
    \\drawing will not be terminated — nothing is lost.
    \\
    \\*  Type /theverybluescreen again to return to Stencil.
    \\*  Click the logo to restart your colours.
    \\
    \\Press any key to continue _
    \\
;

// The other apps (/browser, /desktop, /desktopsync).
pub const browser_usage = "browser takes '[url] [incognito]' — '{s}' is neither\n";
pub const browser_too_big = "the picture is {d} KiB, too large for a browser launch link ({d} KiB) — '/save x.stencil' and open it there, or push it to a server and run '/browser' again\n";
pub const browser_opened = "opened in the browser at {s}\n";
pub const app_no_opener = "could not start the app ({s}) — set STENCIL_DESKTOP to the desktop binary, or open the file yourself\n";
pub const desktop_usage = "desktop takes '[sync] [incognito]' — '{s}' is neither\n";
pub const desktop_opened = "opened in the desktop app: {s}\n";
pub const desktop_cancelled = "desktop cancelled\n";
pub const desktop_incognito_needs_bin = "incognito for a local file needs STENCIL_DESKTOP=<desktop binary>; opened as a normal project\n";
pub const desktop_links_none = "the desktop app has no linked .stencil file — '/desktopsync <file.stencil>' links one, or '/desktop sync' opens this session there\n";
pub const desktop_links_head = "The desktop app's linked files ('/desktopsync <n>' edits one here too):\n";
pub const desktop_links_row = "  {d}. {s}{s}  {s}\n";
pub const desktop_links_hint = "'/desktopsync off' unlinks\n";
pub const desktopsync_usage = "desktopsync takes '<file.stencil>', a number from the list, or 'off'\n";
pub const desktopsync_no_such_row = "no such row — the list has {d}\n";
pub const desktopsync_linked = "linked to {s} — edits here and in the desktop app meet in that file\n";
pub const desktopsync_unlinked = "unlinked {s}\n";
pub const desktopsync_not_linked = "no linked file — '/desktopsync' lists the desktop's, '/desktop sync' makes one\n";
pub const filelink_gone = "the linked file {s} is gone — unlinked\n";
pub const filelink_conflict = "{s} changed on disk while you edited; your edits are written over it\n";
pub const filelink_reloaded = "↺ took the desktop's change from {s}\n";
pub const filelink_reload_failed = "could not read {s} ({s})\n";

// A launch link (contracts/launch/launch-uri.md): as the one-shot input (main.zig), or pasted at
// /open (console/handlers/apps/inbound.zig).
pub const launch_source_clash = "a launch link names a source of its own — it does not ride with --blank or --source-site\n";
pub const launch_secret_in_query = "launch link: \"{s}\" is ignored in the ?query — put it in the #fragment\n";
pub const launch_bad_value = "launch link: \"{s}\" has an unusable value\n";
pub const launch_bad_json = "launch link: \"{s}\" is not a JSON object\n";
pub const launch_left_out = "launch link: {s} is not something this console sets — left out\n";
pub const launch_nothing = "launch link: nothing this console can open — it names no picture, server, layout or connection\n";
pub const launch_server_needs_connection = "launch link: not connected to {s} — the picture was left out\n";
pub const launch_bad_ref = "launch link: the project's id or name holds a control character — left out\n";
pub const launch_project_needs_server = "launch link: project '{s}' names no server, and this console keeps no local projects — left out\n";
pub const launch_needs_server_project = "launch link: {s} need a fetched server project — left out\n";
pub const launch_llm_secret_dropped = "launch link: the assistant now points at {s} — the {s} held for the old endpoint was dropped\n";

// Direct pairing (contracts/pair/pair-contract.md), console/handlers/pair/.
pub const pair_usage = "usage: /pair host | invite [view|edit] | accept <answer code> | join <invite code> | status | access <guest #> view|edit | remove <guest #> | lead [on|off] | chat [on|off] | stun [url|off] | turn [turn:host[:port] <username>|off] | leave\n";
pub const pair_unavailable = "this build cannot pair over WebRTC — build it with -Dpair (the default)\n";
pub const pair_failed = "pairing: {s}\n";
pub const pair_code_invalid = "invalid pairing code ({s}) — paste the whole code\n";
pub const pair_not_pairing = "not pairing — '/pair host' or '/pair join <invite code>'\n";
pub const pair_hosting = "hosting as \"{s}\" — '/pair invite' makes a code for a guest\n";
pub const pair_shared = "sharing \"{s}\" with your guests\n";
pub const pair_invite_code = "invite code — send it to your guest, then '/pair accept <their answer code>':\n{s}\n";
pub const pair_accepted = "\"{s}\" answered — verification {s} (it must match theirs); connecting…\n";
pub const pair_answer_code = "answer code — send it back to \"{s}\"; verification {s} (it must match theirs):\n{s}\n";
pub const pair_joined = "joined \"{s}\" as {s} — verification {s}; its projects list under '/projects'\n";
pub const pair_access_now = "\"{s}\" made you {s}\n";
pub const pair_join_failed = "couldn't join \"{s}\" — {s}\n";
pub const pair_guest_joined = "\"{s}\" joined as {s} (verification {s})\n";
pub const pair_guest_left = "a guest left — {d} paired now\n";
pub const pair_ended = "pairing ended ({s}) — what you hold stays a plain local picture\n";
pub const pair_ended_cleared = "pairing ended ({s}) — the host's picture was cleared; your own files are untouched\n";
pub const pair_status_idle = "not pairing\n";
pub const pair_status_joining = "joining — waiting for the host to accept your answer code\n";
pub const pair_status_host = "hosting \"{s}\" · {d} guest(s) · {d} invite(s) open · leading {s}\n";
pub const pair_status_guest_row = "  {d}. \"{s}\"  {s}  verification {s}\n";
pub const pair_status_joined = "joined \"{s}\" · {s}\n";
pub const pair_access_set = "guest {d} is now {s}\n";
pub const pair_guest_removed = "removed \"{s}\" — {d} paired now\n";
pub const pair_invite_open = "an invite is still unanswered — '/pair accept <its answer code>' first, or wait for it to expire\n";
pub const pair_use_pair = "{s} is a pairing's address, reached only through '/pair' — it is never connected to as a server\n";
pub const pair_invite_viewer = "its guest joins as a viewer: it can look, not edit\n";
pub const pair_no_such_guest = "no guest {d} — '/pair status' numbers them\n";
pub const pair_follow_ask = "\"{s}\" is editing \"{s}\". Open it here?";
pub const pair_follow_kept = "kept your picture — '/pair status' shows the host; '/projects' lists its projects\n";
pub const pair_lead_state = "leading guests: {s}\n";
pub const pair_stun_state = "STUN for the next pairing: {s}\n";
pub const pair_turn_none = "TURN relay: none\n";
pub const pair_turn_state = "TURN relay {s} as \"{s}\" — held until {s} (password hidden; '/pair turn off' forgets it)\n";
pub const pair_turn_forgotten = "TURN login forgotten\n";
pub const pair_turn_expired = "the TURN login's session time is up — it was dropped\n";
pub const pair_turn_question = "TURN password (input hidden): ";
pub const pair_turn_no_password = "no password entered — the TURN login is unchanged\n";
pub const pair_turn_no_reader = "nothing to read a TURN password from here\n";
pub const pair_turn_too_long = "the TURN password is longer than {d} bytes\n";
pub const pair_turn_bad_address = "a TURN address is turn:<host>[:<port>] — UDP only, no login or ?transport in it\n";
pub const pair_turn_inline = "the TURN password is never typed on the line — '/pair turn <address> <username>' asks for it, hidden\n";
