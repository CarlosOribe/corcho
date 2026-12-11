// Barra de abajo: ayuda, editor del hilo, editor de la zona o barra de selección múltiple.
import type { App } from '../app';
import { COLOR_COUNT, LINK_KINDS, type Group, type Link } from '../model';
import { $, el } from './dom';

export function installBottom(app: App) {
  const { board } = app;
  const bottom = $('#bottom');
  /** Qué se está mostrando; solo se reconstruye si cambia (para no perder el foco al escribir) */
  let bottomKey = '';

  const swatches = (pick: (i: number) => void) =>
    Array.from({ length: COLOR_COUNT }, (_, i) => el('button', { className: `swatch c${i}`, ariaLabel: `Color ${i + 1}`, onclick: () => pick(i) }));

  function linkEditor(link: Link) {
    const kinds = LINK_KINDS.map((k) =>
      el('button', {
        className: `kind k-${k.id}${link.kind === k.id ? ' active' : ''}`,
        textContent: k.name + (k.arrow ? ' →' : ''),
        onclick: () => {
          board.updateLink(link.id, { kind: k.id });
          app.renderBottom(true);
        },
      }),
    );
    const label = el('input', { placeholder: 'Etiqueta del hilo…', value: link.label, spellcheck: false });
    label.oninput = () => board.updateLink(link.id, { label: label.value });
    return el(
      'div',
      { className: 'link-editor' },
      ...kinds,
      el('span', { className: 'sep' }),
      label,
      el('button', { textContent: '⇄', title: 'Invertir la dirección', onclick: () => board.updateLink(link.id, { from: link.to, to: link.from }) }),
      el('button', { textContent: '✂ Cortar', title: 'Cortar el hilo (Supr)', onclick: () => board.deleteSelected() }),
    );
  }

  function zoneEditor(zone: Group) {
    const title = el('input', { placeholder: 'Nombre de la zona', value: zone.title, spellcheck: false, id: 'zone-title' });
    title.oninput = () => board.updateGroup(zone.id, { title: title.value });
    title.onkeydown = (e) => e.key === 'Enter' && title.blur();
    return el(
      'div',
      { className: 'selection-bar' },
      el('span', { className: 'count', textContent: '⬚ Zona' }),
      title,
      ...swatches((i) => board.updateGroup(zone.id, { color: i })),
      el('span', { className: 'sep' }),
      el('button', { textContent: '🗑 Quitar zona', title: 'Las tarjetas de dentro se quedan (Supr)', onclick: () => board.deleteSelected() }),
    );
  }

  function selectionBar(n: number) {
    return el(
      'div',
      { className: 'selection-bar' },
      el('span', { className: 'count', textContent: `${n} seleccionadas` }),
      ...swatches((i) => board.colorSelection(i)),
      el('span', { className: 'sep' }),
      el('button', { textContent: '⧉ Duplicar', title: 'Ctrl+D', onclick: () => app.duplicateSelection() }),
      el('button', { textContent: '⬚ Agrupar en zona', onclick: () => board.groupSelection() }),
      el('button', { textContent: '🗑 Borrar', title: 'Supr', onclick: () => board.deleteSelected() }),
    );
  }

  function hint() {
    const b = (t: string) => el('b', { textContent: t });
    return el(
      'div',
      { className: 'hint' },
      b('Doble clic'),
      ': idea / editar · ',
      b('Chincheta'),
      ': unir · ',
      b('Shift+arrastrar'),
      ': seleccionar varias · ',
      b('Ctrl+C/V/D'),
      ': copiar/pegar/duplicar · ',
      b('[[idea]]'),
      ' enlaza · ',
      b('#etiqueta'),
    );
  }

  app.renderBottom = (force = false) => {
    const link = board.selectedLinkData;
    const zone = board.selectedZone ? board.groups.get(board.selectedZone) : undefined;
    const n = board.selected.size;
    const key = link ? 'link:' + link.id : zone ? 'zone:' + zone.id : n > 1 ? 'sel:' + n : 'hint';
    if (key === bottomKey && !force) return;
    bottomKey = key;
    bottom.replaceChildren(link ? linkEditor(link) : zone ? zoneEditor(zone) : n > 1 ? selectionBar(n) : hint());
  };
}
