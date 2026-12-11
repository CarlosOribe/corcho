// Editor de tarjeta: panel HTML flotante junto a la tarjeta (tipo, título, texto, color, tablero, adjuntos).
import type { App } from '../app';
import { CARD_KINDS, COLOR_COUNT, fileIcon, formatSize, type Idea } from '../model';
import { normalizeUrl } from '../web';
import { $, el } from './dom';

export function installEditor(app: App) {
  const { board, library, storage } = app;
  const editor = $('#editor');

  board.onEdit = (id) => {
    if (id.startsWith('zone:')) {
      // doble clic en la barra de una zona: a escribir su nombre
      app.renderBottom(true);
      $<HTMLInputElement>('#zone-title')?.select();
      return;
    }
    app.editing = id;
    app.renderEditor();
    $<HTMLInputElement>('#ed-title').focus();
  };
  board.onViewChange = () => {
    if (app.editing && board.selectedCard !== app.editing) app.closeEditor();
    app.renderBottom();
    positionEditor();
  };

  app.closeEditor = () => {
    const id = app.editing;
    app.editing = null;
    app.renderEditor();
    if (id) board.resolveWiki(id); // los [[enlaces]] escritos crean sus ideas e hilos
  };

  app.renderEditor = () => {
    const idea = app.editing ? board.ideas.get(app.editing) : undefined;
    editor.hidden = !idea;
    if (!idea) return;
    editor.innerHTML = `
      <div class="ed-kinds"></div>
      <input id="ed-title" spellcheck="false">
      <div class="ed-web" hidden><input id="ed-url" placeholder="https://…" spellcheck="false"><button id="ed-refresh" title="Actualizar la vista previa">↻</button></div>
      <textarea id="ed-body" rows="5" placeholder="Escribe aquí… (**negrita**, - [ ] tarea, [[otra idea]], #etiqueta)"></textarea>
      <div class="ed-colors"></div>
      <div class="ed-board"><label>↗ Tablero</label><select id="ed-board"></select><button id="ed-open" hidden>Abrir</button></div>
      <ul class="ed-files"></ul>
      <div class="ed-actions">
        ${storage.canAttach ? `<button id="ed-attach">${idea.kind === 'foto' ? '📷 Elegir foto' : '📎 Adjuntar'}</button>` : ''}
        <button id="ed-delete" class="danger">Borrar idea</button>
        <button id="ed-close">Listo</button>
      </div>`;
    renderKinds(idea);
    renderText(idea);
    if (idea.kind === 'web') renderWeb(idea);
    renderColors(idea);
    renderBoardLink(idea);
    renderFiles(idea);
    $('#ed-delete').onclick = () => {
      app.editing = null;
      board.deleteSelected();
      app.renderEditor();
    };
    $('#ed-close').onclick = () => app.closeEditor();
    positionEditor();
  };

  function renderKinds(idea: Idea) {
    const kinds = editor.querySelector('.ed-kinds')!;
    for (const k of CARD_KINDS) {
      const pick = () => {
        board.updateIdea(idea.id, { kind: k.id, w: null, web: k.id === 'web' ? (idea.web ?? { url: '', site: '', image: null }) : idea.web });
        app.renderEditor();
      };
      kinds.append(el('button', { className: idea.kind === k.id ? 'active' : '', textContent: k.icon, title: k.name, onclick: pick }));
    }
  }

  function renderText(idea: Idea) {
    const title = $<HTMLInputElement>('#ed-title');
    const body = $<HTMLTextAreaElement>('#ed-body');
    title.placeholder = idea.kind === 'foto' ? 'Pie de foto' : 'Título';
    title.value = idea.title;
    body.value = idea.body;
    title.oninput = () => board.updateIdea(idea.id, { title: title.value });
    body.oninput = () => board.updateIdea(idea.id, { body: body.value });
    body.onblur = () => board.resolveWiki(idea.id);
  }

  function renderWeb(idea: Idea) {
    const row = editor.querySelector<HTMLElement>('.ed-web')!;
    row.hidden = false;
    const url = $<HTMLInputElement>('#ed-url');
    url.value = idea.web?.url ?? '';
    url.onchange = () => {
      const u = normalizeUrl(url.value);
      board.updateIdea(idea.id, { web: { url: u, site: '', image: null } });
      if (u) app.fillWeb(idea.id, u);
    };
    const refresh = $<HTMLButtonElement>('#ed-refresh');
    refresh.hidden = !storage.canWeb;
    refresh.onclick = () => idea.web?.url && app.fillWeb(idea.id, idea.web.url);
    if (idea.web?.url) row.append(el('button', { textContent: 'Abrir', title: idea.web.url, onclick: () => storage.openUrl(idea.web!.url) }));
  }

  function renderColors(idea: Idea) {
    const colors = editor.querySelector('.ed-colors')!;
    for (let i = 0; i < COLOR_COUNT; i++) {
      const pick = () => {
        board.updateIdea(idea.id, { color: i });
        app.renderEditor();
      };
      colors.append(el('button', { className: `swatch c${i}${idea.color === i ? ' active' : ''}`, onclick: pick }));
    }
  }

  /** Selector del tablero al que lleva la idea */
  function renderBoardLink(idea: Idea) {
    const select = $<HTMLSelectElement>('#ed-board');
    const NEW = '__nuevo__';
    select.append(el('option', { value: '', textContent: '— ninguno —' }));
    for (const b of library.boards) {
      if (b.id !== board.boardId) select.append(el('option', { value: b.id, textContent: b.name || 'Sin nombre' }));
    }
    if (idea.board && !library.nameOf(idea.board)) select.append(el('option', { value: idea.board, textContent: '(tablero borrado)' }));
    select.append(el('option', { value: NEW, textContent: `＋ Nuevo tablero «${idea.title || 'idea'}»` }));
    select.value = idea.board ?? '';
    select.onchange = async () => {
      let target: string | null = select.value || null;
      if (target === NEW) target = (await library.create(idea.title || 'Tablero nuevo', idea)).id;
      board.updateIdea(idea.id, { board: target });
      app.renderEditor();
    };
    const open = $<HTMLButtonElement>('#ed-open');
    open.hidden = !idea.board || !library.nameOf(idea.board);
    open.onclick = () => idea.board && app.follow(idea.board);
  }

  function renderFiles(idea: Idea) {
    const files = editor.querySelector('.ed-files')!;
    for (const a of idea.attachments) {
      const preview = storage.previewUrl(a);
      const open = el('button', { className: 'file', title: `Abrir ${a.name}`, onclick: () => storage.openAttachment(a) });
      if (preview) open.append(el('img', { src: preview, alt: '' }));
      else
        open.append(
          el('span', { textContent: fileIcon(a.name) }),
          el('span', { className: 'name', textContent: a.name }),
          el('span', { className: 'size', textContent: formatSize(a.size) }),
        );
      const remove = () => {
        board.updateIdea(idea.id, { attachments: idea.attachments.filter((x) => x.stored !== a.stored) });
        app.renderEditor();
      };
      files.append(el('li', {}, open, el('button', { className: 'remove', textContent: '×', onclick: remove })));
    }
    editor.querySelector<HTMLButtonElement>('#ed-attach')?.addEventListener('click', async () => {
      const added = await storage.pickAttachments();
      if (added.length) {
        board.updateIdea(idea.id, { attachments: [...idea.attachments, ...added] });
        app.renderEditor();
      }
    });
  }

  /** Coloca el editor a un lado de la tarjeta, dentro de la ventana */
  function positionEditor() {
    if (!app.editing || editor.hidden) {
      editor.hidden = !app.editing;
      return;
    }
    const r = board.cardScreenRect(app.editing);
    if (!r) return;
    const w = editor.offsetWidth;
    const h = editor.offsetHeight;
    let x = r.x + r.w + 18;
    if (x + w > innerWidth - 12) x = Math.max(12, r.x - w - 18);
    const y = Math.min(Math.max(12, r.y), innerHeight - h - 12);
    editor.style.transform = `translate(${x}px, ${y}px)`;
  }
}
