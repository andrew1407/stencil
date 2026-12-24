#pragma once
// What a skin answers with a yes or a no (browser css/skin/still.css and each skin's chrome.css): the
// motion it stills, the corners it squares, the type it keeps as written. The theme's own answers are the
// defaults; each skin states only what it changes, by name.
namespace stencil::support {

  // windows.css .ctx-item: 14px padding past the 12px arrow slot and its 8px gap.
  inline constexpr int CTX_ROW_RIGHT_PAD_PX = 34;

  struct SkinTraits {
    bool hasRowHoverStep = true;       // a hovered row nudges 2px (HoverSlide, RowHoverSlide)
    bool hasHoverLift = true;          // a hovered control lifts 1px under its glow
    bool hasShimmer = true, hasRowShimmer = true;   // a band of light sweeps a changed control, and a menu's row
    bool hasIconMotion = true;         // the line-art glyphs' hover and click motion
    bool hasKeycapShake = true;        // a tip's keycaps and a menu row's chips shake once
    bool hasMenuKeycapShake = true;    // …a menu row's chips alone (vice/glyphs.css stills its rows, not its tips)
    bool isLogoStill = false;          // the hovered mark grows and glows instead of pulsing
    bool hasLogoGlow = true;           // …with an edge glow while still (aqua magnifies, never glows)
    bool hasIdleCardMotion = true;     // the empty canvas's card blends, lifts, settles and sweeps
    bool hasToastShine = true;         // the aura round a notice
    bool hasChatTail = true;           // a chat bubble's tail
    bool hasSquareCorners = false, hasSquareHandles = false;   // nothing is rounded; …the crop's corner handles too (webcore)
    bool hasOwnChecks = false;         // the skin draws its check and radio, a disabled one too: never the theme's 15px box
    bool hasShoutingCaptions = true;   // a section heading in capitals
    bool isInfoMono = true;            // the info dialog's terms in a monospace face
    bool isLensAllowed = true;         // the theme lens opens (never under a skin, as in the browser)
    bool isInfoInkMuted = true;        // the size readout and the title in the muted grey, else the window's ink
    bool hasGlassToggles = false;      // a lit toggle is glass carrying the ink, not a fill the ink sits on
    bool hasMenuCheckIcons = true;     // a checkable menu row draws its box as an icon (webcore's row is bare)
    bool hasPixelSwatch = false;       // the accent swatch is a square pixel chip with the skin's own ✓ art
    bool hasTileSwatch = false;        // a chosen accent row and the picker's face are tiles of the swatch's colour: no chip
    bool hasShiningSwatch = false;     // an accent chip on a soft drop, the chosen one in a shining white rim
    bool hasAlertSheet = false;        // a notice wears the skin's palette as a sheet (face, ink, frame)
    bool isDisabledIconGreyed = false; // a disabled baked icon is greyed and faded, as the browser's filter
    bool hasNeonGlyphs = false;        // a toolbar glyph is lit in its control's neon whatever its fill (red on danger)
    bool hasLegendTiles = false;       // every key one tile in one ink, whatever its fill (vice tiles.css): the editor's board too
    bool hasSlotPill = false;          // the Controls pill is a lit slot: its chevron and word in the sheet's slot ink
    bool hasLitMark = false;           // the mark is a lit tube: it rises on hover and burns past its box
    bool isGroundSeeThrough = false;   // the empty view and canvas show the card's ground, never a flat fill
    bool hasTranscriptRim = false;     // the chat transcript's margins are a rim its bubbles and tails keep inside
    bool hasPlainChatHeader = false;   // the chat header's title wears the skin's sheet, not its own
    bool hasPickedRowInk = false;      // a picked line row's words take the row's ink
    bool hasConsoleBanner = false;     // the console opens under the machine's banner
    bool hasReverseErrors = false;     // a console error prints in reverse, as the cursor is
    bool hasLowerCaseKeys = false;     // a menu row's keycaps in lower case, as its rows
    bool hasCloseLight = false;        // a window's close is a bare red light, no glyph on it
    bool hasGlassMenus = false;        // a menu in the glass face: its own font measured, 11/14 caps, a 1px icon slack
    bool hasLiftedDarkGlyphs = false;  // on the dark face a chat header glyph is lifted to read (brightness 1.9)
    bool isIncognitoTagInked = false;  // the incognito tag in the window's ink, not the accent
    bool hasTabSweep = true;           // a lit tab is swept by a band of light (never on a neon tube)
    bool hasBevelChrome = false;       // raised and sunken bevels: keycaps, a notice, the idle card, a grip's etched pair
    bool hasGlassChrome = false;       // gel lozenges: keycaps, the scrollbars, a kebab tile, the drop target's gel edge
    bool hasNeonTiles = false;         // a tile is dark in a neon tube: a kebab, a row's glow, a notice, a drop target
    bool hasPresetAccent = false;      // the pointer frame and a lit thumb take the chosen preset, not Highlight
    bool hasHaloedGlyphs = false;      // the skin's baked glyphs carry their own light halo on a highlighted row
    bool isMenuColumnTight = true;     // a menu's icon column is tightened to the label (the skin keeps Qt's)
    bool hasPlainDangerRow = false;    // a danger row keeps the menu's ink; the gel bar marks it under the pointer
    int dangerRowWashPct = 0;          // > 0: a plain danger row hovers in the danger at this %, fading out to the right
    bool hasGlyphClose = false;        // a window's close is a bare ✕ glyph, no word
    bool hasBandToast = false;         // a notice is a sheer black band
    bool hasWholeRowPick = false;      // a picked point row is marked whole, its # cell and bin included
    bool hasPickedRowRing = true;      // a picked point row is outlined (the skin marks it with its fill alone)
    bool isEmptyRowWashed = false;     // the empty list's row wears the hovered row's wash
    bool hasHeavyEmptyMessage = false; // the empty list's message in heavy lower case
    bool hasCompactHeaderTiles = false;   // a card's retry is the chat header's compact 34 x 23 tile
    double pillGlyphLift = 0;          // > 0: the Controls pill shows the skin's chevron-up glyph, lifted this many px
    int chatRetryEdgePx = 0;           // a card's retry as the browser's .chat-hbtn square, its glyph 14; 0 = the desktop's 30
    bool isMarkArtClipped = false;     // the mark's art is clipped to its tile (its floor's rays run past Qt's SVG)
    bool isWrapperClipped = false;     // the folding toolbar is clipped to the framed box (the browser's overflow: hidden)
    bool hasForgedDrawOn = false;      // a draw-on part of a filled emblem is wiped into view, not dashed
    double hintLetterSpacingPx = 0;    // the drop hint's letter spacing
    int menuCurrentNudgePx = 0;        // a hovered menu row's caps step right and stay, instead of shaking
    int menuRightPadPx = 0;            // a menu row's right padding; 0: the theme's (gui::MENU_ITEM_RIGHT_PAD_PX)
    int hintLiftPx = 0;                // px the drop hint's caps and bulb ride up
    int markRiseMs = 0;                // the mark's rise under the pointer, ms; 0: the theme's own
    int markBreathMs = 0;              // > 0: the hovered mark's glow breathes on this loop, ms (paintMarkHover)
    int toastRadiusPx = 6;             // a plain notice's corner
    unsigned chatScrimArgb = 0x80000000;   // the backdrop under the narrow window's chat modal
    int pagePadPx = 0;                 // the editor's inset from the window outside fullscreen (browser .container padding)
    int controlsPadX = 0;              // the toolbar row's own side and bottom inset while the page is inset (.controls)
    int controlsPadBottom = 0;
    double logoHoverScale = 1.08;      // the mark's grow while hovered and still
    int fieldTextMarginPx = 2;         // a spin box's text margin past its QSS 8px and the edit's own 2px: the browser's 12px
    int accentMenuInsetPx = 8;         // the accent popover's padding (browser .logo-accent-menu)
    int menuIconPadPx = 11;            // a menu label's inset past its icon column (.ctx-item gap 8 past the glyph)
    int menuKeyGapPx = 20;             // .ctx-item's 8px gap and .ctx-hotkey's 10px pad, less the 13.5px face Qt draws at 14
    int menuKeyRowLiftPx = 11;         // px a keyed row's face grows past the icon: the browser's 37px row round a .tip-key
    bool hasInkedMenuJoiners = false;  // a menu key's "+" in the menu's ink, a tip's muted
    int menuKeyDropPx = 0;             // a menu row's caps sit this far below its middle
    int chatCtaGapPx = 0;              // air over the chat card's call to action, past the card's gap
    int chatPanelRadiusPx = 10;        // the floating chat's corners (browser #chat-panel border-radius)
    char16_t bullet = u'●';            // the connection lamp
  };

