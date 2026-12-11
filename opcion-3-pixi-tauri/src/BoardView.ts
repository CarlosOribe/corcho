// Escena WebGL del tablero: fondo, zonas, hilos y tarjetas, con pan, zoom, arrastre,
// selección múltiple y conexiones.

import { Application, Container, CullerPlugin, extensions, Graphics, Text, Texture, TilingSprite, type FederatedPointerEvent } from 'pixi.js';
import { CardView, dashedRect, setTextureListener } from './CardView';
import { CANVAS_THEMES, type CanvasTheme } from './canvasThemes';
import {
  MAX_W,
  MIN_W,
  arrowPoints,
  cardWidth,
  curveDistance,
  groupAround,
  hasArrow,
  ideaMatches,
  ideasInGroup,
  neighborhood,
  newGroup,
  newIdea,
  newLink,
  resolveWikiLinks,
  threadCurve,
  toggleTask,
  type Attachment,
  type Board,
  type Content,
  type Group,
  type Idea,
  type Link,
  type LinkKind,
  type ThemeId,
} from './model';

extensions.add(CullerPlugin);

type P = { x: number; y: number };
type Mode =
  | { kind: 'none' }
  | { kind: 'pan'; sx: number; sy: number; wx: number; wy: number }
  | { kind: 'band'; from: P; add: boolean }
  | { kind: 'drag'; from: P; cards: Map<string, P>; zones: Map<string, P>; moved: boolean }
  | { kind: 'connect'; from: string }
  | { kind: 'resize'; id: string; from: P; w0: number }
  | { kind: 'zoneResize'; id: string; from: P; w0: number; h0: number };

const DOUBLE_CLICK_MS = 320;
const ZONE_BAR = 40;

type LabelView = { box: Container; bg: Graphics; text: Text; key: string };

/** Zona: rectángulo con título. Solo la barra del título y la esquina reciben el ratón. */
class ZoneView extends Container {
  readonly groupId: string;
  private gfx = new Graphics();
  private title = new Text({ text: '', resolution: 2 });
  readonly bar = new Graphics();
  readonly corner = new Graphics();

  constructor(id: string) {
    super();
    this.groupId = id;
    this.eventMode = 'passive';
    this.gfx.eventMode = 'none';
    this.title.eventMode = 'none';
    this.bar.eventMode = 'static';
    this.bar.cursor = 'grab';
    this.bar.label = 'zonebar';
    this.corner.eventMode = 'static';
    this.corner.cursor = 'nwse-resize';
    this.corner.label = 'zoneresize';
    this.addChild(this.gfx, this.title, this.bar, this.corner);
  }

  draw(g: Group, t: CanvasTheme, selected: boolean) {
    const c = t.colors[g.color % t.colors.length];
    const r = t.radius + 10;
    this.position.set(g.x, g.y);
    this.gfx.clear().roundRect(0, 0, g.w, g.h, r).fill({ color: c, alpha: 0.16 });
    dashedRect(this.gfx, 0, 0, g.w, g.h, 9, 6, { width: 2, color: c, alpha: 1 });
    if (selected) this.gfx.roundRect(-3, -3, g.w + 6, g.h + 6, r + 3).stroke({ width: 2, color: t.selected });
    this.title.text = g.title || 'Zona';
    this.title.style = {
      fontFamily: t.titleFont,
      fontSize: 22,
      fontWeight: '700',
      fill: t.fillMode === 'dark' ? c : t.fg === 0x1d1d1f ? 0x1d1d1f : 0xffffff,
      dropShadow: t.fg === 0x1d1d1f ? undefined : { alpha: 0.35, blur: 2, distance: 1, angle: Math.PI / 2 },
    };
    this.title.alpha = g.title ? 1 : 0.5;
    this.title.position.set(14, (ZONE_BAR - this.title.height) / 2);
    this.bar.clear().rect(0, 0, g.w, ZONE_BAR).fill({ color: 0xffffff, alpha: 0.001 });
    this.corner
      .clear()
      .rect(g.w - 18, g.h - 18, 22, 22)
      .fill({ color: 0xffffff, alpha: 0.001 })
      .moveTo(g.w - 6, g.h - 15)
      .lineTo(g.w - 6, g.h - 6)
      .lineTo(g.w - 15, g.h - 6)
      .stroke({ width: 2, color: c });
  }
}

/** Fotogramas extra que se dibujan tras el último cambio antes de parar */
const QUIET_FRAMES = 12;
/** Por debajo de este zoom las tarjetas se dibujan sin texto (ver CardView.setLowDetail) */
const LOW_DETAIL_SCALE = 0.35;

export class BoardView {
  readonly app = new Application();
  readonly world = new Container();
  private bg!: TilingSprite;
  private zoneLayer = new Container();
  private linkGfx = new Graphics();
  private tempGfx = new Graphics();
  private labelLayer = new Container();
  private cardLayer = new Container();
  private cards = new Map<string, CardView>();
  private zones = new Map<string, ZoneView>();
  private labels = new Map<string, LabelView>();

