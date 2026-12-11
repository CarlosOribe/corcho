// Contexto compartido por los módulos de la interfaz.
// Cada módulo (barra, menús, editor…) recibe el `App` y rellena las funciones que le tocan;
// así se pueden llamar entre ellos sin depender del orden en que se crean.
import type { BoardView } from './BoardView';
import type { Library } from './library';
import type { Board, ThemeId } from './model';
import type { Storage } from './storage';

export interface App {
  board: BoardView;
  library: Library;
  storage: Storage;
  /** Id de la tarjeta abierta en el editor, o null */
  editing: string | null;

  // ---- tableros (main.ts) ----
  show(b: Board): void;
  follow(id: string): Promise<void>;
  openBoard(id: string): Promise<void>;

  // ---- barra superior (toolbar.ts) ----
  applyTheme(id: ThemeId, save?: boolean): void;
  renderChrome(): void;
  renderFilter(): void;
  setTag(tag: string | null): void;
  setFocus(on: boolean): void;

  // ---- menús (menus.ts) ----
  openMenu(x: number, y: number, build: (menu: HTMLElement) => void): void;
  closeMenu(): void;
  hasMenu(): boolean;
  openSwitchMenu(focusName?: boolean): void;

  // ---- barra de abajo (bottom.ts) ----
  renderBottom(force?: boolean): void;

  // ---- editor de tarjeta (editor.ts) ----
  renderEditor(): void;
  closeEditor(): void;

  // ---- acciones (actions.ts) ----
  undo(): void;
  redo(): void;
  duplicateSelection(): void;
  addWeb(url: string, at?: { x: number; y: number }): void;
  fillWeb(id: string, url: string): Promise<void>;
}

/** Crea el contexto con las funciones aún sin rellenar (cada módulo pone las suyas) */
export function createApp(board: BoardView, library: Library, storage: Storage): App {
  const missing = (name: string) => () => {
    throw new Error(`App.${name} no está instalado`);
  };
  return {
    board,
    library,
    storage,
    editing: null,
    show: missing('show'),
    follow: missing('follow') as App['follow'],
    openBoard: missing('openBoard') as App['openBoard'],
    applyTheme: missing('applyTheme'),
    renderChrome: missing('renderChrome'),
    renderFilter: missing('renderFilter'),
    setTag: missing('setTag'),
    setFocus: missing('setFocus'),
    openMenu: missing('openMenu'),
    closeMenu: missing('closeMenu'),
    hasMenu: missing('hasMenu') as App['hasMenu'],
    openSwitchMenu: missing('openSwitchMenu'),
    renderBottom: missing('renderBottom'),
    renderEditor: missing('renderEditor'),
    closeEditor: missing('closeEditor'),
    undo: missing('undo'),
    redo: missing('redo'),
    duplicateSelection: missing('duplicateSelection'),
    addWeb: missing('addWeb'),
    fillWeb: missing('fillWeb') as App['fillWeb'],
  };
}
