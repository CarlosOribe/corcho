// Modelo de datos del tablero. Es independiente de la interfaz:
// cualquier vista (Svelte, React, Pixi...) lee y escribe este mismo formato.
// (Este archivo es idéntico en las tres versiones.)

export type Attachment = {
  /** Nombre original del archivo */
  name: string;
  /** Nombre con el que se guardó dentro de la carpeta `adjuntos/` */
  stored: string;
  size: number;
};

// ---------- Tipos de tarjeta ----------
export const CARD_KINDS = [
  { id: 'nota', name: 'Nota', icon: '🗒', w: 230 },
  { id: 'mini', name: 'Nota mini', icon: '▫', w: 150 },
  { id: 'titulo', name: 'Cartulina de título', icon: '🅣', w: 360 },
  { id: 'foto', name: 'Foto (polaroid)', icon: '📷', w: 250 },
  { id: 'web', name: 'Enlace web', icon: '🌐', w: 270 },
] as const;

export type CardKind = (typeof CARD_KINDS)[number]['id'];
export const kindInfo = (k: CardKind) => CARD_KINDS.find((x) => x.id === k) ?? CARD_KINDS[0];

/** Ancho mínimo y máximo al redimensionar una tarjeta */
export const MIN_W = 130;
export const MAX_W = 640;

/** Enlace web guardado en la tarjeta: título y descripción van en title/body, la imagen en adjuntos/ */
export type WebInfo = { url: string; site: string; image: Attachment | null };

export type Idea = {
  id: string;
  x: number;
  y: number;
  title: string;
  /** Texto en Markdown (negritas, listas, - [ ] tareas, [[enlaces]], #etiquetas) */
  body: string;
  /** Índice de color dentro de la paleta del tema (0-4) */
  color: number;
  /** Inclinación en grados (solo se nota en los temas que la usan) */
  tilt: number;
  attachments: Attachment[];
  /** Id de otro tablero al que lleva esta idea, o null */
  board: string | null;
  kind: CardKind;
  /** Ancho elegido por el usuario, o null para el ancho de su tipo */
  w: number | null;
  /** Solo en las tarjetas de enlace web */
  web: WebInfo | null;
};

export const cardWidth = (i: Pick<Idea, 'kind' | 'w'>) => i.w ?? kindInfo(i.kind).w;

/** Zona: rectángulo con título para agrupar tarjetas. Al moverla se mueven las tarjetas de dentro. */
export type Group = {
  id: string;
  x: number;
  y: number;
  w: number;
  h: number;
  title: string;
  color: number;
};

// ---------- Tipos de hilo ----------
// El color de cada tipo lo pone el tema (--k-<id> en themes.css, `kinds` en canvasThemes.ts).
export const LINK_KINDS = [
  { id: 'rel', name: 'Relación', arrow: false },
  { id: 'causa', name: 'Causa', arrow: true },
  { id: 'depende', name: 'Depende de', arrow: true },
  { id: 'apoya', name: 'Apoya', arrow: true },
  { id: 'contradice', name: 'Contradice', arrow: false },
] as const;

export type LinkKind = (typeof LINK_KINDS)[number]['id'];

export const hasArrow = (k: LinkKind) => LINK_KINDS.find((x) => x.id === k)?.arrow ?? false;

export type Link = {
  id: string;
  from: string;
  to: string;
  kind: LinkKind;
  /** Texto corto que se ve sobre el hilo */
  label: string;
};

export const THEMES = [
  { id: 'corcho', name: 'Corcho' },
  { id: 'pizarra', name: 'Pizarra' },
  { id: 'papel', name: 'Papel' },
  { id: 'neon', name: 'Neón' },
] as const;

export type ThemeId = (typeof THEMES)[number]['id'];

export type Board = {
  version: 3;
  /** También es el nombre del archivo: tableros/<id>.json */
  id: string;
  name: string;
  theme: ThemeId;
  ideas: Idea[];
  links: Link[];
  groups: Group[];
};

export type BoardMeta = { id: string; name: string };

export const COLOR_COUNT = 5;

export const uid = () => crypto.randomUUID();

export const randomTilt = () => Math.round((Math.random() * 6 - 3) * 10) / 10;