  boardId = '';
  name = '';
  ideas = new Map<string, Idea>();
  links: Link[] = [];
  groups = new Map<string, Group>();
  themeId: ThemeId = 'corcho';
  private theme: CanvasTheme = CANVAS_THEMES.corcho;
  /** Tarjetas seleccionadas */
  readonly selected = new Set<string>();
  selectedZone: string | null = null;
  selectedLink: string | null = null;
  private query = '';
  tag: string | null = null;
  focusMode = false;
  private dimmed = new Set<string>();
  private mode: Mode = { kind: 'none' };
  private _linksDirty = true;
  /** Hay que redibujar los hilos (y, por tanto, pintar un fotograma) */
  private get linksDirty() {
    return this._linksDirty;
  }
  private set linksDirty(v: boolean) {
    this._linksDirty = v;
    if (v) this.invalidate();
  }
  /** Fotogramas seguidos sin cambios: al llegar a QUIET_FRAMES se para el bucle de dibujo */
  private quietFrames = 0;
  private lowDetail = false;
  private lastDown = { time: 0, target: '', x: 0, y: 0 };
  /** Última posición del ratón en el mundo (para pegar donde está) */
  mouse: P = { x: 0, y: 0 };

  /** Se llama cada vez que cambia algo que hay que guardar */
  onChange = () => {};
  /** Doble clic sobre una tarjeta */
  onEdit = (_id: string) => {};
  /** Cambió la selección o la cámara (para recolocar el editor) */
  onViewChange = () => {};
  /** Clic en el enlace de una tarjeta a otro tablero */
  onFollow = (_boardId: string) => {};
  /** Nombre de un tablero (para dibujar los enlaces), o null si no existe */
  boardName: (id: string) => string | null = () => null;
  /** URL para ver una imagen adjunta */
  previewUrl: (a: Attachment) => string | null = () => null;

  async init(host: HTMLElement) {
    await this.app.init({
      resizeTo: host,
      antialias: true,
      autoDensity: true,
      resolution: window.devicePixelRatio || 1,
      preference: 'webgl',
    });
    host.appendChild(this.app.canvas);

    this.bg = new TilingSprite({ texture: Texture.WHITE, width: this.app.screen.width, height: this.app.screen.height });
    this.bg.eventMode = 'static';
    this.zoneLayer.eventMode = 'passive';
    this.world.addChild(this.zoneLayer, this.linkGfx, this.labelLayer, this.cardLayer, this.tempGfx);
    this.app.stage.addChild(this.bg, this.world);
    this.app.stage.eventMode = 'static';
    this.app.stage.hitArea = this.app.screen;
    this.app.renderer.on('resize', (w: number, h: number) => {
      this.bg.width = w;
      this.bg.height = h;
    });

    // Clic en el fondo. Se escucha en el escenario y no en la textura de fondo porque Pixi a veces
    // da el clic al escenario mismo; las tarjetas y las zonas detienen la propagación de los suyos.
    this.app.stage.on('pointerdown', (e) => this.onBackgroundDown(e));
    this.app.stage.on('globalpointermove', (e) => this.onMove(e));
    window.addEventListener('pointerup', (e) => this.onUp(e));
    this.app.canvas.addEventListener('wheel', (e) => this.onWheel(e), { passive: false });
    // cuando termina de cargar una foto, se redibujan las tarjetas
    setTextureListener(() => this.refreshCards());

    this.app.ticker.add(() => {
      if (this.linksDirty) this.drawLinks();
      // Dibujo a demanda: si nada cambia durante unos fotogramas se para el bucle
      // (antes se redibujaba todo 60 veces por segundo aunque el tablero estuviera quieto).
      if (++this.quietFrames > QUIET_FRAMES) this.app.ticker.stop();
    });
    // Cualquier entrada puede cambiar algo (hover, arrastre, cámara…): vuelve a dibujar
    for (const type of ['pointermove', 'pointerdown', 'pointerup', 'wheel', 'keydown', 'keyup', 'resize'])
      window.addEventListener(type, () => this.invalidate(), { capture: true, passive: true });
    this.app.renderer.on('resize', () => this.invalidate());
  }

  /** Pide fotogramas: el lienzo solo se dibuja mientras algo cambia */
  invalidate() {
    this.quietFrames = 0;
    if (!this.app.ticker.started) this.app.ticker.start();
  }

  /** ¿Se está dibujando ahora? (en reposo el bucle está parado) */
  get rendering() {
    return this.app.ticker.started;
  }

  // ---------- Datos ----------
  load(board: Board) {
    this.boardId = board.id;
    this.selected.clear();
    this.selectedZone = this.selectedLink = null;
    this.tag = null;
    this.setContent(board);
    this.setTheme(board.theme, false);
  }

