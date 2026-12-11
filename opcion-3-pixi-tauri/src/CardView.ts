// Una tarjeta dibujada en WebGL. Solo sabe dibujarse a partir de una Idea y un tema.

import { Container, Graphics, Rectangle, Sprite, Text, Texture, type TextStyleOptions } from 'pixi.js';
import type { CanvasTheme } from './canvasThemes';
import { cardWidth, isImage, taskProgress, type Attachment, type Idea } from './model';
import { inlinePixi, looksLikeMarkdown, parseMarkdown, shortUrl } from './markdown';

const TEXT_RES = 2; // nitidez del texto al hacer zoom
const PAD_BOTTOM = 12;
const WEB_IMG_H = 130;
const CHECK = 13;

/** Zona pulsable de una casilla de tarea, en coordenadas de la tarjeta */
type TaskHit = { task: number; x: number; y: number; w: number; h: number };

// ---------- Imágenes (fotos y vistas previas web) ----------
// Se cargan una vez y se comparten entre tarjetas. Al terminar se avisa para redibujar.
const textures = new Map<string, Texture | 'loading' | 'error'>();
let onTextureReady = () => {};
export const setTextureListener = (f: () => void) => (onTextureReady = f);

function textureFor(url: string | null): Texture | null {
  if (!url) return null;
  const t = textures.get(url);
  if (t instanceof Texture) return t;
  if (t) return null;
  textures.set(url, 'loading');
  const load = (cors: boolean) => {
    const img = new Image();
    if (cors) img.crossOrigin = 'anonymous';
    img.onload = () => {
      textures.set(url, Texture.from(img));
      onTextureReady();
    };
    img.onerror = () => (cors ? load(false) : textures.set(url, 'error'));
    img.src = url;
  };
  load(true);
  return null;
}

/** Recorta la textura para que cubra un hueco w×h sin deformarse (como object-fit: cover) */
function cover(sprite: Sprite, tex: Texture, w: number, h: number) {
  sprite.texture = tex;
  const s = Math.max(w / tex.width, h / tex.height);
  sprite.scale.set(s);
  sprite.position.set((w - tex.width * s) / 2, (h - tex.height * s) / 2);
}

export class CardView extends Container {
  readonly ideaId: string;
  w = 230;
  h = 100;
  /** Casillas de tarea dibujadas (para marcarlas con un clic) */
  tasks: TaskHit[] = [];
  private bg = new Graphics();
  /**
   * Zona de clic: exactamente el rectángulo de la tarjeta. Si se usara el dibujo, la sombra y el
   * marco de selección (que sobresalen unos píxeles) taparían los hilos que pasan junto al borde.
   */
  private hit = new Container();
  private media = new Container();
  private mediaMask = new Graphics();
  private mediaSprite = new Sprite();
  private mediaText = new Text({ text: '', resolution: TEXT_RES });
  private title = new Text({ text: '', resolution: TEXT_RES });
  private body = new Container();
  private deco = new Graphics();
  /** Textos pequeños (sitio web, contador de tareas): se rehacen en cada dibujo */
  private notes = new Container();
  private footer = new Text({ text: '', resolution: TEXT_RES });
  private pin = new Graphics();
  /** Enlace a otro tablero (se puede pulsar) */
  private badge = new Graphics();
  private badgeText = new Text({ text: '', resolution: TEXT_RES });
  private lowDetail = false;
  private resizer = new Graphics();
  private lastBodyKey = '';

  constructor(idea: Idea) {
    super();
    this.ideaId = idea.id;
    this.eventMode = 'static';
    this.cursor = 'grab';
    this.cullable = true; // no se dibuja si está fuera de la pantalla
    this.media.addChild(this.mediaSprite, this.mediaMask, this.mediaText);
    this.mediaSprite.mask = this.mediaMask;
    this.addChild(this.hit, this.bg, this.media, this.title, this.deco, this.notes, this.body, this.footer, this.badge, this.badgeText, this.pin, this.resizer);
    for (const c of [this.bg, this.media, this.title, this.deco, this.footer]) c.eventMode = 'none';
    this.hit.eventMode = 'static';
    this.hit.label = 'card';
    this.body.eventMode = 'none';
    this.notes.eventMode = 'none';
    this.badge.eventMode = 'static';
    this.badge.cursor = 'pointer';
    this.badge.label = 'badge';
    this.badgeText.eventMode = 'none'; // el clic sobre el texto debe llegar al enlace, no a la tarjeta
    this.pin.eventMode = 'static';
    this.pin.cursor = 'crosshair';
    this.pin.label = 'pin';
    this.resizer.eventMode = 'static';
    this.resizer.cursor = 'ew-resize';
    this.resizer.label = 'resize';
  }

