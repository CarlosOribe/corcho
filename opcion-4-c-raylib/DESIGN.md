---
name: Corcho
description: A native spatial idea board with one quiet docked shell and four complete board worlds.
colors:
  cuaderno-paper: "#fbfcfe"
  cuaderno-grid: "#dde5f2"
  cuaderno-ballpoint: "#1f3a8a"
  cuaderno-card: "#ffffff"
  cuaderno-card-edge: "#c9d6ea"
  cuaderno-text: "#3b4660"
  cuaderno-ui-text: "#1d2a4a"
  cuaderno-ui-border: "#d5deec"
  cuaderno-highlighter: "#ffde0099"
  cuaderno-red-ink: "#d8343f"
  cuaderno-green-ink: "#1f8a4c"
  cuaderno-tab-yellow: "#ffe14d"
  cuaderno-tab-pink: "#f59bb0"
  cuaderno-tab-green: "#7fd3a3"
  cuaderno-tab-blue: "#8fb8f2"
  cuaderno-tab-grey: "#b9c4d8"
  metro-enamel: "#0f1b3d"
  metro-dots: "#1a2a55"
  metro-board-text: "#c7cde0"
  metro-porcelain: "#f4f1e8"
  metro-plaque-text: "#1a2547"
  metro-bar: "#0a1430"
  metro-ui-text: "#eef0f6"
  metro-ui-border: "#22325f"
  metro-line-red: "#e0362c"
  metro-line-blue: "#2c62d6"
  metro-line-amber: "#f2a900"
  metro-line-green: "#1f9d55"
  metro-line-grey: "#8b93ad"
  suiza-paper: "#f2f2ef"
  suiza-dots: "#c2c2bb"
  suiza-black: "#141414"
  suiza-reversed-text: "#f4f4f0"
  suiza-yellow: "#f5c400"
  suiza-red: "#e2231a"
  suiza-blue: "#1d4fd8"
  suiza-white: "#ffffff"
  lienzo-canvas: "#f5f6f8"
  lienzo-dots: "#cfd3da"
  lienzo-ink: "#1f2328"
  lienzo-surface: "#ffffff"
  lienzo-hairline: "#10182814"
  lienzo-ui-border: "#e1e4e8"
  lienzo-blue: "#3b6cf6"
  lienzo-thread: "#8c959f"
  lienzo-red: "#d1453b"
  lienzo-green: "#1f9d55"
  lienzo-amber: "#d97706"
  lienzo-note-yellow: "#fff4a8"
  lienzo-note-pink: "#ffd8e4"
  lienzo-note-green: "#d2f3df"
  lienzo-note-blue: "#d6e6ff"
  tooltip-ink: "#18181bf0"
  danger: "#e5484d"
typography:
  wordmark:
    fontFamily: "Inter"
    fontSize: "13px"
    fontWeight: 800
  chrome-strong:
    fontFamily: "Inter"
    fontSize: "13px"
    fontWeight: 600
  chrome:
    fontFamily: "Inter"
    fontSize: "13px"
    fontWeight: 500
  chrome-readout:
    fontFamily: "Inter"
    fontSize: "12px"
    fontWeight: 500
  chrome-heading:
    fontFamily: "Inter"
    fontSize: "11px"
    fontWeight: 600
  chrome-note:
    fontFamily: "Inter"
    fontSize: "11px"
    fontWeight: 400
  card-body:
    fontFamily: "Inter"
    fontSize: "13px"
    fontWeight: 400
    lineHeight: 1.45
  card-title-cuaderno:
    fontFamily: "Caveat"
    fontSize: "27px"
    fontWeight: 700
    lineHeight: 1.1
  card-title-metro:
    fontFamily: "Inter"
    fontSize: "16px"
    fontWeight: 800
    lineHeight: 1.1
  card-title-suiza:
    fontFamily: "Inter"
    fontSize: "19px"
    fontWeight: 800
    lineHeight: 1.1
  card-title-lienzo:
    fontFamily: "Inter"
    fontSize: "15px"
    fontWeight: 700
    lineHeight: 1.1
  thread-label-hand:
    fontFamily: "Caveat"
    fontSize: "17px"
    fontWeight: 700
  thread-label:
    fontFamily: "Inter"
    fontSize: "11.5px"
    fontWeight: 600
