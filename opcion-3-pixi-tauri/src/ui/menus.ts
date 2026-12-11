// Menús flotantes: el de añadir (▾ de "+ Idea") y el de tableros.
import type { App } from '../app';
import { $, center, el } from './dom';

export function installMenus(app: App) {
  const { board, library, storage } = app;
  const menuRoot = $('#menu-root');

  app.closeMenu = () => menuRoot.replaceChildren();
  app.hasMenu = () => menuRoot.childElementCount > 0;
  app.openMenu = (x, y, build) => {
    const menu = el('div', { className: 'board-menu' });
    menu.style.left = x + 'px';
    menu.style.top = y + 'px';
    menu.onkeydown = (e) => e.key === 'Escape' && app.closeMenu();
    build(menu);
    menuRoot.replaceChildren(el('div', { className: 'menu-backdrop', onclick: app.closeMenu }), menu);
  };

  $('#add-more').onclick = (e) => openAddMenu(e.currentTarget as HTMLElement);

  /** Menú ▾ de "+ Idea": otros tipos de tarjeta, enlace web y zona */
  function openAddMenu(anchor: HTMLElement) {
    const r = anchor.getBoundingClientRect();
    app.openMenu(Math.min(r.left, innerWidth - 300), r.bottom + 10, (menu) => {
      menu.style.width = '290px';
      const { x, y } = center();
      const item = (ico: string, name: string, hint: string, run: () => void) =>
        el(
          'button',
          {
            className: 'kind-item',
            onclick: () => {
              app.closeMenu();
              run();
            },
          },
          el('span', { className: 'ico', textContent: ico }),
          name,
          ...(hint ? [el('small', { textContent: hint })] : []),
        );
      const url = el('input', { placeholder: 'https://… (o pégalo en el tablero)', spellcheck: false });
      const submit = () => {
        if (!url.value.trim()) return;
        app.closeMenu();
        app.addWeb(url.value.trim());
      };
      url.onkeydown = (e) => e.key === 'Enter' && submit();
      menu.append(
        el('h4', { textContent: 'Añadir' }),
        item('🗒', 'Nota', 'doble clic', () => board.addIdeaAtScreen(x, y)),
        item('☑', 'Lista de tareas', '', () => board.addIdeaAtScreen(x, y, { title: 'Tareas', body: '- [ ] \n- [ ] ' })),
        item('▫', 'Nota mini', '', () => board.addIdeaAtScreen(x, y, { kind: 'mini', title: '' })),
        item('🅣', 'Cartulina de título', '', () => board.addIdeaAtScreen(x, y, { kind: 'titulo', title: 'Título' })),
        item('📷', 'Foto (polaroid)…', '', async () => {
          const atts = storage.canAttach ? await storage.pickAttachments() : [];
          board.addIdeaAtScreen(x, y, { kind: 'foto', title: '', color: 4, attachments: atts });
        }),
        item('⬚', 'Zona', 'agrupa tarjetas', () => board.addZoneAtScreen(x, y)),
        el('hr'),
        el('h4', { textContent: '🌐 Enlace web' }),
        el('div', { className: 'url-row' }, url, el('button', { textContent: 'Añadir', onclick: submit })),
      );
      if (!storage.canWeb) menu.append(el('div', { className: 'empty', textContent: 'En el navegador no se descarga la vista previa.' }));
      requestAnimationFrame(() => url.focus());
    });
  }

  /** Menú de tableros: nombre, lista (cambiar y borrar), nuevo tablero y carpeta */
  app.openSwitchMenu = (focusName = false) => {
    const r = $('#board-btn').getBoundingClientRect();
    app.openMenu(r.left, r.bottom + 10, (menu) => {
      const name = el('input', { value: board.name, placeholder: 'Nombre del tablero', spellcheck: false });
      name.oninput = () => board.setName(name.value);
      name.onkeydown = (e) => e.key === 'Enter' && app.closeMenu();

      let armed: string | null = null; // borrar pide dos clics
      const list = el('ul');
      for (const b of library.boards) {
        const li = el('li', { className: b.id === board.boardId ? 'current' : '' });
        li.append(el('button', { textContent: b.name || 'Sin nombre', title: b.name, onclick: () => app.openBoard(b.id) }));
        if (b.id !== board.boardId) {
          const del: HTMLButtonElement = el('button', { className: 'del', textContent: '🗑', title: 'Borrar (se mueve a tableros/.borrados)' });
          del.onclick = async () => {
            if (armed !== b.id) {
              armed = b.id;
              del.textContent = '¿Borrar?';
              return;
            }
            await library.remove(b.id);
            app.openSwitchMenu();
          };
          li.append(del);
        }
        list.append(li);
      }

      const create = el('button', { className: 'action', textContent: '＋ Nuevo tablero' });
      create.onclick = async () => {
        const meta = await library.create('Tablero nuevo');
        const b = await library.open(meta.id);
        if (!b) return;
        app.show(b);
        app.openSwitchMenu(true); // para ponerle nombre enseguida
      };

      menu.append(el('h4', { textContent: 'Este tablero' }), name, el('h4', { textContent: 'Tableros' }), list, create, el('hr'));
      menu.append(el('h4', { textContent: 'Carpeta de tableros' }), el('div', { className: 'vault', textContent: storage.vault }));
      if (storage.canChooseVault) {
        const choose = async () => {
          const b = await library.chooseVault();
          if (b) app.show(b);
        };
        menu.append(el('button', { className: 'action', textContent: '📁 Cambiar carpeta…', onclick: choose }));
      }
      if (focusName) requestAnimationFrame(() => name.select());
    });
  };
}