  private setContent(c: Content) {
    for (const card of this.cards.values()) card.destroy({ children: true });
    for (const z of this.zones.values()) z.destroy({ children: true });
    this.cards.clear();
    this.zones.clear();
    this.name = c.name;
    this.ideas = new Map(c.ideas.map((i) => [i.id, { ...i }]));
    this.groups = new Map(c.groups.map((g) => [g.id, { ...g }]));
    this.links = c.links.filter((l) => this.ideas.has(l.from) && this.ideas.has(l.to)).map((l) => ({ ...l }));
    for (const g of this.groups.values()) this.mountZone(g);
    this.computeDimmed();
    for (const idea of this.ideas.values()) this.mountCard(idea);
    this.linksDirty = true;
  }

  toBoard(): Board {
    return { version: 3, id: this.boardId, theme: this.themeId, ...this.content() };
  }

  /** Lo que se puede deshacer */
  content(): Content {
    return { name: this.name, ideas: [...this.ideas.values()], links: this.links, groups: [...this.groups.values()] };
  }

  /** Aplica un estado del historial (deshacer / rehacer), conservando la cámara y la selección */
  restore(c: Content) {
    this.setContent(c);
    for (const id of [...this.selected]) if (!this.ideas.has(id)) this.selected.delete(id);
    if (this.selectedZone && !this.groups.has(this.selectedZone)) this.selectedZone = null;
    if (this.selectedLink && !this.links.some((l) => l.id === this.selectedLink)) this.selectedLink = null;
    this.refreshCards();
    this.onChange();
    this.onViewChange();
  }

  setName(name: string) {
    this.name = name;
    this.onChange();
  }

  /** Vuelve a dibujar las tarjetas (p. ej. cuando cambia el nombre de algún tablero) */
  refreshCards() {
    for (const id of this.cards.keys()) this.redraw(id);
    for (const id of this.zones.keys()) this.redrawZone(id);
  }

  updateLink(id: string, patch: Partial<Link>) {
    const link = this.links.find((l) => l.id === id);
    if (!link) return;
    Object.assign(link, patch);
    this.linksDirty = true;
    this.onChange();
  }

  get selectedLinkData(): Link | null {
    return this.links.find((l) => l.id === this.selectedLink) ?? null;
  }

  /** La única tarjeta seleccionada, o null */
  get selectedCard(): string | null {
    return this.selected.size === 1 ? [...this.selected][0] : null;
  }

  addIdeas(ideas: Idea[], links: Link[] = [], groups: Group[] = []) {
    for (const g of groups) {
      this.groups.set(g.id, g);
      this.mountZone(g);
    }
    for (const i of ideas) {
      this.ideas.set(i.id, i);
      this.mountCard(i);
    }
    this.links.push(...links);
    this.linksDirty = true;
    this.updateFilter();
    this.onChange();
  }

  /** Añade y deja seleccionado lo añadido (pegar, duplicar) */
  insert(c: { ideas: Idea[]; links: Link[]; groups: Group[] }) {
    this.addIdeas(c.ideas, c.links, c.groups);
    this.select(c.ideas.map((i) => i.id));
  }

  addIdeaAtWorld(x: number, y: number, partial: Partial<Idea> = {}): Idea {
    const idea = newIdea(x, y, partial);
    this.addIdeas([idea]);
    this.select([idea.id]);
    return idea;
  }

  addIdeaAtScreen(sx: number, sy: number, partial: Partial<Idea> = {}): Idea {
    const p = this.screenToWorld(sx, sy);
    const w = cardWidth({ kind: partial.kind ?? 'nota', w: partial.w ?? null });
    return this.addIdeaAtWorld(p.x - w / 2, p.y - 40, partial);
  }

  addZoneAtScreen(sx: number, sy: number) {
    const p = this.screenToWorld(sx, sy);
    const g = newGroup(p.x - 280, p.y - 190);
    this.addIdeas([], [], [g]);
    this.selectZone(g.id);
  }

  updateIdea(id: string, patch: Partial<Idea>) {
    const idea = this.ideas.get(id);
    if (!idea) return;
    Object.assign(idea, patch);
    this.updateFilter();
    this.redraw(id);
    this.linksDirty = true;
    this.onChange();
  }

  updateGroup(id: string, patch: Partial<Group>) {
    const g = this.groups.get(id);
    if (!g) return;
    Object.assign(g, patch);
    this.redrawZone(id);
    this.onChange();
  }

  colorSelection(color: number) {
    for (const id of this.selected) Object.assign(this.ideas.get(id)!, { color });
    this.refreshCards();
    this.onChange();
  }

  /** Crea una zona alrededor de las tarjetas seleccionadas */
  groupSelection() {
    const rects = [...this.selected].map((id) => {
      const c = this.cards.get(id)!;
      const i = this.ideas.get(id)!;
      return { x: i.x, y: i.y, w: c.w, h: c.h };
    });
    if (!rects.length) return;
    const r = groupAround(rects);
    const g = newGroup(r.x, r.y, r.w, r.h, { title: 'Zona' });
    this.addIdeas([], [], [g]);
  }

  /** Crea las ideas y los hilos de los [[enlaces]] escritos en una idea */
  resolveWiki(id: string) {
    const src = this.ideas.get(id);
    if (!src) return;
    const r = resolveWikiLinks(src, [...this.ideas.values()], this.links);
    if (r.ideas.length || r.links.length) this.addIdeas(r.ideas, r.links);
  }