  /**
   * Nivel de detalle: muy alejado el texto no se lee y es lo más caro de dibujar,
   * así que la tarjeta se queda en papel, color y chincheta.
   */
  setLowDetail(low: boolean) {
    if (low === this.lowDetail) return;
    this.lowDetail = low;
    for (const c of [this.title, this.body, this.deco, this.notes, this.footer, this.badgeText, this.mediaText]) c.renderable = !low;
  }

  /** Posición de la chincheta en coordenadas del mundo (para los hilos). */
  pinWorld(): { x: number; y: number } {
    const ly = 6 - this.h / 2;
    const s = Math.sin(this.rotation);
    const c = Math.cos(this.rotation);
    return { x: this.x - ly * s, y: this.y + ly * c };
  }

  /** Pasa un punto del mundo a coordenadas de la tarjeta (sin girar) */
  toLocal2(wx: number, wy: number) {
    const s = Math.sin(-this.rotation);
    const c = Math.cos(-this.rotation);
    const dx = wx - this.x;
    const dy = wy - this.y;
    return { x: dx * c - dy * s + this.w / 2, y: dx * s + dy * c + this.h / 2 };
  }

  /** Número de tarea bajo un punto del mundo, o null */
  taskAt(wx: number, wy: number): number | null {
    const q = this.toLocal2(wx, wy);
    // las casillas se guardan en coordenadas del bloque de texto
    const p = { x: q.x - this.body.x, y: q.y - this.body.y };
    if (!this.body.visible) return null;
    for (const t of this.tasks) if (p.x >= t.x - 4 && p.x <= t.x + t.w + 4 && p.y >= t.y - 3 && p.y <= t.y + t.h + 3) return t.task;
    return null;
  }

