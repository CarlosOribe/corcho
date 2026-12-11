// Acciones que no son de ningún panel: deshacer, portapapeles, tarjetas web, teclado y archivos soltados.
import { isTauri } from '@tauri-apps/api/core';
import { getCurrentWebview } from '@tauri-apps/api/webview';
import type { App } from './app';
import type { BoardView } from './BoardView';
import { installClipboard, pastedFiles } from './clipboard';
import { cloneClip, historyKey, ideaFromText, isImage, isUrl, makeClip, parseClip, type Idea } from './model';
import { $, center } from './ui/dom';
import { normalizeUrl, webPreview } from './web';

export async function installActions(app: App) {
  const { board, library, storage } = app;

  // ---------- Deshacer / rehacer ----------
  function afterRestore(c: Parameters<BoardView['restore']>[0]) {
    board.restore(c);
    if (app.editing && !board.ideas.has(app.editing)) app.editing = null;
    app.renderEditor();
    app.renderBottom(true);
    app.renderChrome();
  }
  app.undo = () => {
    const c = library.undo(board.content());
    if (c) afterRestore(c);
  };
  app.redo = () => {
    const c = library.redo(board.content());
    if (c) afterRestore(c);
  };

  // ---------- Tarjetas de enlace web ----------
  app.fillWeb = async (id, url) => {
    library.status = 'Descargando vista previa…';
    const p = await webPreview(storage, url);
    board.updateIdea(id, p);
    library.status = p.body || p.web?.image ? 'Vista previa guardada ✓' : 'Sin vista previa (¿sin conexión?)';
    if (app.editing === id) app.renderEditor();
  };
  app.addWeb = (url, at) => {
    const partial: Partial<Idea> = { kind: 'web', title: 'Cargando…', color: 4, web: { url: normalizeUrl(url), site: '', image: null } };
    const idea = at ? board.addIdeaAtWorld(at.x - 135, at.y - 30, partial) : board.addIdeaAtScreen(center().x, center().y, partial);
    app.fillWeb(idea.id, url);
  };

  // ---------- Copiar, pegar y duplicar ----------
  function selectionClip(): string | null {
    const ideas = [...board.selected].map((id) => board.ideas.get(id)!);
    const zone = board.selectedZone ? board.groups.get(board.selectedZone) : undefined;
    return makeClip(ideas, board.links, zone ? [zone] : []);
  }
  app.duplicateSelection = () => {
    const clip = selectionClip();
    const parsed = clip && parseClip(clip);
    if (parsed) board.insert(cloneClip(parsed, null));
  };
  installClipboard({
    copy() {
      const clip = selectionClip();
      if (clip) library.status = 'Copiado ✓';
      return clip;
    },
    cut() {
      const clip = selectionClip();
      if (clip) board.deleteSelected();
      return clip;
    },
    async paste(data) {
      const at = board.mouse;
      const files = pastedFiles(data);
      if (files.length) {
        const saved = (await Promise.all(files.map((f) => storage.saveFile(f)))).filter((a) => a !== null);
        if (!saved.length) {
          library.status = 'Pegar archivos solo funciona en la app de escritorio';
          return;
        }
        const images = saved.filter((a) => isImage(a.name));
        images.forEach((a, k) =>
          board.addIdeaAtWorld(at.x - 125 + k * 30, at.y - 30 + k * 30, { kind: 'foto', title: '', color: 4, attachments: [a] }),
        );
        const others = saved.filter((a) => !isImage(a.name));
        if (others.length) board.addIdeaAtWorld(at.x - 115, at.y + 40, { title: others[0].name, attachments: others });
        return;
      }
      const text = data.getData('text/plain');
      if (!text.trim()) return;
      const clip = parseClip(text);
      if (clip) board.insert(cloneClip(clip, at));
      else if (isUrl(text)) app.addWeb(text.trim(), at);
      else board.addIdeaAtWorld(at.x - 115, at.y - 30, ideaFromText(text));
    },
  });

  // ---------- Teclado ----------
  window.addEventListener('keydown', (e) => {
    const target = e.target instanceof HTMLElement ? e.target : document.body;
    const action = historyKey(e);
    // en la búsqueda y en los menús, Ctrl+Z es el deshacer normal del texto
    if (action && !target.closest('.toolbar, .board-menu, .link-editor, .selection-bar, .editor')) {
      e.preventDefault();
      if (action === 'undo') app.undo();
      else app.redo();
      return;
    }
    if (target.closest('input, textarea, select')) {
      if (e.key === 'Escape') target.blur();
      return;
    }
    const k = e.key.toLowerCase();
    const ctrl = e.ctrlKey || e.metaKey;
    if (e.key === 'Delete' || e.key === 'Backspace') {
      app.editing = null;
      board.deleteSelected();
      app.renderEditor();
    } else if (ctrl && k === 'd') {
      e.preventDefault();
      app.duplicateSelection();
    } else if (ctrl && k === 'a') {
      e.preventDefault();
      board.selectAll();
    } else if (k === 'f' && !ctrl && !e.altKey) {
      app.setFocus(!board.focusMode);
    } else if (e.key === 'Enter' && board.selectedCard) board.onEdit(board.selectedCard);
    else if (e.key === 'Escape') {
      if (app.editing) app.closeEditor();
      else if (app.hasMenu()) app.closeMenu();
      else if (board.tag) app.setTag(null);
      else if (board.focusMode) app.setFocus(false);
      else board.select([]);
    }
  });

  // ---------- Archivos soltados desde el sistema ----------
  if (isTauri()) {
    const overlay = $('#drop');
    await getCurrentWebview().onDragDropEvent(async (ev) => {
      const p = ev.payload;
      if (p.type === 'enter' || p.type === 'over') overlay.hidden = false;
      else if (p.type === 'leave') overlay.hidden = true;
      else if (p.type === 'drop') {
        overlay.hidden = true;
        const dpr = window.devicePixelRatio || 1;
        const sx = p.position.x / dpr;
        const sy = p.position.y / dpr;
        const attachments = await storage.importPaths(p.paths);
        const id = board.cardAtScreen(sx, sy);
        const idea: Idea | undefined = id ? board.ideas.get(id) : undefined;
        if (idea) board.updateIdea(idea.id, { attachments: [...idea.attachments, ...attachments] });
        else if (attachments.length === 1 && isImage(attachments[0].name))
          board.addIdeaAtScreen(sx, sy, { kind: 'foto', title: '', color: 4, attachments });
        else board.addIdeaAtScreen(sx, sy, { title: attachments[0]?.name ?? 'Archivo', attachments });
        app.renderEditor();
      }
    });
  }
}