  deleteSelected() {
    if (this.selected.size) {
      for (const id of this.selected) {
        this.ideas.delete(id);
        this.cards.get(id)?.destroy({ children: true });
        this.cards.delete(id);
      }
      this.links = this.links.filter((l) => !this.selected.has(l.from) && !this.selected.has(l.to));
      this.selected.clear();
    } else if (this.selectedZone) {
      this.groups.delete(this.selectedZone);
      this.zones.get(this.selectedZone)?.destroy({ children: true });
      this.zones.delete(this.selectedZone);
      this.selectedZone = null;
    } else if (this.selectedLink) {
      this.links = this.links.filter((l) => l.id !== this.selectedLink);
      this.selectedLink = null;
    } else return;
    this.linksDirty = true;
    this.updateFilter();
    this.onChange();
    this.onViewChange();
  }

  clear() {
    this.selected.clear();
    this.selectedZone = this.selectedLink = null;
    this.setContent({ name: this.name, ideas: [], links: [], groups: [] });
    this.onChange();
    this.onViewChange();
  }

  // ---------- Selección ----------
  select(ids: Iterable<string>, add = false) {
    const before = new Set(this.selected);
    if (!add) this.selected.clear();
    for (const id of ids) if (this.ideas.has(id)) this.selected.add(id);
    this.selectedLink = null;
    const zone = this.selectedZone;
    this.selectedZone = null;
    if (zone) this.redrawZone(zone);
    this.afterSelect(before);
  }

  selectAll() {
    this.select(this.ideas.keys());
  }

  selectZone(id: string | null) {
    const before = new Set(this.selected);
    this.selected.clear();
    const prev = this.selectedZone;
    this.selectedZone = id;
    this.selectedLink = null;
    if (prev) this.redrawZone(prev);
    if (id) this.redrawZone(id);
    this.afterSelect(before);
  }

  private selectLink(id: string | null) {
    const before = new Set(this.selected);
    this.selected.clear();
    const zone = this.selectedZone;
    this.selectedZone = null;
    if (zone) this.redrawZone(zone);
    this.selectedLink = id;
    this.afterSelect(before);
  }

  private afterSelect(before: Set<string>) {
    for (const id of before) if (!this.selected.has(id)) this.redraw(id);
    for (const id of this.selected) if (!before.has(id)) this.redraw(id);
    this.linksDirty = true;
    if (this.focusMode) this.updateFilter();
    this.onViewChange();
  }

  // ---------- Filtro: búsqueda, etiqueta y enfoque ----------
  setQuery(q: string) {
    this.query = q;
    this.updateFilter();
  }
  setTag(tag: string | null) {
    this.tag = tag;
    this.updateFilter();
  }
  setFocus(on: boolean) {
    this.focusMode = on;
    this.updateFilter();
  }

  private computeDimmed() {
    const sel = this.selectedCard;
    const focus = this.focusMode && sel ? neighborhood(this.links, sel) : null;
    const f = { query: this.query, tag: this.tag, focus };
    const out = new Set<string>();
    if (this.query.trim() || this.tag || focus) for (const i of this.ideas.values()) if (!ideaMatches(i, f)) out.add(i.id);
    const changed = out.size !== this.dimmed.size || [...out].some((id) => !this.dimmed.has(id));
    const old = this.dimmed;
    this.dimmed = out;
    return changed ? new Set([...old, ...out]) : null;
  }

  private updateFilter() {
    const changed = this.computeDimmed();
    if (!changed) return;
    for (const id of changed) {
      const card = this.cards.get(id);
      if (card) card.alpha = this.dimmed.has(id) ? 0.18 : 1;
    }
    this.linksDirty = true;
  }

  // ---------- Apariencia ----------
  setTheme(id: ThemeId, save = true) {
    this.themeId = id;
    this.theme = CANVAS_THEMES[id];
    const canvas = document.createElement('canvas');
    canvas.width = canvas.height = this.theme.tile;
    this.theme.paintBackground(canvas.getContext('2d')!, this.theme.tile);
    const old = this.bg.texture;
    this.bg.texture = Texture.from(canvas);
    if (old !== Texture.WHITE) old.destroy(true);
    this.refreshCards();
    this.syncBackground();
    this.linksDirty = true;
    if (save) this.onChange();
  }

  fitView() {
    if (!this.ideas.size && !this.groups.size) return;
    let x0 = Infinity, y0 = Infinity, x1 = -Infinity, y1 = -Infinity;
    for (const c of this.cards.values()) {
      x0 = Math.min(x0, c.x - c.w / 2);
      y0 = Math.min(y0, c.y - c.h / 2);
      x1 = Math.max(x1, c.x + c.w / 2);
      y1 = Math.max(y1, c.y + c.h / 2);
    }
    for (const g of this.groups.values()) {
      x0 = Math.min(x0, g.x);
      y0 = Math.min(y0, g.y);
      x1 = Math.max(x1, g.x + g.w);
      y1 = Math.max(y1, g.y + g.h);
    }
    const { width: w, height: h } = this.app.screen;
    const s = Math.min(1.2, Math.max(0.05, Math.min(w / (x1 - x0 + 200), h / (y1 - y0 + 200))));
    this.world.scale.set(s);
    this.world.position.set(w / 2 - ((x0 + x1) / 2) * s, h / 2 - ((y0 + y1) / 2) * s);
    this.syncBackground();
    this.onViewChange();
  }