  /**
   * `linkName`: nombre del tablero enlazado; null si ya no existe.
   * `preview`: URL de una imagen adjunta (para fotos y enlaces web).
   */
  draw(
    idea: Idea,
    t: CanvasTheme,
    selected: boolean,
    dimmed: boolean,
    linkName: string | null,
    preview: (a: Attachment) => string | null,
  ) {
    const color = t.colors[idea.color % t.colors.length];
    const kind = idea.kind;
    const w = cardWidth(idea);
    this.w = w;
    const padX = kind === 'mini' ? 10 : kind === 'foto' ? 12 : kind === 'titulo' ? 18 : 14;
    const inner = w - padX * 2;
    const titleScale = kind === 'mini' ? 0.78 : kind === 'titulo' ? 1.9 : kind === 'foto' ? 0.85 : 1;
    const bodySize = t.bodySize * (kind === 'mini' ? 0.92 : 1);
    const center = kind === 'titulo' || kind === 'foto';
    let y = kind === 'mini' ? 15 : kind === 'titulo' ? 26 : kind === 'foto' ? 12 : 20;

    // ---- Foto (polaroid) o vista previa web ----
    const photo = kind === 'foto' ? idea.attachments.find((a) => isImage(a.name)) : undefined;
    const files = photo ? idea.attachments.filter((a) => a !== photo) : idea.attachments;
    this.media.visible = false;
    this.mediaText.visible = false;
    if (kind === 'foto' || (kind === 'web' && idea.web)) {
      const mh = kind === 'foto' ? inner : WEB_IMG_H;
      const url = kind === 'foto' ? (photo ? preview(photo) : null) : idea.web?.image ? preview(idea.web.image) : null;
      const tex = textureFor(url);
      if (tex || kind === 'foto') {
        this.media.visible = true;
        this.media.position.set(padX, y);
        this.mediaMask.clear().roundRect(0, 0, inner, mh, kind === 'foto' ? 1 : t.radius / 2).fill({ color: 0xffffff });
        this.mediaSprite.visible = !!tex;
        if (tex) cover(this.mediaSprite, tex, inner, mh);
        else {
          // sin imagen todavía: un hueco con una indicación
          this.mediaText.visible = true;
          this.mediaText.text = photo ? '📷' : 'Sin foto\nEdítala para elegir una imagen';
          this.mediaText.style = { fontFamily: 'Inter, sans-serif', fontSize: 12, fill: t.fg, align: 'center' };
          this.mediaText.alpha = 0.6;
          this.mediaText.position.set((inner - this.mediaText.width) / 2, (mh - this.mediaText.height) / 2);
        }
        y += mh + (kind === 'foto' ? 8 : 7);
      }
    }

    const g = this.deco.clear();
    for (const c of this.notes.removeChildren()) c.destroy();

    // ---- Título ----
    const rawTitle = idea.title || (kind === 'foto' ? '' : ' ');
    this.title.text = t.titleUpper ? rawTitle.toUpperCase() : rawTitle;
    this.title.style = {
      fontFamily: kind === 'foto' ? 'Caveat, cursive' : t.titleFont,
      fontSize: t.titleSize * titleScale,
      fontWeight: kind === 'foto' ? '700' : t.titleWeight,
      fill: t.titleUseColor ? color : t.fg,
      letterSpacing: t.titleUpper ? 1 : 0,
      wordWrap: true,
      wordWrapWidth: inner,
      breakWords: true,
      align: center ? 'center' : 'left',
      lineHeight: t.titleSize * titleScale * (kind === 'titulo' ? 1.05 : 1.2),
    };
    this.title.position.set(center ? padX + (inner - this.title.width) / 2 : padX, y);
    if (kind === 'web' && idea.web) {
      // el sitio va encima del título, en pequeño
      const site = this.sub(`🌐 ${idea.web.site || shortUrl(idea.web.url)}`, t, 11);
      site.position.set(padX, y);
      y += site.height + 4;
      this.title.position.y = y;
    }
    if (rawTitle) y += this.title.height + 4;

    // ---- Texto en Markdown ----
    let body = idea.body;
    if (kind === 'web' && body.length > 220) body = body.slice(0, 217).trimEnd() + '…';
    const key = `${body}|${inner}|${bodySize}|${t.bodyFont}|${t.fg}|${color}|${kind}`;
    if (key !== this.lastBodyKey) {
      this.lastBodyKey = key;
      this.layoutBody(body, t, inner, bodySize, color, center);
    }
    this.body.position.set(padX, y);
    this.body.visible = body.length > 0;
    if (this.body.visible) y += this.body.height;

    // ---- Progreso de las tareas ----
    const prog = taskProgress(idea.body);
    if (prog.total) {
      y += 9;
      const label = this.sub(`${prog.done}/${prog.total}`, t, 11);
      const barW = inner - label.width - 8;
      const full = prog.done === prog.total;
      g.roundRect(padX, y, barW, 5, 2.5).fill({ color: 0x808080, alpha: 0.3 });
      if (prog.done) g.roundRect(padX, y, (barW * prog.done) / prog.total, 5, 2.5).fill({ color: full ? 0x2d9d55 : t.fg, alpha: full ? 1 : 0.7 });
      label.position.set(padX + barW + 8, y - 4);
      y += 6;
    }

    // ---- Adjuntos ----
    const n = files.length;
    this.footer.visible = n > 0;
    if (n) {
      this.footer.text = `📎 ${n} adjunto${n > 1 ? 's' : ''} · ${files[0].name}${n > 1 ? '…' : ''}`;
      this.footer.style = { fontFamily: 'Inter, sans-serif', fontSize: 11, fill: t.fg, wordWrap: true, wordWrapWidth: inner };
      this.footer.alpha = 0.65;
      this.footer.position.set(padX, y + 8);
      y += 8 + this.footer.height;
    }

    // ---- Enlace a otro tablero ----
    const linked = idea.board !== null;
    this.badge.visible = this.badgeText.visible = linked;
    this.badge.clear();
    if (linked) {
      const name = linkName ?? 'tablero borrado';
      const max = Math.max(8, Math.floor(inner / 8));
      this.badgeText.text = '↗  ' + (name.length > max ? name.slice(0, max - 1) + '…' : name);
      this.badgeText.style = { fontFamily: t.bodyFont, fontSize: Math.min(t.bodySize, 14) + (t.bodyFont.startsWith('Caveat') ? 2 : 0), fontWeight: '600', fill: t.fg };
      const bh = 28;
      const by = y + 10;
      this.badge.roundRect(padX, by, inner, bh, 8).fill({ color: 0x808080, alpha: 0.12 });
      dashedRect(this.badge, padX, by, inner, bh, 5, 4, { width: 1.5, color: t.fg, alpha: 0.55 });
      this.badgeText.position.set(padX + 9, by + (bh - this.badgeText.height) / 2);
      this.badgeText.alpha = linkName ? 0.9 : 0.45;
      y = by + bh;
    }

    const h = (this.h = Math.max(kind === 'mini' ? 56 : 80, y + PAD_BOTTOM));
    this.hit.hitArea = new Rectangle(0, 0, w, h);

    // ---- Fondo, sombra y borde ----
    const b = this.bg.clear();
    if (t.shadow === 'paper') {
      b.roundRect(3, 8, w - 2, h, t.radius).fill({ color: 0x000000, alpha: 0.14 });
      b.roundRect(1, 3, w, h, t.radius).fill({ color: 0x000000, alpha: 0.18 });
    } else if (t.shadow === 'soft') {
      b.roundRect(0, 6, w, h, t.radius).fill({ color: 0x000000, alpha: 0.06 });
    } else if (t.shadow === 'glow') {
      for (let i = 3; i >= 1; i--) b.roundRect(-i * 3, -i * 3, w + i * 6, h + i * 6, t.radius + i * 3).fill({ color, alpha: 0.05 });
    }
    // la polaroid es siempre de papel claro
    const fill = kind === 'foto' && t.fillMode === 'color' ? 0xfbfaf6 : color;
    if (t.fillMode === 'color') b.roundRect(0, 0, w, h, t.radius).fill({ color: fill });
    else b.roundRect(0, 0, w, h, t.radius).fill({ color: t.darkFill, alpha: t.darkFillAlpha });
    if (kind === 'foto' && !this.mediaSprite.visible && this.media.visible) {
      // hueco de la foto vacía
      b.roundRect(padX, this.media.y, inner, inner, 1).fill({ color: 0x000000, alpha: 0.1 });
    }

    if (t.border.width > 0) {
      const borderColor = t.fillMode === 'dark' ? color : 0x000000;
      const alpha = t.fillMode === 'dark' ? 1 : 0.08;
      if (t.border.dashed) dashedRect(b, 0, 0, w, h, 8, 6, { width: t.border.width, color: borderColor, alpha });
      else b.roundRect(0, 0, w, h, t.radius).stroke({ width: t.border.width, color: borderColor, alpha });
    }
    if (selected) b.roundRect(-6, -6, w + 12, h + 12, t.radius + 6).stroke({ width: 2, color: t.selected });

    // ---- Asa para cambiar el ancho (visible al seleccionar) ----
    const r = this.resizer.clear();
    r.visible = selected;
    if (selected) {
      r.rect(w - 12, h - 12, 18, 18).fill({ color: 0xffffff, alpha: 0.001 });
      r.moveTo(w - 3, h - 11).lineTo(w - 3, h - 3).lineTo(w - 11, h - 3).stroke({ width: 2, color: t.fg, alpha: 0.6 });
    }

    // ---- Chincheta ----
    const p = this.pin.clear();
    const pc = t.pin.useCardColor ? color : t.pin.color;
    if (t.pin.shadow) p.circle(w / 2 + 2.5, 9, t.pin.size).fill({ color: 0x000000, alpha: 0.35 });
    if (t.pin.useCardColor) p.circle(w / 2, 6, t.pin.size + 4).fill({ color: pc, alpha: 0.25 });
    p.circle(w / 2, 6, t.pin.size).fill({ color: pc });
    p.circle(w / 2 - t.pin.size * 0.3, 6 - t.pin.size * 0.3, t.pin.size * 0.35).fill({ color: t.pin.hi, alpha: 0.8 });
    // zona de clic más grande que el dibujo
    p.circle(w / 2, 6, 14).fill({ color: 0xffffff, alpha: 0.001 });

    // ---- Transformación: gira alrededor del centro ----
    this.pivot.set(w / 2, h / 2);
    this.position.set(idea.x + w / 2, idea.y + h / 2);
    this.rotation = ((idea.tilt * t.tilt) / 180) * Math.PI;
    this.alpha = dimmed ? 0.18 : 1;
  }