rounded:
  square: "0px"
  tab: "3px"
  card-cuaderno: "3px"
  card-lienzo: "6px"
  card-metro: "7px"
  control-sm: "6px"
  control: "7px"
  panel-sm: "8px"
  panel: "10px"
spacing:
  gap: "6px"
  inset: "10px"
  margin: "12px"
  card-x: "14px"
  card-top: "18px"
  card-bottom: "10px"
  grid-cuaderno: "20px"
  grid-lienzo: "22px"
  grid-suiza: "24px"
  grid-metro: "40px"
components:
  top-bar:
    backgroundColor: "{colors.cuaderno-card}"
    textColor: "{colors.cuaderno-ui-text}"
    typography: "{typography.chrome}"
    height: "48px"
  button-primary:
    backgroundColor: "{colors.cuaderno-ballpoint}"
    textColor: "{colors.cuaderno-card}"
    typography: "{typography.chrome-strong}"
    rounded: "{rounded.control}"
    height: "30px"
    padding: "0 12px 0 26px"
  button-default:
    textColor: "{colors.cuaderno-ui-text}"
    typography: "{typography.chrome}"
    rounded: "{rounded.control}"
    height: "30px"
  button-segment-on:
    backgroundColor: "{colors.cuaderno-ballpoint}"
    textColor: "{colors.cuaderno-card}"
    typography: "{typography.chrome-strong}"
    rounded: "{rounded.control-sm}"
    height: "30px"
    padding: "0 10px"
  input-search:
    textColor: "{colors.cuaderno-ui-text}"
    typography: "{typography.chrome}"
    rounded: "{rounded.control}"
    height: "30px"
    padding: "0 10px 0 30px"
  menu-item:
    textColor: "{colors.cuaderno-ui-text}"
    typography: "{typography.chrome}"
    rounded: "{rounded.control-sm}"
    height: "30px"
    padding: "0 10px"
  menu:
    backgroundColor: "{colors.cuaderno-card}"
    rounded: "{rounded.panel}"
    width: "300px"
  tooltip:
    backgroundColor: "{colors.tooltip-ink}"
    textColor: "{colors.cuaderno-card}"
    typography: "{typography.chrome-readout}"
    rounded: "{rounded.control-sm}"
    height: "26px"
    padding: "6px 9px"
  card-cuaderno:
    backgroundColor: "{colors.cuaderno-card}"
    textColor: "{colors.cuaderno-text}"
    typography: "{typography.card-body}"
    rounded: "{rounded.card-cuaderno}"
    padding: "18px 14px 10px"
  card-metro:
    backgroundColor: "{colors.metro-porcelain}"
    textColor: "{colors.metro-plaque-text}"
    typography: "{typography.card-body}"
    rounded: "{rounded.card-metro}"
    padding: "18px 14px 10px"
  card-suiza:
    backgroundColor: "{colors.suiza-yellow}"
    textColor: "{colors.suiza-black}"
    typography: "{typography.card-body}"
    rounded: "{rounded.square}"
    padding: "18px 14px 10px"
  card-lienzo:
    backgroundColor: "{colors.lienzo-note-yellow}"
    textColor: "{colors.lienzo-ink}"
    typography: "{typography.card-body}"
    rounded: "{rounded.card-lienzo}"
    padding: "18px 14px 10px"
---

# Design System: Corcho

## Overview

**Creative North Star: "One Quiet Desk, Four Papers"**

