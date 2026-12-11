// Temas para el lienzo WebGL. En PixiJS no hay CSS dentro del lienzo,
// así que cada tema describe colores y formas como datos.
// Es la única fuente de esos colores: themeCssVars() los pasa a la interfaz HTML
// (themes.css solo tiene los colores propios de la barra y los menús).

import type { LinkKind, ThemeId } from './model';

export type CanvasTheme = {
  /** Dibuja la textura de fondo (se repite como baldosa) */
  paintBackground(ctx: CanvasRenderingContext2D, size: number): void;
  tile: number;
  colors: number[];
  /** 'color': la tarjeta se rellena con su color. 'dark': fondo oscuro y el color va al borde. */
  fillMode: 'color' | 'dark';
  darkFill: number;
  darkFillAlpha: number;
  fg: number;
  radius: number;
  border: { width: number; dashed: boolean };
  shadow: 'paper' | 'soft' | 'glow' | 'none';
  titleFont: string;
  titleSize: number;
  titleWeight: '400' | '600' | '700' | '800';
  titleUpper: boolean;
  titleUseColor: boolean;
  bodyFont: string;
  bodySize: number;
  tilt: number;
  pin: { size: number; color: number; hi: number; useCardColor: boolean; shadow: boolean };
  thread: { color: number; width: number; dashed: boolean; glow: boolean };
  /** Color de cada tipo de hilo ('rel' usa thread.color) */
  kinds: Record<Exclude<LinkKind, 'rel'>, number>;
  /** Etiqueta de los hilos */
  label: { bg: number; fg: number; radius: number; font: string; size: number };
  selected: number;
};

function noise(ctx: CanvasRenderingContext2D, size: number, base: string, dots: [string, number][]) {
  ctx.fillStyle = base;
  ctx.fillRect(0, 0, size, size);
  for (const [color, count] of dots) {
    ctx.fillStyle = color;
    for (let i = 0; i < count; i++) {
      const r = Math.random() * 1.6 + 0.3;
      ctx.beginPath();
      ctx.arc(Math.random() * size, Math.random() * size, r, 0, Math.PI * 2);
      ctx.fill();
    }
  }
}

const caveat = 'Caveat, cursive';
const inter = 'Inter, system-ui, sans-serif';