  /** Texto pequeño y apagado (sitio web, contador de tareas). Se crea en la capa de decoración. */
  private sub(text: string, t: CanvasTheme, size: number) {
    const s = new Text({ text, resolution: TEXT_RES, style: { fontFamily: 'Inter, sans-serif', fontSize: size, fontWeight: '600', fill: t.fg } });
    s.alpha = 0.6;
    this.notes.addChild(s);
    return s;
  }

  /** Coloca el texto bloque a bloque: párrafos, títulos, listas, tareas y citas */
  private layoutBody(src: string, t: CanvasTheme, width: number, size: number, cardColor: number, center: boolean) {
    for (const c of this.body.removeChildren()) c.destroy({ children: true });
    this.tasks = [];
    if (!src) return;
    const lh = size * 1.45;
    const base: TextStyleOptions = {
      fontFamily: t.bodyFont,
      fontSize: size,
      lineHeight: lh,
      fill: t.fg,
      wordWrap: true,
      breakWords: true,
      align: center ? 'center' : 'left',
    };

    // Texto sin formato: un solo Text (más rápido con miles de tarjetas)
    if (!looksLikeMarkdown(src)) {
      this.body.addChild(new Text({ text: src, resolution: TEXT_RES, style: { ...base, wordWrapWidth: width } }));
      return;
    }

    const muted = mix(t.fg, cardColor, 0.45);
    const tagStyles: Record<string, TextStyleOptions> = {
      _b: { fontWeight: '700' },
      _i: { fontStyle: 'italic' },
      _s: { fill: muted },
      _c: { fontFamily: 'ui-monospace, monospace', fontSize: size * 0.9 },
      _w: { fontWeight: '700', fill: t.titleUseColor ? cardColor : t.fg },
      _t: { fontWeight: '700', fill: muted },
      _u: { fill: muted },
    };
    const g = new Graphics();
    this.body.addChild(g);
    let y = 0;
    for (const b of parseMarkdown(src)) {
      if (b.kind === 'blank') {
        y += lh * 0.4;
        continue;
      }
      if (b.kind === 'hr') {
        g.moveTo(0, y + 6).lineTo(width, y + 6).stroke({ width: 1, color: t.fg, alpha: 0.25 });
        y += 12;
        continue;
      }
      const indent = b.depth * 14;
      let x = indent;
      const head = b.kind === 'h1' ? 1.35 : b.kind === 'h2' ? 1.18 : b.kind === 'h3' ? 1.05 : 0;
      if (b.kind === 'li' || b.kind === 'ol') {
        const mark = new Text({ text: b.kind === 'li' ? '•' : `${b.num}.`, resolution: TEXT_RES, style: base });
        mark.alpha = 0.7;
        mark.position.set(x, y);
        this.body.addChild(mark);
        x += Math.max(size * 0.8, mark.width + 5);
      } else if (b.kind === 'task') {
        const cy = y + (lh - CHECK) / 2;
        g.roundRect(x, cy, CHECK, CHECK, 3).stroke({ width: 1.5, color: t.fg, alpha: 0.7 });
        if (b.checked) g.roundRect(x + 3, cy + 3, CHECK - 6, CHECK - 6, 1.5).fill({ color: t.fg });
        this.tasks.push({ task: b.task!, x, y: cy, w: CHECK, h: CHECK });
        x += CHECK + 7;
      } else if (b.kind === 'quote') {
        x += 10;
      }
      const style: TextStyleOptions = {
        ...base,
        wordWrapWidth: Math.max(30, width - x),
        tagStyles,
        ...(head ? { fontSize: size * head, lineHeight: size * head * 1.25, fontWeight: '700' } : {}),
        ...(b.kind === 'quote' ? { fontStyle: 'italic' } : {}),
      };
      const text = new Text({ text: inlinePixi(b.inl), resolution: TEXT_RES, style });
      text.position.set(center && !x ? (width - text.width) / 2 : x, y);
      if (b.kind === 'task' && b.checked) text.alpha = 0.5;
      if (b.kind === 'quote') {
        text.alpha = 0.8;
        g.rect(indent, y + 2, 3, text.height - 4).fill({ color: t.fg, alpha: 0.6 });
      }
      this.body.addChild(text);
      y += text.height + (head ? 2 : 0);
    }
  }