Corcho is one shell and four boards. The shell is a slim bar docked at the top plus a few small floating panels. Its geometry, type and behaviour are the same in every world. Each board world is complete in its own right: it sets the board surface, the card material, the pins, the thread colours and the thread geometry. When the user switches worlds, the shell keeps its shape and only takes on the new palette. Square worlds also lose their corners and shadows.

The canvas is the work, so the chrome stays quiet. Controls are 30px tall and set in Inter at one working size. Weight carries the hierarchy, not size. Nothing in the shell competes with the cards: there is no hint strip, no debug readout and no decorative chrome. Technical facts (fps, the vault folder, the shortcuts) live one click away in the overflow menu. The contextual bar appears at the bottom centre only while something is selected.

Every visual choice also costs draw calls. Depth comes from a handful of stacked translucent rectangles, never from blur. At far zoom a card falls back to a plain coloured rectangle, and all of it redraws only when there is input. The worlds are tied to their stored ids for file compatibility: Cuaderno `corcho`, Metro `pizarra`, Suiza `papel`, Lienzo `neon`, Corcho `tablero-corcho`.

**Corcho (fifth world, added later):** a real corkboard. The board is cork #b5844f with a fixed speckle tile (three layers of 0.3–1.9px dark and light specks) and a warm vignette. Cards are pastel paper notes (#fff3a3, #ffc9d6, #c7efcf, #cfe2ff, #fbfaf5) with Caveat 700/27 titles, a slight tilt, a folded corner and the layered paper shadow. Pins are red #c81d25 with a drop shadow. Threads are red wool #b3121c, 2.4px, with a shadow, hung as curves. The shell is warm paper (#fbf6ec, border #e2d5bd), its accent is pin red #a3161d, and selection is amber #ffb703 at 3px. It reuses the SH_PAPER, foldedCorner, tilt, pinShadow, threadShadow and vignette paths.

**Key Characteristics:**
- One docked 48px top bar, shared by all four worlds; only its palette changes.
- Four complete board worlds, each with its own thread geometry: hanging curve, 45° metro routing, orthogonal elbows.
- Chrome sits at 13px Inter and is ranked by weight (500 / 600 / 800).
- Thread kind reads by line form in every world, not by colour alone.
- Immediate-mode drawing: no transitions, hover is a 7% wash of the text colour, and far zoom drops to plain rectangles.

## Colors

Each world is a closed palette held as data in `src/theme.c`. The shell borrows four roles from the active world: surface, text, border and accent.

### Primary
- **Ballpoint Blue** (cuaderno-ballpoint): Cuaderno's single ink. It colours card titles, pins, default threads, zone titles, thread labels and the shell accent (the primary "Idea" button and the active segment).
- **Signal Amber** (metro-line-amber): Metro's shell accent and its selection colour, and also one of its five line colours. Text on it is Enamel Navy.
- **Swiss Black** (suiza-black): Suiza's ink, border, pin, thread and shell accent all at once. Text on it is Swiss Paper.
- **Canvas Blue** (lienzo-blue): Lienzo's accent, pin and selection, and the colour of its "depende" threads.

### Secondary
- **Card palettes** (five per world, chosen per card): Cuaderno's protruding index tabs (tab-yellow, tab-pink, tab-green, tab-blue, tab-grey) sit on white cards. Metro's line colours (line-red, line-blue, line-amber, line-green, line-grey) become the 3px plaque border on porcelain. Suiza's flat blocks (yellow, red, black, blue, white) fill the whole card. Lienzo's pastel notes (note-yellow, note-pink, note-green, note-blue, surface) fill the card. The same five colours tint zones: 16% fill for saturated colours, 55% fill with a board-text dashed border for pale ones.

### Tertiary
- **Thread kind inks**: each world maps the five kinds (relación, causa, depende, apoya, contradice) to colours. Cuaderno uses ballpoint, red-ink, ballpoint, green-ink, red-ink. Metro uses line-grey, red, blue, green, amber. Lienzo uses thread grey, red, blue, green, amber. Suiza uses black for all five.
- **Danger** (danger at 85%): fills a board's delete button only while it is armed for the second click.

