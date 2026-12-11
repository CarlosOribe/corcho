// Markdown sencillo para el texto de las tarjetas. Sin dependencias y sin framework.
// (Este archivo es idéntico en las tres versiones.)
//
// Admite, línea a línea:
//   # Título   ## Subtítulo   ### Apartado
//   - lista  * lista  1. lista numerada   (con sangría para anidar)
//   - [ ] tarea   - [x] tarea hecha
//   > cita        ---  (línea separadora)
// y dentro de cada línea:
//   **negrita**  *cursiva*  `código`  ~~tachado~~
//   [[Otra idea]]  #etiqueta  https://enlaces

export type Inline = {
  t: string;
  b?: boolean;
  i?: boolean;
  code?: boolean;
  s?: boolean;
  /** [[enlace]] a otra idea */
  wiki?: string;
  /** #etiqueta (en minúsculas) */
  tag?: string;
  url?: string;
};

export type Block = {
  kind: 'p' | 'h1' | 'h2' | 'h3' | 'li' | 'ol' | 'task' | 'quote' | 'hr' | 'blank';
  /** Nivel de sangría de las listas (0, 1, 2…) */
  depth: number;
  /** Número de la lista numerada */
  num?: number;
  checked?: boolean;
  /** Número de tarea dentro del texto (para marcarla con toggleTask) */
  task?: number;
  inl: Inline[];
};