  inline constexpr SkinTraits DEFAULT_TRAITS{};

  constexpr SkinTraits webcoreTraits() {
    SkinTraits t;
    t.menuKeyRowLiftPx = 6, t.menuKeyGapPx = 22, t.menuRightPadPx = 26;
    t.hasIconMotion = false, t.hasRowShimmer = false;   // webcore/menus.css: its rows stand still
    t.hasKeycapShake = false;
    t.isLogoStill = true;
    t.hasToastShine = false;
    t.hasChatTail = false;
    t.hasSquareCorners = true, t.hasSquareHandles = true, t.hasOwnChecks = true;
    t.hasShoutingCaptions = false;
    t.isInfoMono = false;
    t.isLensAllowed = false;
    t.isInfoInkMuted = false;
    t.hasMenuCheckIcons = false;
    t.hasPixelSwatch = true;
    t.hasPlainChatHeader = true;
    t.hasPickedRowInk = true;
    t.fieldTextMarginPx = 0;           // fields.qss 4px + the edit's 2px: the browser's 6px
    t.accentMenuInsetPx = 3;
    t.bullet = u'■';
    t.isIncognitoTagInked = true;
    t.menuCurrentNudgePx = 3;          // overlays.css .ctx-item:hover padding 14 → 17px
    t.chatScrimArgb = 0x40000000;
    t.hasBevelChrome = true;
    t.hasPresetAccent = true;
    t.hasHaloedGlyphs = true;
    t.isMenuColumnTight = false;
    t.hasGlyphClose = true;
    t.hasPickedRowRing = false;
    t.isEmptyRowWashed = true;
    t.chatPanelRadiusPx = 0;
    return t;
  }