### Neutral
- **Cuaderno**: Paper (board and thread-label fill) ruled by Grid lines every 20px. White cards (also the shell surface) with a Card Edge hairline. Card text and shell text are both navy (cuaderno-text, cuaderno-ui-text), and the shell border is cuaderno-ui-border.
- **Metro**: Enamel Navy board with Dots every 40px. Board-written text (zone names) in metro-board-text. Porcelain plaques carry Plaque Text. The shell sits on the darker Metro Bar with near-white UI text and a Ui Border.
- **Suiza**: Swiss Paper board, which is also the shell surface, with Dots every 24px. Black hairlines. Reversed Text goes on any card fill whose luminance is below 110.
- **Lienzo**: Canvas board with Dots every 22px. White surface for the shell and labels. Ink for all text. Cards get an 8% Hairline border, and the shell gets Ui Border.
- **Tooltip Ink** (tooltip-ink): the tooltip fill on light worlds. On Metro the tooltip inverts to UI text on UI surface.
- Muted text is always the world's own text colour with alpha applied (cards 62–80%, shell 60–74%), never a separate grey.

### Named Rules
**The Shell Borrows Four Roles Rule.** The shell takes only its surface, text, border and accent from the world. Its geometry, type and layout never change between worlds.
## Typography

**Display Font:** Caveat 600/700, embedded. Used only by Cuaderno for card titles, zone titles and thread labels.
**Body Font:** Inter 400–800, embedded. Used for every chrome element and for every card body.

**Character:** The chrome is plain Inter that reads like a tool. Each world chooses its own card title voice: handwriting in Cuaderno, a heavy sign-face in Metro and Suiza, and a calm 700 in Lienzo.

### Hierarchy
- **Wordmark** (Inter 800, 13px): the "Corcho" name at the left of the bar.
- **Chrome strong** (Inter 600, 13px): primary and active buttons, the current board name, the theme segments, contextual bar titles, the current menu item.
- **Chrome** (Inter 500, 13px): buttons, menu items, text fields.
- **Chrome readout** (Inter 500, 12px): tooltips, the zoom percentage, the status line, the thread kind buttons.
- **Chrome heading / note** (Inter 600 / 400, 11px): menu group headings in sentence case, and right-aligned menu notes.
- **Card title** (one per world): Cuaderno uses Caveat 700 at 27px, Metro Inter 800 at 16px, Suiza Inter 800 at 19px, and Lienzo Inter 700 at 15px. All have a 1.1 line height. Título cards scale the title ×1.9 (line height 1.05) and centre it. Mini cards scale it ×0.78.
- **Card body** (Inter 400, 13px, line height 1.45): Markdown body. Mini cards scale it ×0.92.
- **Zone title**: the world's title face at 26px for Caveat or 20px for Inter, written on the board in board text colour.
- **Thread label**: Caveat 700 at 17px where the world writes by hand, otherwise Inter 600 at 11.5px.

### Named Rules
**The One Size, Ranked by Weight Rule.** Chrome works at 13px and ranks by weight. Use 12px only for transient or secondary readouts and 11px only for menu headings and notes. Never add a larger chrome size.

**The Handwriting Stays Home Rule.** Caveat appears only where the world writes by hand (Cuaderno). It never appears in the shell.

## Layout

The window is an infinite canvas with a shell laid over it.