export function newIdea(x: number, y: number, partial: Partial<Idea> = {}): Idea {
  return {
    id: uid(),
    x,
    y,
    title: 'Nueva idea',
    body: '',
    color: Math.floor(Math.random() * COLOR_COUNT),
    tilt: randomTilt(),
    attachments: [],
    board: null,
    kind: 'nota',
    w: null,
    web: null,
    ...partial,
  };
}

export const newGroup = (x: number, y: number, w = 560, h = 380, partial: Partial<Group> = {}): Group => ({
  id: uid(),
  x,
  y,
  w,
  h,
  title: 'Zona',
  color: Math.floor(Math.random() * COLOR_COUNT),
  ...partial,
});

export const newLink = (from: string, to: string, partial: Partial<Link> = {}): Link => ({
  id: uid(),
  from,
  to,
  kind: 'rel',
  label: '',
  ...partial,
});

export function emptyBoard(name: string, theme: ThemeId = 'corcho', ideas: Idea[] = []): Board {
  return { version: 3, id: uid(), name, theme, ideas, links: [], groups: [] };
}

export function sampleBoard(): Board {
  const a = newIdea(0, 0, { title: 'Proyecto: tablero de ideas', body: 'Organizar ideas como en un corcho, **sin depender de internet**. #proyecto', color: 0 });
  const b = newIdea(340, -60, { title: 'Temas visuales', body: 'Corcho, pizarra, papel, neón… cambia arriba a la izquierda.', color: 1 });
  const c = newIdea(320, 220, { title: 'Conexiones', body: 'Arrastra desde la chincheta de una tarjeta hasta otra, o escribe [[Adjuntos]] en el texto. Haz clic en un hilo para darle tipo y etiqueta.', color: 2 });
  const d = newIdea(-320, 200, { title: 'Adjuntos', body: 'Usa 📎 o suelta archivos encima de una tarjeta.', color: 3 });
  const e = newIdea(-300, -140, { title: 'Local primero', body: 'Todo se guarda en archivos JSON en la carpeta que elijas. #proyecto', color: 4 });
  const f = newIdea(700, 120, {
    title: 'Por hacer',
    body: '- [x] Elegir un tema\n- [ ] Probar las zonas\n- [ ] Pegar una imagen con Ctrl+V',
    color: 0,
    kind: 'mini',
  });
  return {
    ...emptyBoard('Principal', 'corcho', [a, b, c, d, e, f]),
    links: [
      newLink(a.id, b.id),
      newLink(a.id, c.id, { kind: 'causa', label: 'se ve en' }),
      newLink(a.id, d.id),
      newLink(c.id, d.id),
      newLink(e.id, a.id, { kind: 'apoya' }),
    ],
    groups: [newGroup(660, 40, 320, 300, { title: 'Pendiente', color: 1 })],
  };
}

/** Genera muchas ideas para probar el rendimiento. */
export function stressIdeas(n: number, offsetX: number): { ideas: Idea[]; links: Link[] } {
  const cols = Math.ceil(Math.sqrt(n));
  const ideas = Array.from({ length: n }, (_, i) =>
    newIdea(offsetX + (i % cols) * 260, Math.floor(i / cols) * 200, {
      title: `Idea #${i + 1}`,
      body: 'Tarjeta generada para la prueba de rendimiento.',
    }),
  );
  const links: Link[] = [];
  for (let i = 1; i < n; i++) {
    if (Math.random() < 0.6) {
      const j = Math.max(0, i - 1 - Math.floor(Math.random() * cols));
      links.push(newLink(ideas[j].id, ideas[i].id));
    }
  }
  return { ideas, links };
}

// ---------- Normalización (mismo orden de campos siempre) ----------
// Sirve para leer archivos antiguos y para comparar estados en el historial de deshacer.

export const normalizeIdea = (i: Partial<Idea> & { id: string }): Idea => ({
  id: i.id,
  x: Number(i.x) || 0,
  y: Number(i.y) || 0,
  title: i.title ?? '',
  body: i.body ?? '',
  color: i.color ?? 0,
  tilt: i.tilt ?? 0,
  attachments: Array.isArray(i.attachments) ? i.attachments : [],
  board: i.board ?? null,
  kind: CARD_KINDS.some((k) => k.id === i.kind) ? (i.kind as CardKind) : 'nota',
  w: typeof i.w === 'number' && i.w > 0 ? Math.min(MAX_W, Math.max(MIN_W, i.w)) : null,
  web: i.web && typeof i.web.url === 'string' ? { url: i.web.url, site: i.web.site ?? '', image: i.web.image ?? null } : null,
});