  /** Centra la cámara en una tarjeta */
  centerOn(id: string) {
    const c = this.cards.get(id);
    if (!c) return;
    const s = Math.max(this.world.scale.x, 0.8);
    const { width: w, height: h } = this.app.screen;
    this.world.scale.set(s);
    this.world.position.set(w / 2 - c.x * s, h / 2 - c.y * s);
    this.syncBackground();
    this.onViewChange();
  }

  get stats() {
    return { ideas: this.ideas.size, links: this.links.length, fps: Math.round(this.app.ticker.FPS) };
  }

  // ---------- Coordenadas ----------
  screenToWorld(sx: number, sy: number) {
    return { x: (sx - this.world.x) / this.world.scale.x, y: (sy - this.world.y) / this.world.scale.y };
  }

  worldToScreen(wx: number, wy: number) {
    return { x: wx * this.world.scale.x + this.world.x, y: wy * this.world.scale.y + this.world.y };
  }

  cardAtScreen(sx: number, sy: number): string | null {
    const p = this.screenToWorld(sx, sy);
    const children = this.cardLayer.children as CardView[];
    for (let i = children.length - 1; i >= 0; i--) if (children[i].containsWorld(p.x, p.y)) return children[i].ideaId;
    return null;
  }

  cardScreenRect(id: string) {
    const c = this.cards.get(id);
    if (!c) return null;
    const tl = this.worldToScreen(c.x - c.w / 2, c.y - c.h / 2);
    const br = this.worldToScreen(c.x + c.w / 2, c.y + c.h / 2);
    return { x: tl.x, y: tl.y, w: br.x - tl.x, h: br.y - tl.y };
  }

  // ---------- Internos ----------
  private mountCard(idea: Idea) {
    const card = new CardView(idea);
    card.setLowDetail(this.lowDetail);
    card.on('pointerdown', (e) => this.onCardDown(e, card));
    this.cards.set(idea.id, card);
    this.cardLayer.addChild(card);
    this.redraw(idea.id);
  }

  private mountZone(g: Group) {
    const z = new ZoneView(g.id);
    z.bar.on('pointerdown', (e) => this.onZoneDown(e, g.id));
    z.corner.on('pointerdown', (e) => {
      e.stopPropagation();
      const grp = this.groups.get(g.id)!;
      this.selectZone(g.id);
      this.mode = { kind: 'zoneResize', id: g.id, from: this.screenToWorld(e.global.x, e.global.y), w0: grp.w, h0: grp.h };
    });
    this.zones.set(g.id, z);
    this.zoneLayer.addChild(z);
    this.redrawZone(g.id);
  }

  private redraw(id: string) {
    const idea = this.ideas.get(id);
    const card = this.cards.get(id);
    if (idea && card)
      card.draw(idea, this.theme, this.selected.has(id), this.dimmed.has(id), idea.board ? this.boardName(idea.board) : null, this.previewUrl);
    this.invalidate();
  }

  private redrawZone(id: string) {
    const g = this.groups.get(id);
    const z = this.zones.get(id);
    if (g && z) z.draw(g, this.theme, this.selectedZone === id);
    this.invalidate();
  }

  /** Dos clics seguidos sobre lo mismo y casi en el mismo sitio */
  private isDoubleClick(target: string, e: FederatedPointerEvent) {
    const now = performance.now();
    const { x, y } = e.global;
    const last = this.lastDown;
    const dbl = now - last.time < DOUBLE_CLICK_MS && last.target === target && Math.hypot(x - last.x, y - last.y) < 8;
    this.lastDown = { time: dbl ? 0 : now, target, x, y };
    return dbl;
  }

  /** Empieza a mover las tarjetas seleccionadas (y las de dentro de las zonas que se arrastren) */
  private startDrag(e: FederatedPointerEvent, zoneIds: string[]) {
    const cards = new Map<string, P>();
    for (const id of this.selected) {
      const i = this.ideas.get(id)!;
      cards.set(id, { x: i.x, y: i.y });
    }
    const zones = new Map<string, P>();
    for (const zid of zoneIds) {
      const g = this.groups.get(zid)!;
      zones.set(zid, { x: g.x, y: g.y });
      for (const id of ideasInGroup(g, [...this.ideas.values()])) {
        const i = this.ideas.get(id)!;
        if (!cards.has(id)) cards.set(id, { x: i.x, y: i.y });
      }
    }
    this.mode = { kind: 'drag', from: this.screenToWorld(e.global.x, e.global.y), cards, zones, moved: false };
  }