- **Top bar:** 48px tall, docked to the full window width. It has a 1px border underneath (2px in Suiza). Controls are 30px tall and centred vertically. From left to right: wordmark, back crumb, board switcher | undo, redo, the split "+ Idea" button | search field with a magnifier, tag filter, focus | the theme segmented control and the "⋯" overflow menu. Short 1px separators split the groups.
- **Floating panels** sit 12px from the window edges. Bottom-left is one panel with zoom out, the percentage, zoom in and fit, followed by a one-line status. Bottom-right is a 184×116 minimap that shows each card in its own colour. Bottom-centre holds the contextual bar for threads, zones or a selection, and it exists only while something is selected.
- **Menus** are 300px wide with 30px rows. Group headings take 24px.
- **Cards** are padded 18px at the top, 14px at the sides and 10px at the bottom. Mini cards use 13/10/8 and Título cards 26/18/14. The pin sits centred, 4px below the top edge.
- **Zones** have a 40px title bar. Their colour swatches step 20px apart.
- **Board backgrounds** are a repeating tile generated once per world: lines every 20px (Cuaderno), or 2×2 dots every 40px (Metro), 24px (Suiza) or 22px (Lienzo).
- **Far zoom:** a card narrower than 40 screen pixels is drawn as a plain rectangle with its tab strip or border. It has no radius, shadow, text or pin. Text stops drawing once the title would be under 4.5px.

## Elevation & Depth

The system uses a few soft layered shadows, built from stacked translucent black rectangles because raylib has no blur. Rounded worlds lift cards and panels. Suiza is fully flat and conveys depth only through black hairlines and solid colour.

### Shadow Vocabulary
- **Card soft** (four layers, each inflated by 1.5px × k and offset down by 4+k px, at 2.5% black): cards in Cuaderno, Metro and Lienzo.
- **Panel float** (four layers, offset right by 4−k and down by 2+1.5k px, at 3.5% black on light worlds and 9% on Metro): menus, the zoom and status panel, the minimap and the contextual bar.
- **Low-detail card** (one rectangle offset 1px right and 3px down, at 18% black): a card that is too small for text but still shows its shape.
- **Drag lift**: the dragged card scales to 1.03 and loses its tilt. No extra shadow is added.

### Named Rules
**The Square World Rule.** When a world's card radius is 0 (Suiza), every shell rectangle becomes square. Panel shadows disappear, the bar underline thickens to 2px, outlines become 1.5px, and the 2px focus ring falls back to a single accent border.

## Shapes

- **Rounded worlds:** controls use 7px and segments, menu rows and tooltips 6px. Panels use 10px for menus and the contextual bar, 8px for the zoom panel, the minimap and the theme track. Card radius belongs to the world: Cuaderno 3px, Lienzo 6px, Metro 7px. Zones use the card radius + 10px.
- **Square world:** Suiza is 0px everywhere, including zones, labels and the shell.
- **Borders:** Cuaderno cards have a 1px Card Edge hairline. Metro plaques have a 3px border in the card's line colour. Suiza cards have a 1.5px black border. Lienzo cards have a 1px 8% hairline. Zones always use a 2px dashed outline (7 on, 5 off).
- **Cuaderno tab:** a 36×14 rectangle with a 3px radius, in the card colour, 12px from the left and rising 8px above the card. At far zoom it becomes a strip across the top 20% of the card.
- **Pins:** a dot with a ring, 4.5–5.5px. Metro pins are porcelain with an enamel ring, a station stop. Suiza pins are black with a paper ring.
- **Icons:** line icons on a 16-unit grid, drawn as strokes (width max(1.2, size/11)) with rounded joins. Bar and menu icons are 16px and text-button icons 15px.

## Components

### Buttons
- **Shape:** gently rounded (7px), 30px tall. Square in Suiza.
- **Primary:** accent fill with accent-text label in chrome strong. Hover adds a 12% wash of the label colour. The "+ Idea" button is split, with a separate chevron segment.
- **Default:** a 1px border in the shell border colour with no fill. Hover adds the hover wash (the shell text colour at 7%, or 10% on Metro).
- **Ghost / Segment:** no border; the hover wash appears on hover only. The active segment fills with accent (6px). The theme switcher is a segment group on a track of shell text at 6%.
- **Icon + text:** the icon sits 16px from the left and the label 28px from the left, with 12px of trailing padding.

