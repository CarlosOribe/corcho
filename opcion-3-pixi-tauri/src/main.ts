// Arranque: carga fuentes, crea el lienzo (BoardView) y monta los módulos de la interfaz HTML.
//
//   app.ts        contexto compartido (lo que unos módulos llaman de otros)
//   ui/toolbar.ts barra de arriba, filtros y estadísticas
//   ui/menus.ts   menús de añadir y de tableros
//   ui/bottom.ts  barra de abajo (hilo, zona, selección)
//   ui/editor.ts  editor flotante de la tarjeta
//   actions.ts    deshacer, portapapeles, tarjetas web, teclado y archivos soltados
import '@fontsource/caveat/600.css';
import '@fontsource/caveat/700.css';
import '@fontsource/inter/400.css';
import '@fontsource/inter/500.css';
import '@fontsource/inter/600.css';
import '@fontsource/inter/700.css';
import '@fontsource/inter/800.css';
import './themes.css';
import './ui.css';
import './boards.css';
import './features.css';

// La CSP de la app prohíbe eval(); este módulo hace que PixiJS funcione sin él
import 'pixi.js/unsafe-eval';
import { installActions } from './actions';
import { createApp } from './app';
import { BoardView } from './BoardView';
import { Library } from './library';
import { createStorage } from './storage';
import { installBottom } from './ui/bottom';
import { $ } from './ui/dom';
import { installEditor } from './ui/editor';
import { installMenus } from './ui/menus';
import { installToolbar } from './ui/toolbar';

async function main() {
  // Las fuentes deben estar cargadas antes de dibujar texto en el lienzo
  await Promise.all(
    ['700 27px Caveat', '600 20px Caveat', '400 13px Inter', '600 12px Inter', '700 16px Inter', '800 15px Inter', 'italic 400 13px Inter'].map(
      (f) => document.fonts.load(f),
    ),
  );

  const storage = await createStorage();
  const library = new Library(storage);
  const board = new BoardView();
  await board.init($('#stage'));
  const app = createApp(board, library, storage);

  board.onChange = () => library.changed(board.toBoard());
  board.boardName = (id) => library.nameOf(id);
  board.previewUrl = (a) => storage.previewUrl(a);
  board.onFollow = (id) => app.follow(id);

  // ---------- Tableros ----------
  app.show = (b) => {
    app.closeMenu();
    app.editing = null;
    board.load(b);
    app.applyTheme(b.theme, false);
    board.fitView();
    app.renderEditor();
    app.renderBottom(true);
    app.renderChrome();
    app.renderFilter();
    board.onChange(); // se guarda ya en el formato actual
  };
  app.follow = async (id) => {
    const b = await library.open(id, true);
    if (b) app.show(b);
  };
  app.openBoard = async (id) => {
    if (id === board.boardId) return app.closeMenu();
    const b = await library.open(id);
    if (b) app.show(b);
  };

  installMenus(app);
  installToolbar(app);
  installBottom(app);
  installEditor(app);
  await installActions(app);

  // ---------- Inicio ----------
  app.show(await library.init());
  // solo en desarrollo: acceso desde la consola para pruebas
  if (import.meta.env.DEV) Object.assign(window, { corcho: { board, library, app } });
  window.addEventListener('beforeunload', () => void library.flush());
}

main().catch((e) => {
  document.body.innerHTML = `<p style="padding:2rem;color:#fff">No se pudo iniciar: ${String(e)}</p>`;
  console.error(e);
});