export const normalizeGroup = (g: Partial<Group> & { id: string }): Group => ({
  id: g.id,
  x: Number(g.x) || 0,
  y: Number(g.y) || 0,
  w: Math.max(120, Number(g.w) || 400),
  h: Math.max(80, Number(g.h) || 300),
  title: g.title ?? '',
  color: g.color ?? 0,
});

export const normalizeLink = (l: Partial<Link> & { id: string; from: string; to: string }): Link => ({
  id: l.id,
  from: l.from,
  to: l.to,
  kind: LINK_KINDS.some((k) => k.id === l.kind) ? (l.kind as LinkKind) : 'rel',
  label: l.label ?? '',
});

export function parseBoard(json: string | null, id: string): Board | null {
  if (!json) return null;
  try {
    const b = JSON.parse(json);
    if (![1, 2, 3].includes(b?.version) || !Array.isArray(b.ideas) || !Array.isArray(b.links)) return null;
    const ideas: Idea[] = b.ideas.map(normalizeIdea);
    const ids = new Set(ideas.map((i) => i.id));
    return {
      version: 3,
      id,
      name: typeof b.name === 'string' && b.name ? b.name : 'Principal',
      theme: THEMES.some((t) => t.id === b.theme) ? b.theme : 'corcho',
      ideas,
      links: b.links.map(normalizeLink).filter((l: Link) => ids.has(l.from) && ids.has(l.to)),
      groups: Array.isArray(b.groups) ? b.groups.map(normalizeGroup) : [],
    };
  } catch {
    return null;
  }
}

export const serializeBoard = (b: Board) => JSON.stringify(b, null, 2);

// ---------- Historial (deshacer / rehacer) ----------

/** Lo que se puede deshacer: el contenido del tablero (no el tema ni la cámara). */
export type Content = { name: string; ideas: Idea[]; links: Link[]; groups: Group[] };

export const contentKey = (c: Content) =>
  JSON.stringify({
    name: c.name,
    ideas: c.ideas.map(normalizeIdea),
    links: c.links.map(normalizeLink),
    groups: (c.groups ?? []).map(normalizeGroup),
  });

/**
 * Guarda instantáneas del tablero. Cada cambio se apunta con `record()` (conviene
 * llamarlo con un pequeño retraso para que escribir o arrastrar cuente como un solo paso).
 * Al deshacer, la vista vuelve a llamar a `record()` con el mismo estado y no pasa nada,
 * porque se compara con el estado actual.
 */
export class History {
  private stack: string[] = [];
  private i = -1;
  constructor(private limit = 200) {}

  reset(c: Content) {
    this.stack = [contentKey(c)];
    this.i = 0;
  }

  record(c: Content) {
    const key = contentKey(c);
    if (key === this.stack[this.i]) return false;
    this.stack = this.stack.slice(0, this.i + 1);
    this.stack.push(key);
    if (this.stack.length > this.limit) this.stack.shift();
    this.i = this.stack.length - 1;
    return true;
  }

  undo(): Content | null {
    if (this.i <= 0) return null;
    return JSON.parse(this.stack[--this.i]);
  }

  redo(): Content | null {
    if (this.i >= this.stack.length - 1) return null;
    return JSON.parse(this.stack[++this.i]);
  }

  get canUndo() {
    return this.i > 0;
  }
  get canRedo() {
    return this.i < this.stack.length - 1;
  }
}

/** ¿Ctrl+Z / Ctrl+Shift+Z / Ctrl+Y? Devuelve 'undo', 'redo' o null. */
export function historyKey(e: KeyboardEvent): 'undo' | 'redo' | null {
  if (!(e.ctrlKey || e.metaKey) || e.altKey) return null;
  const k = e.key.toLowerCase();
  if (k === 'z') return e.shiftKey ? 'redo' : 'undo';
  if (k === 'y') return 'redo';
  return null;
}