  containsWorld(wx: number, wy: number): boolean {
    const p = this.toLocal2(wx, wy);
    return p.x >= 0 && p.x <= this.w && p.y >= 0 && p.y <= this.h;
  }
}

/** Mezcla dos colores (0 = a, 1 = b) */
function mix(a: number, b: number, k: number) {
  const ch = (c: number, s: number) => (c >> s) & 255;
  const m = (s: number) => Math.round(ch(a, s) * (1 - k) + ch(b, s) * k) << s;
  return m(16) | m(8) | m(0);
}

export function dashedRect(
  g: Graphics,
  x: number,
  y: number,
  w: number,
  h: number,
  dash: number,
  gap: number,
  stroke: { width: number; color: number; alpha: number },
) {
  const edges: [number, number, number, number][] = [
    [x, y, x + w, y],
    [x + w, y, x + w, y + h],
    [x + w, y + h, x, y + h],
    [x, y + h, x, y],
  ];
  for (const [x1, y1, x2, y2] of edges) {
    const len = Math.hypot(x2 - x1, y2 - y1);
    for (let d = 0; d < len; d += dash + gap) {
      const a = d / len;
      const b = Math.min(d + dash, len) / len;
      g.moveTo(x1 + (x2 - x1) * a, y1 + (y2 - y1) * a).lineTo(x1 + (x2 - x1) * b, y1 + (y2 - y1) * b);
    }
  }
  g.stroke(stroke);
}