  constexpr SkinTraits aquaTraits() {
    SkinTraits t;
    t.menuKeyRowLiftPx = 0, t.menuKeyGapPx = 16, t.menuRightPadPx = 36;   // 11px caps in the 22px row, 38px off the edge
    t.hasRowHoverStep = false;
    t.menuIconPadPx = 9;    // the 13px glass row: its label 11px past the glyph, as menus.css .ctx-item
    t.hasHoverLift = false, t.fieldTextMarginPx = 0;   // fields.qss pads the browser's 12px itself
    t.hasShimmer = false;
    t.hasIconMotion = false;
    t.hasKeycapShake = false;
    t.isLogoStill = true;
    t.hasLogoGlow = false;
    t.hasIdleCardMotion = false;
    t.hasShoutingCaptions = false;
    t.isInfoMono = false;
    t.isLensAllowed = false;
    t.isInfoInkMuted = false;
    t.hasGlassToggles = true;
    t.hasAlertSheet = true;
    t.isDisabledIconGreyed = true;
    t.logoHoverScale = 1.15;
    t.hasCloseLight = true;
    t.hasGlassMenus = true;
    t.hasLiftedDarkGlyphs = true;      // windows.css brightness(1.9)
    t.chatScrimArgb = 0x2e00143c;
    t.hasGlassChrome = true, t.hasOwnChecks = true;
    t.hasPlainDangerRow = true;
    return t;
  }