const INLINE_RE =
  /(\*\*([^*]+)\*\*)|(\*([^*\s][^*]*?)\*)|(`([^`]+)`)|(~~([^~]+)~~)|(\[\[([^[\]\n]{1,120})\]\])|((^|[\s(,;])#([\p{L}\p{N}_\-/]+))|(https?:\/\/[^\s<>()]+[^\s<>().,;:!?'"])/gu;

export function parseInline(text: string): Inline[] {
  const out: Inline[] = [];
  let last = 0;
  const push = (x: Inline) => {
    if (x.t) out.push(x);
  };
  for (const m of text.matchAll(INLINE_RE)) {
    let start = m.index!;
    if (m[11] !== undefined) {
      // #etiqueta: el carácter de antes (espacio, paréntesis…) es texto normal
      push({ t: text.slice(last, start) + m[12] });
      push({ t: '#' + m[13], tag: m[13].toLowerCase() });
      last = start + m[0].length;
      continue;
    }
    push({ t: text.slice(last, start) });
    if (m[1]) push({ t: m[2], b: true });
    else if (m[3]) push({ t: m[4], i: true });
    else if (m[5]) push({ t: m[6], code: true });
    else if (m[7]) push({ t: m[8], s: true });
    else if (m[9]) push({ t: m[10].trim(), wiki: m[10].trim() });
    else if (m[14]) push({ t: m[14], url: m[14] });
    start += m[0].length;
    last = start;
  }
  push({ t: text.slice(last) });
  return out;
}

export function parseMarkdown(src: string): Block[] {
  const blocks: Block[] = [];
  let task = 0;
  for (const raw of src.replace(/\r/g, '').split('\n')) {
    const indent = raw.match(/^\s*/)![0].replace(/\t/g, '  ').length;
    const depth = Math.min(4, Math.floor(indent / 2));
    const line = raw.trim();
    let m: RegExpExecArray | null;
    if (!line) blocks.push({ kind: 'blank', depth: 0, inl: [] });
    else if (/^(-{3,}|\*{3,})$/.test(line)) blocks.push({ kind: 'hr', depth: 0, inl: [] });
    else if ((m = /^(#{1,3}) (.*)$/.exec(line))) blocks.push({ kind: `h${m[1].length}` as 'h1', depth: 0, inl: parseInline(m[2]) });
    else if ((m = /^[-*+] \[( |x|X)\] ?(.*)$/.exec(line)))
      blocks.push({ kind: 'task', depth, checked: m[1] !== ' ', task: task++, inl: parseInline(m[2]) });
    else if ((m = /^[-*+] (.*)$/.exec(line))) blocks.push({ kind: 'li', depth, inl: parseInline(m[1]) });
    else if ((m = /^(\d{1,3})[.)] (.*)$/.exec(line))) blocks.push({ kind: 'ol', depth, num: Number(m[1]), inl: parseInline(m[2]) });
    else if ((m = /^> ?(.*)$/.exec(line))) blocks.push({ kind: 'quote', depth: 0, inl: parseInline(m[1]) });
    else blocks.push({ kind: 'p', depth: 0, inl: parseInline(line) });
  }
  // las líneas vacías del final no ocupan sitio
  while (blocks.length && blocks[blocks.length - 1].kind === 'blank') blocks.pop();
  return blocks;
}

// ---------- HTML (opciones 1 y 2) ----------

const esc = (s: string) => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

function inlineHtml(x: Inline): string {
  const t = esc(x.t);
  if (x.wiki) return `<a class="md-wiki" data-wiki="${esc(x.wiki)}">${t}</a>`;
  if (x.tag) return `<a class="md-tag" data-tag="${esc(x.tag)}">${t}</a>`;
  if (x.url) return `<a class="md-url" data-url="${esc(x.url)}" title="${esc(x.url)}">${esc(shortUrl(x.url))}</a>`;
  if (x.code) return `<code>${t}</code>`;
  if (x.b) return `<strong>${t}</strong>`;
  if (x.i) return `<em>${t}</em>`;
  if (x.s) return `<s>${t}</s>`;
  return t;
}

export const shortUrl = (u: string) => {
  const s = u.replace(/^https?:\/\/(www\.)?/, '');
  return s.length > 38 ? s.slice(0, 36) + '…' : s;
};

/**
 * HTML del texto. Todo el texto del usuario va escapado. Los elementos que se pueden
 * pulsar llevan data-task, data-wiki, data-tag o data-url.
 */
export function markdownToHtml(src: string): string {
  return parseMarkdown(src)
    .map((b) => {
      const inner = b.inl.map(inlineHtml).join('');
      const d = b.depth ? ` style="--d:${b.depth}"` : '';
      switch (b.kind) {
        case 'blank':
          return '<div class="md-blank"></div>';
        case 'hr':
          return '<hr class="md-hr">';
        case 'h1':
        case 'h2':
        case 'h3':
          return `<div class="md-${b.kind}">${inner}</div>`;
        case 'li':
          return `<div class="md-li"${d}><span class="md-bullet">•</span><span>${inner}</span></div>`;
        case 'ol':
          return `<div class="md-li"${d}><span class="md-bullet">${b.num}.</span><span>${inner}</span></div>`;
        case 'task':
          return `<div class="md-li md-task${b.checked ? ' done' : ''}"${d}><span class="md-check" data-task="${b.task}" role="checkbox" aria-checked="${!!b.checked}"></span><span>${inner}</span></div>`;
        case 'quote':
          return `<div class="md-quote">${inner}</div>`;
        default:
          return `<div class="md-p">${inner}</div>`;
      }
    })
    .join('');
}

// ---------- Texto con etiquetas para PixiJS (opción 3) ----------
// PixiJS dibuja estilos con etiquetas propias (<_b>…</_b>). Para que el texto del usuario
// no se confunda con ellas, "<_" se separa con un carácter invisible.

const pixiEsc = (s: string) => s.replace(/<_/g, '<​_').replace(/<\/_/g, '<​/_');

export function inlinePixi(inl: Inline[]): string {
  return inl
    .map((x) => {
      const t = pixiEsc(x.url ? shortUrl(x.url) : x.t);
      if (x.wiki) return `<_w>${t}</_w>`;
      if (x.tag) return `<_t>${t}</_t>`;
      if (x.url) return `<_u>${t}</_u>`;
      if (x.code) return `<_c>${t}</_c>`;
      if (x.b) return `<_b>${t}</_b>`;
      if (x.i) return `<_i>${t}</_i>`;
      if (x.s) return `<_s>${t}</_s>`;
      return t;
    })
    .join('');
}

/** ¿Merece la pena interpretar el texto? (las tarjetas normales se dibujan más rápido sin hacerlo) */
export const looksLikeMarkdown = (s: string) => /[*_`~#[>]|^\s*([-+]|\d+[.)]) /m.test(s) || /https?:\/\//.test(s);

/** Qué se pulsó dentro del texto en HTML: una tarea, un [[enlace]], una #etiqueta o una URL */
export function mdTarget(target: EventTarget | null): { task?: number; wiki?: string; tag?: string; url?: string } | null {
  const el = target instanceof Element ? target.closest<HTMLElement>('[data-task], [data-wiki], [data-tag], [data-url]') : null;
  if (!el) return null;
  const d = el.dataset;
  if (d.task !== undefined) return { task: Number(d.task) };
  if (d.wiki) return { wiki: d.wiki };
  if (d.tag) return { tag: d.tag };
  if (d.url) return { url: d.url };
  return null;
}