// ---------- Geometría del hilo ----------
// Un hilo "cuelga" un poco por la gravedad, como un hilo real entre chinchetas:
// una curva cuadrática con el punto de control por debajo del centro.

export type Pt = { x: number; y: number };

export function threadCurve(a: Pt, b: Pt) {
  const sag = Math.min(90, Math.hypot(b.x - a.x, b.y - a.y) * 0.12);
  const c = { x: (a.x + b.x) / 2, y: (a.y + b.y) / 2 + sag * 2 };
  // punto medio de la curva (t = 0.5); ahí la tangente es paralela a a→b
  const mid = { x: 0.25 * a.x + 0.5 * c.x + 0.25 * b.x, y: 0.25 * a.y + 0.5 * c.y + 0.25 * b.y };
  return { a, b, c, mid, path: `M ${a.x},${a.y} Q ${c.x},${c.y} ${b.x},${b.y}` };
}

/** Triángulo de la flecha en el centro del hilo, apuntando de a hacia b. */
export function arrowPoints(a: Pt, b: Pt, mid: Pt, size = 7): [Pt, Pt, Pt] {
  const len = Math.hypot(b.x - a.x, b.y - a.y) || 1;
  const dx = (b.x - a.x) / len;
  const dy = (b.y - a.y) / len;
  return [
    { x: mid.x + dx * size, y: mid.y + dy * size },
    { x: mid.x - dx * size - dy * size * 0.85, y: mid.y - dy * size + dx * size * 0.85 },
    { x: mid.x - dx * size + dy * size * 0.85, y: mid.y - dy * size - dx * size * 0.85 },
  ];
}

/** Distancia de un punto al hilo (curva a→c→b), recorriéndola en tramos rectos. */
export function curveDistance(p: Pt, a: Pt, c: Pt, b: Pt, steps = 32): number {
  let best = Infinity;
  let prev = a;
  for (let i = 1; i <= steps; i++) {
    const t = i / steps;
    const q = {
      x: (1 - t) ** 2 * a.x + 2 * (1 - t) * t * c.x + t ** 2 * b.x,
      y: (1 - t) ** 2 * a.y + 2 * (1 - t) * t * c.y + t ** 2 * b.y,
    };
    best = Math.min(best, segmentDistance(p, prev, q));
    prev = q;
  }
  return best;
}

function segmentDistance(p: Pt, a: Pt, b: Pt) {
  const dx = b.x - a.x;
  const dy = b.y - a.y;
  const len2 = dx * dx + dy * dy;
  const t = len2 ? Math.max(0, Math.min(1, ((p.x - a.x) * dx + (p.y - a.y) * dy) / len2)) : 0;
  return Math.hypot(p.x - (a.x + dx * t), p.y - (a.y + dy * t));
}

export const arrowPath = (pts: [Pt, Pt, Pt]) => `M ${pts.map((p) => `${p.x},${p.y}`).join(' L ')} Z`;

// ---------- Adjuntos ----------

const IMAGE_EXT = /\.(png|jpe?g|gif|webp|avif|bmp|svg)$/i;
export const isImage = (name: string) => IMAGE_EXT.test(name);

export function fileIcon(name: string): string {
  if (isImage(name)) return '🖼️';
  if (/\.pdf$/i.test(name)) return '📕';
  if (/\.(mp3|wav|ogg|flac|m4a)$/i.test(name)) return '🎵';
  if (/\.(mp4|mkv|webm|mov|avi)$/i.test(name)) return '🎬';
  if (/\.(md|txt|docx?|odt|rtf)$/i.test(name)) return '📝';
  if (/\.(zip|rar|7z|tar|gz)$/i.test(name)) return '🗜️';
  return '📄';
}

export function formatSize(bytes: number): string {
  if (bytes < 1024) return `${bytes} B`;
  if (bytes < 1024 ** 2) return `${(bytes / 1024).toFixed(0)} KB`;
  return `${(bytes / 1024 ** 2).toFixed(1)} MB`;
}

// ---------- Etiquetas (#tags) ----------