  // Not still (browser data-skin-still is webcore's and aqua's): its glyphs mime as the browser's do, a pose
  // moving a part in all three of its neon layers at once; only the lens and the mark's hover change.
  constexpr SkinTraits retrowaveTraits() {
    SkinTraits t;
    t.menuIconPadPx = 10;            // its menu's 2px tube frame: the label one in
    t.isLogoStill = true;
    t.isLensAllowed = false;
    t.isInfoInkMuted = false;   // tokens.css --project-name-fg and --text-info: the ink
    t.logoHoverScale = 1.1;   // backdrop.css .app-logo-wrap.logo-hover: scale(1.1), its tube burning bright
    t.hasNeonGlyphs = true;   // tiles.css: every .ic in --rw-c, the danger buttons' --danger
    t.hasLitMark = true;
    t.pagePadPx = 20;         // the page's own 20px round the framed boxes (layout .container)
    t.controlsPadX = 23;      // with the bar's 6px: the wrapper's 13.5 and .controls' 15 (QSS pads a QToolBar evenly)
    t.controlsPadBottom = 28; // the panel's 12, the wrapper's 9.5 and its 12px gap below, less the bar's 6
    t.hasTabSweep = false;
    t.hintLiftPx = 2;         // the tall neon caps and the bulb ride up to share the words' middle (backdrop.css .drop-hint)
    t.hasNeonTiles = true;
    t.isMarkArtClipped = true;
    return t;
  }

  // Not still either (browser vice/toggle.js declares no `still`): only its glyphs stand (glyphs.css), nothing sweeps a tile
  // (tiles.css), the mark tips and glows instead of pulsing (ground.css) and a notice is a sheer band (windows.css).
  constexpr SkinTraits viceTraits() {
    SkinTraits t;
    t.menuKeyGapPx = 18, t.menuKeyRowLiftPx = 0;   // its 33px rows already hold a key
    t.hasLegendTiles = true, t.hasOwnChecks = true;
    t.hasShimmer = false;
    t.hasIconMotion = false;
    t.hasRowHoverStep = false;       // glyphs.css: a list, menu or context row stands still under the pointer
    t.hasMenuKeycapShake = false;
    t.isLogoStill = true;
    t.hasToastShine = false;
    t.hasShoutingCaptions = false;   // ground.css: heavy pink lower case
    t.isLensAllowed = false;
    t.isInfoInkMuted = false;        // the size is the HUD's money green
    t.isDisabledIconGreyed = true;   // glyphs.css: a dead tile's sheen goes grey
    t.hasLitMark = true;
    t.isGroundSeeThrough = true;     // ground.css: the camo card shows through the view and an empty canvas
    t.hasTranscriptRim = true;
    t.hasPlainChatHeader = true;
    t.hasPickedRowInk = true;
    t.hasConsoleBanner = true;
    t.hasReverseErrors = true;
    t.hasLowerCaseKeys = true;       // windows.css .ctx-hotkey
    t.menuIconPadPx = 9;             // the heavy face: a label's ink 7px past its check box's, 8 past a glyph's, as the browser's
    t.menuKeyDropPx = 2;             // heavy caps ride 3px over the label's baseline centred; the browser's sit 1px over
    t.chatCtaGapPx = 10;             // cards.css .chat-config-cta margin-top 6 in the card's 8px gap
    t.logoHoverScale = 1.1;          // ground.css .app-logo-wrap.logo-hover: scale(1.1)
    t.pagePadPx = 12;                // round the trapezoid cards, their slants clear of the window's edge
    t.controlsPadX = 18;             // the card's leans (16 and 9) and its 8px
    t.controlsPadBottom = 30;        // the foot's 30px rise (--vc-cut-b) under the controls
    t.menuRightPadPx = CTX_ROW_RIGHT_PAD_PX;
    t.markRiseMs = 180;              // ground.css: transform 0.18s ease-out
    t.toastRadiusPx = 0;             // windows.css: the help box's band has no corner
    t.hasBandToast = true;
    t.hasWholeRowPick = true;
    t.hasHeavyEmptyMessage = true;
    t.hasCompactHeaderTiles = true;
    t.hintLetterSpacingPx = 0.78;    // ground.css: letter-spacing .06em of 13px
    t.isWrapperClipped = true;
    t.chatPanelRadiusPx = 0;
    return t;
  }

  inline constexpr SkinTraits WEBCORE_TRAITS = webcoreTraits();
  inline constexpr SkinTraits AQUA_TRAITS = aquaTraits();
  inline constexpr SkinTraits RETROWAVE_TRAITS = retrowaveTraits();
  inline constexpr SkinTraits VICE_TRAITS = viceTraits();

}  // namespace stencil::support