export const CANVAS_THEMES: Record<ThemeId, CanvasTheme> = {
  corcho: {
    paintBackground: (ctx, s) =>
      noise(ctx, s, '#b5844f', [
        ['rgba(80,48,18,0.55)', 2600],
        ['rgba(214,170,110,0.5)', 1400],
        ['rgba(60,35,10,0.35)', 500],
      ]),
    tile: 256,
    colors: [0xfff3a3, 0xffc9d6, 0xc7efcf, 0xcfe2ff, 0xfbfaf5],
    fillMode: 'color',
    darkFill: 0,
    darkFillAlpha: 1,
    fg: 0x2b2620,
    radius: 2,
    border: { width: 0, dashed: false },
    shadow: 'paper',
    titleFont: caveat,
    titleSize: 27,
    titleWeight: '700',
    titleUpper: false,
    titleUseColor: false,
    bodyFont: inter,
    bodySize: 13,
    tilt: 1,
    pin: { size: 9, color: 0xc81d25, hi: 0xff8a8a, useCardColor: false, shadow: true },
    thread: { color: 0xb3121c, width: 2.4, dashed: false, glow: false },
    kinds: { causa: 0x1d4e89, depende: 0x2b2620, apoya: 0x2d7a3e, contradice: 0xe76f00 },
    label: { bg: 0xfbf6e9, fg: 0x2b2620, radius: 2, font: inter, size: 11.5 },
    selected: 0xffb703,
  },
  pizarra: {
    paintBackground: (ctx, s) =>
      noise(ctx, s, '#1f2b25', [
        ['rgba(255,255,255,0.05)', 1800],
        ['rgba(0,0,0,0.18)', 900],
      ]),
    tile: 256,
    colors: [0xfdf6a6, 0xffb3c7, 0xa8f0c0, 0xa9d4ff, 0xf4f4f4],
    fillMode: 'dark',
    darkFill: 0xffffff,
    darkFillAlpha: 0.03,
    fg: 0xf1f1ea,
    radius: 6,
    border: { width: 2, dashed: true },
    shadow: 'none',
    titleFont: caveat,
    titleSize: 28,
    titleWeight: '600',
    titleUpper: false,
    titleUseColor: false,
    bodyFont: caveat,
    bodySize: 19,
    tilt: 0.5,
    pin: { size: 6, color: 0xf1f1ea, hi: 0xffffff, useCardColor: false, shadow: false },
    thread: { color: 0xe8e8e0, width: 2.5, dashed: true, glow: false },
    kinds: { causa: 0xfdf6a6, depende: 0xa9d4ff, apoya: 0xa8f0c0, contradice: 0xffb3c7 },
    label: { bg: 0x1f2b25, fg: 0xf1f1ea, radius: 6, font: caveat, size: 16 },
    selected: 0xfdf6a6,
  },
  papel: {
    paintBackground: (ctx, s) => {
      ctx.fillStyle = '#f6f5f1';
      ctx.fillRect(0, 0, s, s);
      ctx.strokeStyle = 'rgba(0,0,0,0.05)';
      ctx.lineWidth = 1;
      for (let i = 0; i <= s; i += 32) {
        ctx.beginPath();
        ctx.moveTo(i + 0.5, 0);
        ctx.lineTo(i + 0.5, s);
        ctx.moveTo(0, i + 0.5);
        ctx.lineTo(s, i + 0.5);
        ctx.stroke();
      }
    },
    tile: 256,
    colors: [0xfff8d6, 0xfde4ea, 0xe1f5e6, 0xe3eeff, 0xffffff],
    fillMode: 'color',
    darkFill: 0,
    darkFillAlpha: 1,
    fg: 0x1d1d1f,
    radius: 12,
    border: { width: 1, dashed: false },
    shadow: 'soft',
    titleFont: inter,
    titleSize: 16,
    titleWeight: '700',
    titleUpper: false,
    titleUseColor: false,
    bodyFont: inter,
    bodySize: 13,
    tilt: 0,
    pin: { size: 5, color: 0x5b6cff, hi: 0x8f9bff, useCardColor: false, shadow: false },
    thread: { color: 0x8a94b8, width: 1.6, dashed: false, glow: false },
    kinds: { causa: 0x5b6cff, depende: 0x6e6e73, apoya: 0x1f9d55, contradice: 0xe5484d },
    label: { bg: 0xffffff, fg: 0x1d1d1f, radius: 10, font: inter, size: 11.5 },
    selected: 0x5b6cff,
  },
  neon: {
    paintBackground: (ctx, s) => {
      ctx.fillStyle = '#07070f';
      ctx.fillRect(0, 0, s, s);
      ctx.fillStyle = 'rgba(140,120,255,0.28)';
      for (let x = 12; x < s; x += 24) for (let y = 12; y < s; y += 24) ctx.fillRect(x, y, 1.5, 1.5);
    },
    tile: 240,
    colors: [0xf5ff4d, 0xff3df2, 0x3dffa8, 0x3dd5ff, 0xb28cff],
    fillMode: 'dark',
    darkFill: 0x100e22,
    darkFillAlpha: 0.94,
    fg: 0xecebff,
    radius: 10,
    border: { width: 1.5, dashed: false },
    shadow: 'glow',
    titleFont: inter,
    titleSize: 15,
    titleWeight: '800',
    titleUpper: true,
    titleUseColor: true,
    bodyFont: inter,
    bodySize: 12.5,
    tilt: 0,
    pin: { size: 5.5, color: 0xffffff, hi: 0xffffff, useCardColor: true, shadow: false },
    thread: { color: 0x3dd5ff, width: 1.8, dashed: false, glow: true },
    kinds: { causa: 0xff3df2, depende: 0xb28cff, apoya: 0x3dffa8, contradice: 0xf5ff4d },
    label: { bg: 0x0e0c1e, fg: 0xecebff, radius: 6, font: inter, size: 11.5 },
    selected: 0xff3df2,
  },
};

const hex = (n: number) => '#' + n.toString(16).padStart(6, '0');

/**
 * Variables CSS que la interfaz HTML toma del tema del lienzo: así los colores de tarjetas,
 * hilos y etiquetas se definen una sola vez (aquí) y el editor y las barras usan los mismos.
 */
export function themeCssVars(t: CanvasTheme): Record<string, string> {
  const v: Record<string, string> = {};
  t.colors.forEach((c, i) => (v[`--c${i}`] = hex(c)));
  v['--thread'] = hex(t.thread.color);
  for (const [k, c] of Object.entries(t.kinds)) v[`--k-${k}`] = hex(c);
  v['--label-bg'] = hex(t.label.bg);
  v['--label-fg'] = hex(t.label.fg);
  v['--label-radius'] = t.label.radius + 'px';
  v['--selected'] = hex(t.selected);
  v['--title-font'] = t.titleFont;
  v['--body-font'] = t.bodyFont;
  return v;
}