const TAG_RE = /(^|[\s(,;])#([\p{L}\p{N}_\-/]+)/gu;

/** Etiquetas de un texto, en minúsculas y sin repetir */
export function tagsOf(text: string): string[] {
  const out = new Set<string>();
  for (const m of text.matchAll(TAG_RE)) out.add(m[2].toLowerCase());
  return [...out];
}

export const ideaTags = (i: Pick<Idea, 'title' | 'body'>) => tagsOf(i.title + '\n' + i.body);

/** Todas las etiquetas del tablero con cuántas tarjetas la usan (las más usadas primero) */
export function allTags(ideas: Pick<Idea, 'title' | 'body'>[]): { tag: string; count: number }[] {
  const count = new Map<string, number>();
  for (const i of ideas) for (const t of ideaTags(i)) count.set(t, (count.get(t) ?? 0) + 1);
  return [...count].map(([tag, n]) => ({ tag, count: n })).sort((a, b) => b.count - a.count || a.tag.localeCompare(b.tag));
}

// ---------- Filtro: búsqueda + etiqueta + enfoque ----------

export type Filter = {
  query: string;
  tag: string | null;
  /** Ideas que siguen visibles en el modo enfoque (la seleccionada y sus vecinas), o null */
  focus: Set<string> | null;
};

export const NO_FILTER: Filter = { query: '', tag: null, focus: null };

/** ¿La idea pasa el filtro? Las que no, se atenúan. */
export function ideaMatches(i: Idea, f: Filter): boolean {
  if (f.focus && !f.focus.has(i.id)) return false;
  if (f.tag && !ideaTags(i).includes(f.tag)) return false;
  const q = f.query.trim().toLowerCase();
  if (!q) return true;
  const text = `${i.title} ${i.body} ${i.attachments.map((a) => a.name).join(' ')} ${i.web?.url ?? ''} ${i.web?.site ?? ''}`;
  return text.toLowerCase().includes(q);
}

/** La idea y las que están unidas a ella por un hilo */
export function neighborhood(links: Pick<Link, 'from' | 'to'>[], id: string): Set<string> {
  const s = new Set([id]);
  for (const l of links) {
    if (l.from === id) s.add(l.to);
    if (l.to === id) s.add(l.from);
  }
  return s;
}

// ---------- Enlaces [[ ]] en el texto ----------

const WIKI_RE = /\[\[([^[\]\n]{1,120})\]\]/g;

export function wikiTargets(text: string): string[] {
  const out = new Set<string>();
  for (const m of text.matchAll(WIKI_RE)) {
    const t = m[1].trim();
    if (t) out.add(t);
  }
  return [...out];
}

export const sameTitle = (a: string, b: string) => a.trim().toLowerCase() === b.trim().toLowerCase();

/**
 * Lo que falta para que cada [[nombre]] del texto de `source` tenga su hilo:
 * si no hay ninguna idea con ese título, se crea una al lado.
 */
export function resolveWikiLinks(source: Idea, ideas: Idea[], links: Link[]): { ideas: Idea[]; links: Link[] } {
  const newIdeas: Idea[] = [];
  const newLinks: Link[] = [];
  const all = [...ideas];
  for (const name of wikiTargets(source.body)) {
    let target = all.find((i) => i.id !== source.id && sameTitle(i.title, name));
    if (!target) {
      target = newIdea(source.x + cardWidth(source) + 90, source.y + newIdeas.length * 150, { title: name, color: source.color });
      newIdeas.push(target);
      all.push(target);
    }
    const t = target.id;
    const exists = [...links, ...newLinks].some((l) => (l.from === source.id && l.to === t) || (l.from === t && l.to === source.id));
    if (!exists) newLinks.push(newLink(source.id, t));
  }
  return { ideas: newIdeas, links: newLinks };
}

// ---------- Listas de tareas (- [ ] / - [x]) ----------

const TASK_RE = /^(\s*[-*+] \[)( |x|X)(\] )/;

export function taskProgress(body: string): { done: number; total: number } {
  let done = 0;
  let total = 0;
  for (const line of body.split('\n')) {
    const m = TASK_RE.exec(line);
    if (!m) continue;
    total++;
    if (m[2] !== ' ') done++;
  }
  return { done, total };
}

/** Marca o desmarca la tarea número `n` (contando desde 0) */
export function toggleTask(body: string, n: number): string {
  let k = -1;
  return body
    .split('\n')
    .map((line) => {
      if (!TASK_RE.test(line) || ++k !== n) return line;
      return line.replace(TASK_RE, (_, a, c, b) => a + (c === ' ' ? 'x' : ' ') + b);
    })
    .join('\n');
}

// ---------- Copiar, pegar y duplicar ----------

type Clip = { corcho: 1; ideas: Idea[]; links: Link[]; groups: Group[] };

/** Texto para el portapapeles: las ideas, los hilos entre ellas y las zonas */
export function makeClip(ideas: Idea[], links: Link[], groups: Group[] = []): string | null {
  if (!ideas.length && !groups.length) return null;
  const ids = new Set(ideas.map((i) => i.id));
  const clip: Clip = { corcho: 1, ideas, links: links.filter((l) => ids.has(l.from) && ids.has(l.to)), groups };
  return JSON.stringify(clip);
}

export function parseClip(text: string): Clip | null {
  if (!text.startsWith('{"corcho":1')) return null;
  try {
    const c = JSON.parse(text);
    return {
      corcho: 1,
      ideas: (c.ideas ?? []).map(normalizeIdea),
      links: (c.links ?? []).map(normalizeLink),
      groups: (c.groups ?? []).map(normalizeGroup),
    };
  } catch {
    return null;
  }
}

/**
 * Copias nuevas (ids nuevos) de lo copiado. Si se da `at`, la esquina de arriba a la
 * izquierda queda ahí; si no, se desplaza un poco respecto al original.
 */
export function cloneClip(clip: Clip, at: Pt | null, offset = 30): { ideas: Idea[]; links: Link[]; groups: Group[] } {
  const xs = [...clip.ideas.map((i) => i.x), ...clip.groups.map((g) => g.x)];
  const ys = [...clip.ideas.map((i) => i.y), ...clip.groups.map((g) => g.y)];
  const dx = at ? at.x - Math.min(...xs) : offset;
  const dy = at ? at.y - Math.min(...ys) : offset;
  const map = new Map<string, string>();
  const ideas = clip.ideas.map((i) => {
    const id = uid();
    map.set(i.id, id);
    return { ...i, id, x: i.x + dx, y: i.y + dy, attachments: [...i.attachments] };
  });
  const links = clip.links.map((l) => ({ ...l, id: uid(), from: map.get(l.from)!, to: map.get(l.to)! }));
  const groups = clip.groups.map((g) => ({ ...g, id: uid(), x: g.x + dx, y: g.y + dy }));
  return { ideas, links, groups };
}

const URL_RE = /^https?:\/\/[^\s]+$/i;
export const isUrl = (text: string) => URL_RE.test(text.trim());

/** Texto pegado → idea: la primera línea es el título y el resto el texto */
export function ideaFromText(text: string): Partial<Idea> {
  const lines = text.replace(/\r/g, '').trim().split('\n');
  const first = lines[0].trim();
  if (lines.length === 1 && first.length > 80) return { title: '', body: first };
  return { title: first.slice(0, 120), body: lines.slice(1).join('\n').trim() };
}

// ---------- Zonas ----------

export type Rect = { x: number; y: number; w: number; h: number };

/** Ideas cuyo centro (de la parte de arriba) cae dentro de la zona */
export function ideasInGroup(g: Rect, ideas: Pick<Idea, 'id' | 'x' | 'y' | 'kind' | 'w'>[]): string[] {
  return ideas
    .filter((i) => {
      const cx = i.x + cardWidth(i) / 2;
      const cy = i.y + 30;
      return cx >= g.x && cx <= g.x + g.w && cy >= g.y && cy <= g.y + g.h;
    })
    .map((i) => i.id);
}

/** Zona que rodea unos rectángulos (las tarjetas seleccionadas), con margen y sitio para el título */
export function groupAround(rects: Rect[], pad = 36): Rect {
  const x0 = Math.min(...rects.map((r) => r.x)) - pad;
  const y0 = Math.min(...rects.map((r) => r.y)) - pad - 34;
  const x1 = Math.max(...rects.map((r) => r.x + r.w)) + pad;
  const y1 = Math.max(...rects.map((r) => r.y + r.h)) + pad;
  return { x: x0, y: y0, w: x1 - x0, h: y1 - y0 };
}