### Inputs / Fields
- **Style:** 7px radius and a fill of shell text at 5%, with a 1px border. Placeholder text is muted. The search field puts a 14px magnifier 16px from the left and starts its text at 30px.
- **Focus:** the fill drops to 2%, and the border plus an outer 1px ring turn accent (2px total). Square worlds get the single accent border only. The text selection is accent at 35%, and the 1.5px caret blinks for 0.55s of every second.

### Menus
- **Style:** a panel-float surface, 300px wide and 10px radius. Rows are 30px with chrome text. Icon rows put a 16px icon at 18px and text at 36px, with an optional 11px note on the right. The current row is tinted with accent at 16%.
- **Destructive:** deleting a board takes two clicks. The first click arms the button and turns it Danger at 85% with a "¿Borrar?" label.

### Tooltip
- **Style:** 26px tall, 6px radius, chrome readout text. It sits 6px below the bar and is clamped 8px from the window edges. Tooltip Ink with white text on light worlds; inverted on Metro.

### Cards
- **Material:** the world decides. Cuaderno uses white cards with a coloured tab. Metro uses porcelain plaques with a full line-colour border. Suiza fills the whole card with flat colour and switches to reversed text on dark fills. Lienzo uses pastel fills.
- **Selection:** Cuaderno tints the card face itself with the Highlighter at 42%. The other worlds draw an outline ring offset by 4 + selection width: Metro 3px amber, Suiza 3px red, Lienzo 2px blue.
- **Dim:** cards outside the search, tag or focus filter drop to 18% opacity. Their threads drop to 12%.

### Threads (signature)
- **Geometry by world:** Cuaderno and Lienzo hang a quadratic curve that sags. Metro routes the long axis straight, then a single 45° run, then straight again, at 6px wide. Suiza draws orthogonal elbows at 2.5px. Each thread rises from the pin to its own horizontal channel above every card in its span. Vertical runs step sideways past any card they would cross, and each end gets its own 12px lane beside the pin. The route comes from a hash of the two card ids, so it is stable, and it is cached until a card moves.
- **Kind by form:** depende is dashed (on 9+w, off 6+w) and contradice is dotted (on 2, off 5+w). In Suiza, apoya is a double line: a 2.6× stroke cut by a 0.9× stroke in the board colour. Causa, depende and apoya carry a midpoint arrowhead.
- **States:** hover adds 0.8px of width. Selection adds 1.5px, turns the selection colour and becomes solid. A new thread follows the cursor as a dashed line at 70% opacity.

### Zones
- **Style:** a translucent fill in the zone colour with a 2px dashed outline and the title written on the board. When hovered or selected, the zone shows 5 colour swatches and an L-shaped resize grip in the bottom-right corner.

## Do's and Don'ts

### Do:
- **Do** put new world-specific looks in `Theme` data in `src/theme.c`, then branch on that data in the drawing code. Never branch on the world's name.
- **Do** keep every chrome label at 13px and rank it with weight 500 / 600 / 800.
- **Do** make every new thread kind readable by form (dash, dot or double line) as well as colour. Suiza depends on it.
- **Do** route every shell rectangle through the shared rounded-rectangle helpers, so the Square World Rule applies automatically.
- **Do** give every new board element a far-zoom fallback that costs one rectangle.
- **Do** derive muted and hover colours as alpha of the world's text colour.

### Don't:
- **Don't** change shell geometry, size or layout per world. Worlds change only palette, corners and shadow.
- **Don't** add shadows or rounded corners to Suiza.
- **Don't** use Caveat in the shell or in a world that does not write by hand.
- **Don't** put debug stats, fps or a permanent hint strip on screen. They belong in the overflow menu.
- **Don't** draw depth with blur or per-frame animation. The app redraws only on input.
- **Don't** add font-glyph or emoji icons. Icons are stroked line drawings from `src/icons.c`.