  private onCardDown(e: FederatedPointerEvent, card: CardView) {
    e.stopPropagation();
    const id = card.ideaId;
    const label = e.target?.label;
    if (label === 'pin') {
      this.mode = { kind: 'connect', from: id };
      return;
    }
    const board = this.ideas.get(id)?.board;
    if (label === 'badge' && board) {
      if (this.boardName(board)) this.onFollow(board);
      return;
    }
    const p = this.screenToWorld(e.global.x, e.global.y);
    if (label === 'resize') {
      this.mode = { kind: 'resize', id, from: p, w0: card.w };
      return;
    }
    const task = card.taskAt(p.x, p.y);
    if (task !== null) {
      const idea = this.ideas.get(id)!;
      this.updateIdea(id, { body: toggleTask(idea.body, task) });
      return;
    }
    if (this.isDoubleClick(id, e)) {
      this.onEdit(id);
      return;
    }
    const toggle = e.ctrlKey || e.metaKey || e.shiftKey;
    if (toggle) {
      if (this.selected.has(id)) {
        const rest = [...this.selected].filter((x) => x !== id);
        this.select(rest);
        return;
      }
      this.select([id], true);
    } else if (!this.selected.has(id)) this.select([id]);
    // traer al frente
    for (const sid of this.selected) this.cardLayer.addChild(this.cards.get(sid)!);
    this.startDrag(e, []);
    card.cursor = 'grabbing';
  }

  private onZoneDown(e: FederatedPointerEvent, id: string) {
    e.stopPropagation();
    if (this.isDoubleClick('z' + id, e)) {
      this.selectZone(id);
      this.onEdit('zone:' + id);
      return;
    }
    this.selectZone(id);
    this.startDrag(e, [id]);
  }

  private onBackgroundDown(e: FederatedPointerEvent) {
    if (this.isDoubleClick('bg', e)) {
      this.addIdeaAtScreen(e.global.x, e.global.y);
      return;
    }
    const p = this.screenToWorld(e.global.x, e.global.y);
    if (e.shiftKey) {
      // Shift + arrastrar: rectángulo de selección
      this.mode = { kind: 'band', from: p, add: e.ctrlKey || e.metaKey };
      return;
    }
    const link = this.labelAt(e.global.x, e.global.y) ?? this.linkNear(p.x, p.y);
    if (link) this.selectLink(link);
    else if (this.selected.size || this.selectedZone || this.selectedLink) this.select([]);
    this.mode = { kind: 'pan', sx: e.global.x, sy: e.global.y, wx: this.world.x, wy: this.world.y };
  }

  private onMove(e: FederatedPointerEvent) {
    const m = this.mode;
    const p = this.screenToWorld(e.global.x, e.global.y);
    this.mouse = p;
    if (m.kind === 'pan') {
      this.world.position.set(m.wx + e.global.x - m.sx, m.wy + e.global.y - m.sy);
      this.syncBackground();
      this.onViewChange();
    } else if (m.kind === 'drag') {
      const dx = p.x - m.from.x;
      const dy = p.y - m.from.y;
      for (const [id, s] of m.cards) {
        const idea = this.ideas.get(id)!;
        idea.x = s.x + dx;
        idea.y = s.y + dy;
        const card = this.cards.get(id)!;
        card.position.set(idea.x + card.w / 2, idea.y + card.h / 2);
        if (this.selected.has(id)) {
          card.rotation = 0; // se "endereza" al levantarla
          card.scale.set(1.04);
        }
      }
      for (const [id, s] of m.zones) {
        const g = this.groups.get(id)!;
        g.x = s.x + dx;
        g.y = s.y + dy;
        this.zones.get(id)!.position.set(g.x, g.y);
      }
      m.moved = true;
      this.linksDirty = true;
      this.onViewChange();
    } else if (m.kind === 'connect') {
      const from = this.cards.get(m.from)!.pinWorld();
      this.tempGfx.clear().moveTo(from.x, from.y).lineTo(p.x, p.y).stroke({ width: this.theme.thread.width, color: this.theme.thread.color, alpha: 0.6 });
    } else if (m.kind === 'band') {
      const s = 1 / this.world.scale.x;
      this.tempGfx
        .clear()
        .rect(Math.min(m.from.x, p.x), Math.min(m.from.y, p.y), Math.abs(p.x - m.from.x), Math.abs(p.y - m.from.y))
        .fill({ color: this.theme.selected, alpha: 0.12 })
        .stroke({ width: 1.5 * s, color: this.theme.selected });
    } else if (m.kind === 'resize') {
      const w = Math.round(Math.min(MAX_W, Math.max(MIN_W, m.w0 + p.x - m.from.x)));
      const idea = this.ideas.get(m.id)!;
      if (idea.w !== w) {
        idea.w = w;
        this.redraw(m.id);
        this.linksDirty = true;
        this.onViewChange();
      }
    } else if (m.kind === 'zoneResize') {
      const g = this.groups.get(m.id)!;
      g.w = Math.round(Math.max(180, m.w0 + p.x - m.from.x));
      g.h = Math.round(Math.max(110, m.h0 + p.y - m.from.y));
      this.redrawZone(m.id);
    }
  }

