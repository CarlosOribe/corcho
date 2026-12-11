// Barra superior: temas, botones, filtro por etiqueta, enfoque, nombre del tablero y estadísticas.
import type { App } from '../app';
import { CANVAS_THEMES, themeCssVars } from '../canvasThemes';
import { THEMES, allTags, stressIdeas, type BoardMeta, type ThemeId } from '../model';
import { $, center, el } from './dom';

export function installToolbar(app: App) {
  const { board, library, storage } = app;

  // ---------- Temas ----------
  const themesEl = $('#themes');
  const renderThemes = () => {
    themesEl.replaceChildren(
      ...THEMES.map((t) =>
        el('button', { textContent: t.name, className: board.themeId === t.id ? 'active' : '', onclick: () => app.applyTheme(t.id) }),
      ),
    );
  };
  app.applyTheme = (id: ThemeId, save = true) => {
    const root = document.documentElement;
    root.dataset.theme = id;
    for (const [k, v] of Object.entries(themeCssVars(CANVAS_THEMES[id]))) root.style.setProperty(k, v);
    board.setTheme(id, save);
    renderThemes();
    app.renderEditor();
  };

  // ---------- Botones ----------
  $('#back').onclick = async () => {
    const b = await library.back();
    if (b) app.show(b);
  };
  $('#add').onclick = () => board.addIdeaAtScreen(center().x, center().y);
  $<HTMLInputElement>('#search').oninput = (e) => board.setQuery((e.target as HTMLInputElement).value);
  $('#stress').onclick = () => {
    const maxX = Math.max(0, ...[...board.ideas.values()].map((i) => i.x)) + 600;
    const { ideas, links } = stressIdeas(1000, maxX);
    const t0 = performance.now();
    board.addIdeas(ideas, links);
    requestAnimationFrame(() => {
      library.status = `+1000 ideas en ${Math.round(performance.now() - t0)} ms`;
      board.fitView();
    });
  };
  $('#clear').onclick = () => {
    if (confirm('¿Borrar todas las ideas de este tablero? (Ctrl+Z lo deshace)')) board.clear();
  };
  $('#board-btn').onclick = () => app.openSwitchMenu();
  $('#undo').onclick = () => app.undo();
  $('#redo').onclick = () => app.redo();
  $('#focus').onclick = () => app.setFocus(!board.focusMode);

  // ---------- Filtro por etiqueta y enfoque ----------
  app.setTag = (tag) => {
    board.setTag(tag);
    app.renderFilter();
  };
  app.setFocus = (on) => {
    board.setFocus(on);
    app.renderFilter();
  };
  app.renderFilter = () => {
    const tagBtn = $<HTMLButtonElement>('#tag');
    tagBtn.className = board.tag ? 'chip' : 'icon';
    tagBtn.textContent = board.tag ? `#${board.tag} ✕` : '#';
    tagBtn.title = board.tag ? 'Quitar el filtro (Esc)' : 'Filtrar por etiqueta';
    $('#focus').classList.toggle('active', board.focusMode);
  };
  $('#tag').onclick = (e) => {
    if (board.tag) return app.setTag(null);
    const r = (e.currentTarget as HTMLElement).getBoundingClientRect();
    app.openMenu(Math.min(r.left, innerWidth - 260), r.bottom + 10, (menu) => {
      menu.style.width = '240px';
      const tags = allTags([...board.ideas.values()]);
      const list = el('ul');
      for (const t of tags) {
        const pick = () => {
          app.setTag(t.tag);
          app.closeMenu();
        };
        list.append(el('li', {}, el('button', { className: 'tag-item', onclick: pick }, `#${t.tag}`, el('small', { textContent: String(t.count) }))));
      }
      if (!tags.length) list.append(el('li', { className: 'empty' }, 'Escribe ', el('b', { textContent: '#algo' }), ' en una tarjeta para crear una etiqueta.'));
      menu.append(el('h4', { textContent: 'Filtrar por etiqueta' }), list);
    });
  };

  // ---------- Lo que depende de la biblioteca: nombre, botón volver, deshacer ----------
  let lastBoards: BoardMeta[] = [];
  app.renderChrome = () => {
    const prev = library.trail[library.trail.length - 1];
    const back = $<HTMLButtonElement>('#back');
    back.hidden = !prev;
    if (prev) {
      back.textContent = '← ' + prev.name;
      back.title = `Volver a «${prev.name}»`;
    }
    $('#board-btn').textContent = `📋 ${board.name || 'Sin nombre'} ▾`;
    $<HTMLButtonElement>('#undo').disabled = !library.history.canUndo;
    $<HTMLButtonElement>('#redo').disabled = !library.history.canRedo;
    if (library.boards !== lastBoards) {
      // cambió algún nombre: las tarjetas enlazadas lo muestran
      lastBoards = library.boards;
      board.refreshCards();
    }
  };
  library.subscribe(() => app.renderChrome());

  // ---------- Estadísticas ----------
  const statsEl = $('#stats');
  statsEl.title = storage.vault;
  setInterval(() => {
    const s = board.stats;
    const status = library.status;
    statsEl.replaceChildren(
      `${s.ideas} ideas · ${s.links} hilos · ${board.rendering ? s.fps + ' fps' : 'en reposo'}${status ? ' · ' + status : ''}`,
      el('br'),
      `💾 ${storage.vault} · `,
      el('i', { textContent: 'PixiJS + Tauri' }),
    );
  }, 500);
}
