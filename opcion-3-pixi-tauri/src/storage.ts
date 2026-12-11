// Capa de almacenamiento local. La interfaz solo conoce este contrato;
// detrás puede estar Tauri (archivos en disco) o el navegador (localStorage).
// (Este archivo es idéntico en las opciones 1 y 3.)

import { convertFileSrc, invoke, isTauri } from '@tauri-apps/api/core';
import { open } from '@tauri-apps/plugin-dialog';
import { isImage, parseBoard, serializeBoard, type Attachment, type Board, type BoardMeta } from './model';
import type { WebAccess } from './web';

export interface Storage extends WebAccess {
  /** Carpeta de tableros actual (para mostrarla al usuario) */
  readonly vault: string;
  readonly canAttach: boolean;
  readonly canChooseVault: boolean;
  /** Abre el selector de carpetas. Devuelve true si se cambió de carpeta. */
  chooseVault(): Promise<boolean>;
  listBoards(): Promise<BoardMeta[]>;
  loadBoard(id: string): Promise<Board | null>;
  saveBoard(board: Board): Promise<void>;
  deleteBoard(id: string): Promise<void>;
  /** Último tablero abierto en esta carpeta */
  lastBoard: string | null;
  /** Abre el selector de archivos y copia los elegidos a la carpeta de adjuntos */
  pickAttachments(): Promise<Attachment[]>;
  /** Copia archivos (por ruta) a la carpeta de adjuntos */
  importPaths(paths: string[]): Promise<Attachment[]>;
  /** Guarda en adjuntos/ un archivo que no está en disco (una imagen pegada) */
  saveFile(file: File): Promise<Attachment | null>;
  openAttachment(a: Attachment): Promise<void>;
  /** URL para previsualizar imágenes adjuntas, o null */
  previewUrl(a: Attachment): string | null;
  /** Abre una dirección web en el navegador del sistema */
  openUrl(url: string): Promise<void>;
}

/** El último tablero abierto se recuerda por carpeta, en el propio navegador de la app. */
function lastBoardFor(getVault: () => string) {
  return {
    get lastBoard() {
      try {
        return localStorage.getItem('corcho:ultimo:' + getVault());
      } catch {
        return null;
      }
    },
    set lastBoard(id: string | null) {
      try {
        if (id) localStorage.setItem('corcho:ultimo:' + getVault(), id);
      } catch {
        /* sin almacenamiento: no pasa nada */
      }
    },
  };
}

async function tauriStorage(): Promise<Storage> {
  let vault = await invoke<string>('get_vault');
  let attachDir = await invoke<string>('attachments_dir');
  const importPaths = (paths: string[]) =>
    Promise.all(paths.map((path) => invoke<Attachment>('import_attachment', { path })));
  const last = lastBoardFor(() => vault);
  return {
    get vault() {
      return vault;
    },
    canAttach: true,
    canChooseVault: true,
    async chooseVault() {
      const picked = await open({ directory: true, title: 'Elegir carpeta de tableros', defaultPath: vault });
      if (!picked || Array.isArray(picked) || picked === vault) return false;
      vault = await invoke<string>('set_vault', { path: picked });
      attachDir = await invoke<string>('attachments_dir');
      return true;
    },
    listBoards: () => invoke<BoardMeta[]>('list_boards'),
    loadBoard: async (id) => parseBoard(await invoke<string | null>('load_board', { id }), id),
    saveBoard: (board) => invoke('save_board', { id: board.id, json: serializeBoard(board) }),
    deleteBoard: (id) => invoke('delete_board', { id }),
    get lastBoard() {
      return last.lastBoard;
    },
    set lastBoard(id) {
      last.lastBoard = id;
    },
    importPaths,
    async pickAttachments() {
      const picked = await open({ multiple: true, title: 'Adjuntar archivos' });
      if (!picked) return [];
      return importPaths(Array.isArray(picked) ? picked : [picked]);
    },
    async saveFile(file) {
      // los bytes van tal cual (sin pasar a JSON); el nombre, en una cabecera
      const data = new Uint8Array(await file.arrayBuffer());
      return invoke<Attachment>('save_attachment', data, { headers: { 'x-name': encodeURIComponent(file.name || 'imagen.png') } });
    },
    openAttachment: (a) => invoke('open_attachment', { stored: a.stored }),
    previewUrl: (a) => (isImage(a.name) ? convertFileSrc(attachDir + a.stored) : null),
    canWeb: true,
    fetchPage: (url) => invoke<string>('fetch_page', { url }),
    downloadAttachment: (url, name) => invoke<Attachment>('download_attachment', { url, name }),
    openUrl: (url) => invoke('open_url', { url }),
  };
}

function browserStorage(): Storage {
  const PREFIX = 'corcho:tablero:';
  const last = lastBoardFor(() => 'navegador');
  return {
    vault: 'localStorage del navegador (modo desarrollo)',
    canAttach: false,
    canChooseVault: false,
    chooseVault: async () => false,
    async listBoards() {
      const out: BoardMeta[] = [];
      for (let i = 0; i < localStorage.length; i++) {
        const key = localStorage.key(i)!;
        if (!key.startsWith(PREFIX)) continue;
        const id = key.slice(PREFIX.length);
        const b = parseBoard(localStorage.getItem(key), id);
        if (b) out.push({ id, name: b.name });
      }
      return out.sort((a, b) => a.name.localeCompare(b.name));
    },
    loadBoard: async (id) => parseBoard(localStorage.getItem(PREFIX + id), id),
    saveBoard: async (board) => localStorage.setItem(PREFIX + board.id, serializeBoard(board)),
    deleteBoard: async (id) => localStorage.removeItem(PREFIX + id),
    get lastBoard() {
      return last.lastBoard;
    },
    set lastBoard(id) {
      last.lastBoard = id;
    },
    pickAttachments: async () => {
      alert('Los adjuntos solo funcionan en la app de escritorio (npm run app).');
      return [];
    },
    importPaths: async () => [],
    saveFile: async () => null,
    openAttachment: async () => {},
    previewUrl: () => null,
    canWeb: false,
    fetchPage: async () => null,
    downloadAttachment: async () => null,
    openUrl: async (url) => void window.open(url, '_blank', 'noopener'),
  };
}

export const createStorage = (): Promise<Storage> =>
  isTauri() ? tauriStorage() : Promise.resolve(browserStorage());
