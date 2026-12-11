// Biblioteca de tableros: qué tableros hay, cuál está abierto, el camino para "volver",
// el guardado automático y el historial de deshacer de cada tablero.
// No depende de ningún framework: las tres versiones la usan igual.
// (Este archivo es idéntico en las tres versiones.)

import { History, emptyBoard, newIdea, sampleBoard, type Board, type BoardMeta, type Content, type Idea } from './model';
import type { Storage } from './storage';

const SAVE_DELAY = 400;
/** Cambios seguidos más rápido que esto cuentan como un solo paso de deshacer */
const HISTORY_DELAY = 350;

export class Library {
  boards: BoardMeta[] = [];
  /** Tablero abierto (la vista tiene la copia "viva"; esta es la última guardada) */
  current!: Board;
  /** Tableros desde los que se llegó aquí siguiendo enlaces */
  trail: BoardMeta[] = [];
  status = '';

  private histories = new Map<string, History>();
  private pending: Board | null = null;
  private saveTimer: ReturnType<typeof setTimeout> | undefined;
  private historyTimer: ReturnType<typeof setTimeout> | undefined;
  private listeners = new Set<() => void>();

  constructor(readonly storage: Storage) {}

  /** Avisa a la interfaz cuando cambia la lista, el tablero abierto o el estado. */
  subscribe(fn: () => void) {
    this.listeners.add(fn);
    return () => this.listeners.delete(fn);
  }
  private emit() {
    for (const fn of this.listeners) fn();
  }

  get history(): History {
    let h = this.histories.get(this.current.id);
    if (!h) {
      h = new History();
      h.reset(this.current);
      this.histories.set(this.current.id, h);
    }
    return h;
  }

  nameOf(id: string | null): string | null {
    return (id && this.boards.find((b) => b.id === id)?.name) || null;
  }

  /** Abre el último tablero usado, o el primero, o crea uno de ejemplo. */
  async init(): Promise<Board> {
    this.boards = await this.storage.listBoards();
    const last = this.storage.lastBoard;
    const id = this.boards.find((b) => b.id === last)?.id ?? this.boards[0]?.id;
    const board = id ? await this.storage.loadBoard(id) : null;
    if (board) return this.setCurrent(board);
    const sample = sampleBoard();
    await this.storage.saveBoard(sample);
    this.boards = await this.storage.listBoards();
    return this.setCurrent(sample);
  }

  private setCurrent(board: Board) {
    this.current = board;
    this.storage.lastBoard = board.id;
    this.history; // crea el historial si no existe
    this.emit();
    return board;
  }

  /**
   * Abre otro tablero. `follow` = se llegó siguiendo el enlace de una idea
   * (se apunta para poder volver). Devuelve null si no existe.
   */
  async open(id: string, follow = false): Promise<Board | null> {
    if (id === this.current.id) return null;
    await this.flush();
    const board = await this.storage.loadBoard(id);
    if (!board) {
      this.status = 'Ese tablero ya no existe';
      this.emit();
      return null;
    }
    if (follow) this.trail.push({ id: this.current.id, name: this.current.name });
    else this.trail = [];
    return this.setCurrent(board);
  }

  /** Vuelve al tablero anterior del camino. */
  async back(): Promise<Board | null> {
    const prev = this.trail.pop();
    if (!prev) return null;
    await this.flush();
    const board = await this.storage.loadBoard(prev.id);
    return board ? this.setCurrent(board) : null;
  }

  /** Crea un tablero nuevo. Si viene de una idea, empieza con una tarjeta con su título. */
  async create(name: string, from?: Pick<Idea, 'title' | 'body' | 'color'>): Promise<BoardMeta> {
    const ideas = from ? [newIdea(0, 0, { title: from.title, body: from.body, color: from.color })] : [];
    const board = emptyBoard(name, this.current?.theme ?? 'corcho', ideas);
    await this.storage.saveBoard(board);
    this.boards = await this.storage.listBoards();
    this.emit();
    return { id: board.id, name: board.name };
  }

  async remove(id: string) {
    if (id === this.current.id) return;
    await this.storage.deleteBoard(id);
    this.histories.delete(id);
    this.trail = this.trail.filter((b) => b.id !== id);
    this.boards = await this.storage.listBoards();
    this.emit();
  }

  /** Cambia la carpeta de tableros (abre el selector). Devuelve el tablero abierto allí. */
  async chooseVault(): Promise<Board | null> {
    await this.flush();
    if (!(await this.storage.chooseVault())) return null;
    this.histories.clear();
    this.trail = [];
    return this.init();
  }

  /**
   * La vista llama a esto cada vez que cambia algo. Guarda con un pequeño retraso
   * y apunta el estado en el historial de deshacer.
   */
  changed(board: Board) {
    this.pending = board;
    const meta = this.boards.find((b) => b.id === board.id);
    if (meta && meta.name !== board.name) {
      this.boards = this.boards.map((b) => (b.id === board.id ? { ...b, name: board.name } : b));
      this.emit();
    }
    clearTimeout(this.saveTimer);
    this.saveTimer = setTimeout(() => this.flush(), SAVE_DELAY);
    clearTimeout(this.historyTimer);
    this.historyTimer = setTimeout(() => {
      if (board.id === this.current.id && this.history.record(board)) this.emit();
    }, HISTORY_DELAY);
  }

  /** Guarda ya lo que esté pendiente (antes de cambiar de tablero). */
  async flush() {
    clearTimeout(this.saveTimer);
    const board = this.pending;
    this.pending = null;
    if (!board) return;
    // el historial también, para no perder el último paso al cambiar de tablero
    clearTimeout(this.historyTimer);
    if (board.id === this.current.id) this.history.record(board);
    try {
      await this.storage.saveBoard(board);
      if (board.id === this.current.id) this.current = board;
      this.status = 'Guardado ✓';
    } catch (e) {
      this.status = 'Error al guardar: ' + e;
    }
    this.emit();
  }

  /** Devuelve el contenido a aplicar, o null si no hay nada que deshacer. */
  undo(live: Content): Content | null {
    this.commitNow(live);
    const c = this.history.undo();
    this.emit();
    return c;
  }

  redo(live: Content): Content | null {
    this.commitNow(live);
    const c = this.history.redo();
    this.emit();
    return c;
  }

  /** Apunta enseguida el estado actual (por si se pulsa Ctrl+Z justo después de escribir). */
  private commitNow(live: Content) {
    clearTimeout(this.historyTimer);
    this.history.record(live);
  }
}
