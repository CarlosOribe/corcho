---
version: 1
slug: "src-ui-c"
primary_target: "src/ui.c"
related_targets: ["src/board.c","src/theme.c"]
---

Scope: the whole app window (canvas + shell). Mode: Operate. One person thinking alone at a Linux desktop, long sessions.
Task: place, write, connect and group ideas; switch boards. Must keep every function and shortcut; must not regress speed (on-demand redraw, idle CPU ~0%).

## Direction contract
THESIS: One quiet docked shell, four complete board worlds. The user picked all four directions, so each becomes a board theme (Cuaderno, Metro, Suiza, Lienzo) replacing Corcho/Pizarra/Papel/Neón; the shell is shared and only takes palette from the world. Refuses the floating pill toolbar with debug stats and a permanent hint strip.
OWN-WORLD: Cuaderno: blue graph paper, ballpoint-blue handwritten titles, colour index tabs, highlighter-yellow selection. Metro: midnight-navy enamel, porcelain plaques with full line-colour border, thick 45-degree lines, station-ring pins. Suiza: off-white with dot grid, flat solid colour blocks, square corners, black orthogonal elbow threads whose kind reads by line form. Lienzo: grey dot canvas, pastel notes, soft offset shadows, blue accent.
STORY: The user opens the app and sees only the board and a slim bar; finds every action in the bar or one menu away; technical info (fps, folder, shortcuts) lives in the overflow menu.
FIRST VIEWPORT: Full-width 44px bar docked at the top (wordmark, back, board switcher | undo, redo, + Idea split | search with icon, tag, focus | theme segmented control, overflow). Canvas fills the rest. Bottom-left: zoom group (−, %, +, fit) and a one-line status (ideas, threads, last action). Bottom-right: minimap with cards in their colours. Contextual bar (thread, zone, selection) bottom-centre only when something is selected.
FORM: user chose all four cards of the round (assigned Rejilla suiza, pick Cuaderno, challenger Plano de metro, canon Lienzo), merged as themes; seed:c2a7c6aaa894010c
SIGNATURE: each world's thread geometry (curve, 45-degree metro routing, orthogonal elbows) and the chrome at one 13px size ranked by weight.
FINISH: unreviewed and undocumented is unfinished; this build ends with the finish review, the verdict, DESIGN.md, and every shipping raster carrying its provenance