  private onUp(e: PointerEvent) {
    const m = this.mode;
    this.mode = { kind: 'none' };
    if (m.kind === 'drag') {
      for (const id of m.cards.keys()) {
        const card = this.cards.get(id);
        if (!card) continue;
        card.cursor = 'grab';
        card.scale.set(1);
        this.redraw(id);
      }
      if (m.moved) this.onChange();
    } else if (m.kind === 'connect') {
      this.tempGfx.clear();
      const rect = this.app.canvas.getBoundingClientRect();
      const target = this.cardAtScreen(e.clientX - rect.left, e.clientY - rect.top);
      if (target && target !== m.from && !this.links.some((l) => (l.from === m.from && l.to === target) || (l.from === target && l.to === m.from))) {
        this.links.push(newLink(m.from, target));
        this.linksDirty = true;
        this.updateFilter();
        this.onChange();
      }
    } else if (m.kind === 'band') {
      this.tempGfx.clear();
      const rect = this.app.canvas.getBoundingClientRect();
      const p = this.screenToWorld(e.clientX - rect.left, e.clientY - rect.top);
      const x0 = Math.min(m.from.x, p.x), x1 = Math.max(m.from.x, p.x);
      const y0 = Math.min(m.from.y, p.y), y1 = Math.max(m.from.y, p.y);
      const hit = [...this.cards.values()]
        .filter((c) => c.x + c.w / 2 > x0 && c.x - c.w / 2 < x1 && c.y + c.h / 2 > y0 && c.y - c.h / 2 < y1)
        .map((c) => c.ideaId);
      this.select(hit, m.add);
    } else if (m.kind === 'resize' || m.kind === 'zoneResize') {
      this.onChange();
    }
  }

  private onWheel(e: WheelEvent) {
    e.preventDefault();
    const rect = this.app.canvas.getBoundingClientRect();
    const sx = e.clientX - rect.left;
    const sy = e.clientY - rect.top;
    const before = this.screenToWorld(sx, sy);
    const s = Math.min(3, Math.max(0.05, this.world.scale.x * Math.exp(-e.deltaY * 0.0015)));
    this.world.scale.set(s);
    this.world.position.set(sx - before.x * s, sy - before.y * s);
    this.syncBackground();
    this.onViewChange();
  }

  private syncBackground() {
    this.bg.tilePosition.set(this.world.x, this.world.y);
    this.bg.tileScale.set(this.world.scale.x);
    const low = this.world.scale.x < LOW_DETAIL_SCALE;
    if (low !== this.lowDetail) {
      this.lowDetail = low;
      for (const c of this.cards.values()) c.setLowDetail(low);
      this.labelLayer.renderable = !low;
    }
    this.invalidate();
  }

  private curve(l: Link) {
    return threadCurve(this.cards.get(l.from)!.pinWorld(), this.cards.get(l.to)!.pinWorld());
  }

  private kindColor(kind: LinkKind) {
    return kind === 'rel' ? this.theme.thread.color : this.theme.kinds[kind];
  }

  /** Trazo discontinuo de cada tipo: [trazo, hueco] o null si es continuo */
  private dashFor(kind: LinkKind): [number, number] | null {
    if (kind === 'depende') return [9, 6];
    if (kind === 'contradice') return [2, 6];
    return this.theme.thread.dashed ? [7, 6] : null;
  }

  private labelAt(sx: number, sy: number): string | null {
    for (const [id, v] of this.labels) if (v.box.getBounds().containsPoint(sx, sy)) return id;
    return null;
  }

  /**
   * El hilo más cercano al punto, si está a menos de ~10 px en pantalla.
   * Se mide la distancia real a la curva (antes se comparaba con unos pocos puntos sueltos
   * y en los hilos largos quedaban huecos donde el clic no lo encontraba).
   */
  private linkNear(wx: number, wy: number): string | null {
    const tol = 10 / this.world.scale.x;
    const p = { x: wx, y: wy };
    let best: string | null = null;
    let bestD = tol;
    for (const l of this.links) {
      const { a, b, c } = this.curve(l);
      // descarte rápido: fuera de la caja de la curva
      if (wx < Math.min(a.x, b.x, c.x) - tol || wx > Math.max(a.x, b.x, c.x) + tol) continue;
      if (wy < Math.min(a.y, b.y, c.y) - tol || wy > Math.max(a.y, b.y, c.y) + tol) continue;
      const d = curveDistance(p, a, c, b, Math.max(12, Math.min(48, Math.ceil(Math.hypot(b.x - a.x, b.y - a.y) / 12))));
      if (d < bestD) {
        bestD = d;
        best = l.id;
      }
    }
    return best;
  }

