# Product

<!-- impeccable:product-schema 1 -->

## Platform

desktop (native Linux app: C11 + raylib, immediate-mode drawing; not web)

## Users
One person (the author), thinking alone at their desktop: brainstorming, planning projects and keeping loose notes, in long sessions.

## Product Purpose
Corcho is a spatial idea board: notes pinned on an infinite canvas, joined by threads, grouped in zones, spread across linked boards. Success: it feels like a finished, carefully made tool to think in, not a technical demo, while staying instant (redraws only on input, ~0% idle CPU, 60 fps with thousands of cards).

## Positioning
A local-first, single-binary native board: no browser, no account, no network needed; files are plain JSON in a folder the user owns.

## Operating Context
Used with mouse and keyboard on a Linux desktop (Wayland, launched from rofi). Sessions are long; the canvas is the work, the chrome is secondary.

## Capabilities and Constraints
- Cards: kinds nota, título, mini, tareas, foto, web; Markdown body (bold, tasks with progress bar, [[wiki links]] that create cards and threads, #tags); attachments (files, images); web link previews.
- Threads between cards via the pin; kinds causa, depende, apoya, contradice; labels; direction.
- Zones (named, coloured groups), multi-select (Shift+drag), copy/cut/paste/duplicate, undo/redo, delete.
- Search, tag filter, focus mode (F), zoom/pan, minimap, fit view.
- Multiple boards: switch, create, rename, link a card to a board, follow it and go back (←).
- Board themes: Corcho, Pizarra, Papel, Neón (the visual look of each may change).
- Stress tools (+1000 ideas), clear board with confirmation.
- Constraints: every existing function and shortcut must survive; performance must not regress (on-demand redraw, idle CPU ~0%, 60 fps at 1000 cards, 40 fps at 3000). Fonts are embedded in the binary (Caveat, Inter).

## Brand Commitments
None binding. The user explicitly freed everything visual, including name styling, themes' look and the cork metaphor.

## Product Principles
- The canvas is the product; chrome recedes until needed.
- Never slower: every visual choice is paid for in a draw call budget.
- Finished, not demo: no debug data in view by default.
- Keyboard and mouse both first-class.