  private drawLinks() {
    this.linksDirty = false;
    const g = this.linkGfx.clear();
    const th = this.theme.thread;

    // Se agrupan por tipo (y atenuado o no) para dibujar cada color de una vez: rápido con miles de hilos
    const groups = new Map<string, { kind: LinkKind; dim: boolean; links: Link[] }>();
    let selected: Link | null = null;
    for (const l of this.links) {
      if (l.id === this.selectedLink) {
        selected = l;
        continue;
      }
      const dim = this.dimmed.has(l.from) || this.dimmed.has(l.to);
      const key = l.kind + (dim ? '-' : '+');
      (groups.get(key) ?? groups.set(key, { kind: l.kind, dim, links: [] }).get(key)!).links.push(l);
    }

    for (const { kind, dim, links } of groups.values()) {
      const color = this.kindColor(kind);
      const dash = this.dashFor(kind);
      const alpha = dim ? 0.12 : 1;
      if (th.glow && !dim) {
        for (const l of links) this.traceLink(g, l, dash);
        g.stroke({ width: th.width * 4, color, alpha: 0.18 });
      }
      for (const l of links) this.traceLink(g, l, dash);
      g.stroke({ width: th.width, color, cap: 'round', alpha });
      if (hasArrow(kind)) {
        for (const l of links) this.traceArrow(g, l);
        g.fill({ color, alpha });
      }
    }
    if (selected) {
      this.traceLink(g, selected, null);
      g.stroke({ width: th.width + 2, color: this.theme.selected, cap: 'round' });
      if (hasArrow(selected.kind)) {
        this.traceArrow(g, selected);
        g.fill({ color: this.theme.selected });
      }
    }
    this.syncLabels();
  }

  private traceArrow(g: Graphics, l: Link) {
    const { a, b, mid } = this.curve(l);
    const s = 7 + this.theme.thread.width;
    const [p0, p1, p2] = arrowPoints(a, b, mid, s);
    g.poly([p0.x, p0.y, p1.x, p1.y, p2.x, p2.y]);
  }

  private traceLink(g: Graphics, l: Link, dash: [number, number] | null) {
    const { a, b, c } = this.curve(l);
    if (!dash) {
      g.moveTo(a.x, a.y).quadraticCurveTo(c.x, c.y, b.x, b.y);
      return;
    }
    // se recorre la curva en pasos cortos y se dibuja solo la parte "con tinta"
    const pt = (t: number) => ({
      x: (1 - t) ** 2 * a.x + 2 * (1 - t) * t * c.x + t ** 2 * b.x,
      y: (1 - t) ** 2 * a.y + 2 * (1 - t) * t * c.y + t ** 2 * b.y,
    });
    const [on, off] = dash;
    const steps = Math.max(8, Math.ceil(Math.hypot(b.x - a.x, b.y - a.y) / 2));
    let prev = pt(0);
    let dist = 0;
    let drawing = false;
    for (let i = 1; i <= steps; i++) {
      const p = pt(i / steps);
      dist += Math.hypot(p.x - prev.x, p.y - prev.y);
      const ink = dist % (on + off) < on;
      if (ink) {
        if (!drawing) g.moveTo(prev.x, prev.y);
        g.lineTo(p.x, p.y);
      }
      drawing = ink;
      prev = p;
    }
  }

  /** Etiquetas de los hilos: una caja con texto por hilo, reutilizadas entre fotogramas */
  private syncLabels() {
    const seen = new Set<string>();
    const lt = this.theme.label;
    for (const l of this.links) {
      if (!l.label) continue;
      seen.add(l.id);
      let v = this.labels.get(l.id);
      if (!v) {
        const box = new Container();
        box.eventMode = 'none';
        const bg = new Graphics();
        const text = new Text({ text: '', resolution: 2 });
        box.addChild(bg, text);
        this.labelLayer.addChild(box);
        v = { box, bg, text, key: '' };
        this.labels.set(l.id, v);
      }
      const sel = l.id === this.selectedLink;
      const key = `${l.label}|${l.kind}|${sel}|${this.themeId}`;
      if (v.key !== key) {
        v.key = key;
        v.text.text = l.label;
        v.text.style = { fontFamily: lt.font, fontSize: lt.size, fontWeight: '600', fill: lt.fg };
        const w = v.text.width + 16;
        const h = v.text.height + 6;
        v.text.position.set(-v.text.width / 2, -v.text.height / 2);
        v.bg
          .clear()
          .roundRect(-w / 2 + 1, -h / 2 + 2, w, h, Math.min(lt.radius, h / 2))
          .fill({ color: 0x000000, alpha: 0.25 })
          .roundRect(-w / 2, -h / 2, w, h, Math.min(lt.radius, h / 2))
          .fill({ color: lt.bg })
          .stroke({ width: sel ? 2.5 : 1.5, color: sel ? this.theme.selected : this.kindColor(l.kind) });
      }
      const { mid } = this.curve(l);
      v.box.position.set(mid.x, mid.y + (hasArrow(l.kind) ? 20 : 0));
      v.box.alpha = !sel && (this.dimmed.has(l.from) || this.dimmed.has(l.to)) ? 0.12 : 1;
    }
    for (const [id, v] of this.labels) {
      if (seen.has(id)) continue;
      v.box.destroy({ children: true });
      this.labels.delete(id);
    }
  }
}
