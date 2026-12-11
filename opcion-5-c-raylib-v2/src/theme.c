#include "theme.h"

#include <math.h>
#include <stdint.h>

#define RGB(h) ((Color){((h) >> 16) & 255, ((h) >> 8) & 255, (h) & 255, 255})
#define RGBA(r, g, b, a) ((Color){r, g, b, (unsigned char)((a) * 255)})

// Los mismos valores que themes.css de las otras versiones
const Theme THEMES[THEME_COUNT] = {
    {
        .name = "Corcho",
        .kinds = {RGB(0xb3121c), RGB(0x1d4e89), RGB(0x2b2620), RGB(0x2d7a3e), RGB(0xe76f00), RGB(0x0284c7)},
        .labelBg = RGB(0xfbf6e9),
        .labelFg = RGB(0x2b2620),
        .labelRadius = 2,
        .board = RGB(0xb5844f),
        .bg = BG_CORK,
        .tile = 256,
        .vignette = RGBA(40, 20, 5, 0.55),
        .vignetteSize = 160,
        .colors = {RGB(0xfff3a3), RGB(0xffc9d6), RGB(0xc7efcf), RGB(0xcfe2ff), RGB(0xfbfaf5)},
        .fg = RGB(0x2b2620),
        .muted = RGBA(43, 38, 32, 0.6),
        .radius = 2,
        .shadow = SH_PAPER,
        .foldedCorner = true,
        .titleFont = F_CAVEAT_700,
        .titleSize = 27,
        .bodyFont = F_INTER_400,
        .bodySize = 13,
        .tilt = 1,
        .pinSize = 9,
        .pin = RGB(0xc81d25),
        .pinHi = RGB(0xff8a8a),
        .pinShadow = true,
        .thread = RGB(0xb3121c),
        .threadW = 2.4f,
        .threadShadow = true,
        .uiBg = RGBA(45, 30, 18, 0.88),
        .uiFg = RGB(0xfbefe2),
        .uiMuted = RGBA(251, 239, 226, 0.6),
        .uiAccent = RGB(0xffb703),
        .uiBorder = RGBA(255, 255, 255, 0.14),
        .selected = RGB(0xffb703),
    },
    {
        .name = "Pizarra",
        .kinds = {RGBA(241, 241, 234, 0.8), RGB(0xfdf6a6), RGB(0xa9d4ff), RGB(0xa8f0c0), RGB(0xffb3c7), RGB(0x6ee7b7)},
        .labelBg = RGB(0x1f2b25),
        .labelFg = RGB(0xf1f1ea),
        .labelRadius = 6,
        .board = RGB(0x1f2b25),
        .bg = BG_SLATE,
        .tile = 256,
        .vignette = RGBA(0, 0, 0, 0.6),
        .vignetteSize = 200,
        .colors = {RGB(0xfdf6a6), RGB(0xffb3c7), RGB(0xa8f0c0), RGB(0xa9d4ff), RGB(0xf4f4f4)},
        .darkFill = true,
        .darkColor = RGBA(255, 255, 255, 0.03),
        .fg = RGB(0xf1f1ea),
        .muted = RGBA(241, 241, 234, 0.6),
        .radius = 6,
        .borderW = 2,
        .borderDashed = true,
        .shadow = SH_NONE,
        .titleFont = F_CAVEAT_600,
        .titleSize = 28,
        .bodyFont = F_CAVEAT_600,
        .bodySize = 19,
        .tilt = 0.5f,
        .pinSize = 6,
        .pin = RGB(0xf1f1ea),
        .pinHi = RGB(0xffffff),
        .thread = RGBA(241, 241, 234, 0.8),
        .threadW = 2.5f,
        .threadDashed = true,
        .uiBg = RGBA(18, 26, 22, 0.92),
        .uiFg = RGB(0xf1f1ea),
        .uiMuted = RGBA(241, 241, 234, 0.55),
        .uiAccent = RGB(0xfdf6a6),
        .uiBorder = RGBA(255, 255, 255, 0.15),
        .selected = RGB(0xfdf6a6),
    },
    {
        .name = "Papel",
        .kinds = {RGB(0x8a94b8), RGB(0x5b6cff), RGB(0x6e6e73), RGB(0x1f9d55), RGB(0xe5484d), RGB(0x0284c7)},
        .labelBg = RGB(0xffffff),
        .labelFg = RGB(0x1d1d1f),
        .labelRadius = 99,
        .board = RGB(0xf6f5f1),
        .bg = BG_GRID,
        .tile = 224,
        .vignette = RGBA(0, 0, 0, 0),
        .colors = {RGB(0xfff8d6), RGB(0xfde4ea), RGB(0xe1f5e6), RGB(0xe3eeff), RGB(0xffffff)},
        .fg = RGB(0x1d1d1f),
        .muted = RGBA(29, 29, 31, 0.55),
        .radius = 12,
        .borderW = 1,
        .shadow = SH_SOFT,
        .titleFont = F_INTER_700,
        .titleSize = 16,
        .bodyFont = F_INTER_400,
        .bodySize = 13,
        .tilt = 0,
        .pinSize = 5,
        .pin = RGB(0x5b6cff),
        .pinHi = RGB(0x8f9bff),
        .pinRing = true,
        .thread = RGB(0x8a94b8),
        .threadW = 1.6f,
        .uiBg = RGBA(255, 255, 255, 0.92),
        .uiFg = RGB(0x1d1d1f),
        .uiMuted = RGBA(29, 29, 31, 0.5),
        .uiAccent = RGB(0x5b6cff),
        .uiBorder = RGBA(0, 0, 0, 0.09),
        .selected = RGB(0x5b6cff),
    },
    {
        .name = "Neón",
        .kinds = {RGB(0x3dd5ff), RGB(0xff3df2), RGB(0xb28cff), RGB(0x3dffa8), RGB(0xf5ff4d), RGB(0x00f0ff)},
        .labelBg = RGB(0x0e0c1e),
        .labelFg = RGB(0xecebff),
        .labelRadius = 6,
        .board = RGB(0x07070f),
        .bg = BG_DOTS,
        .tile = 240,
        .vignette = RGBA(80, 0, 160, 0.35),
        .vignetteSize = 220,
        .colors = {RGB(0xf5ff4d), RGB(0xff3df2), RGB(0x3dffa8), RGB(0x3dd5ff), RGB(0xb28cff)},
        .darkFill = true,
        .darkColor = RGBA(16, 14, 34, 0.92),
        .fg = RGB(0xecebff),
        .muted = RGBA(236, 235, 255, 0.55),
        .radius = 10,
        .borderW = 1.2f,
        .shadow = SH_GLOW,
        .titleFont = F_INTER_800,
        .titleSize = 15,
        .titleUpper = true,
        .titleUseColor = true,
        .bodyFont = F_INTER_400,
        .bodySize = 12.5f,
        .tilt = 0,
        .pinSize = 5.5f,
        .pin = RGB(0xffffff),
        .pinHi = RGB(0xffffff),
        .pinUseCard = true,
        .thread = RGB(0x3dd5ff),
        .threadW = 1.8f,
        .threadGlow = true,
        .uiBg = RGBA(14, 12, 30, 0.9),
        .uiFg = RGB(0xecebff),
        .uiMuted = RGBA(236, 235, 255, 0.5),
        .uiAccent = RGB(0xff3df2),
        .uiBorder = RGBA(178, 140, 255, 0.25),
        .selected = RGB(0xff3df2),
    },
    {
        .name = "Blueprint",
        .kinds = {RGB(0x00e5ff), RGB(0x64ffda), RGB(0xffd166), RGB(0x06d6a0), RGB(0xef476f), RGB(0x38bdf8)},
        .labelBg = RGB(0x071529),
        .labelFg = RGB(0xe2f1ff),
        .labelRadius = 4,
        .board = RGB(0x0a192f),
        .bg = BG_BLUEPRINT,
        .tile = 128,
        .vignette = RGBA(5, 12, 24, 0.4),
        .vignetteSize = 200,
        .colors = {RGB(0x1e3a5f), RGB(0x172a45), RGB(0x0f3460), RGB(0x162447), RGB(0x1b2a4a)},
        .darkFill = true,
        .darkColor = RGBA(15, 35, 65, 0.95),
        .fg = RGB(0xe2f1ff),
        .muted = RGBA(200, 230, 255, 0.6),
        .radius = 6,
        .borderW = 1.5f,
        .border = RGB(0xffffff), // trazo blanco de plano: las notas se separan del fondo azul
        .borderDashed = false,
        .shadow = SH_GLOW,
        .titleFont = F_INTER_700,
        .titleSize = 16,
        .bodyFont = F_INTER_400,
        .bodySize = 13,
        .tilt = 0,
        .pinSize = 6,
        .pin = RGB(0x64ffda),
        .pinHi = RGB(0xffffff),
        .thread = RGB(0x00e5ff),
        .threadW = 1.8f,
        .threadGlow = true,
        .uiBg = RGBA(10, 25, 47, 0.94),
        .uiFg = RGB(0xe2f1ff),
        .uiMuted = RGBA(150, 190, 230, 0.6),
        .uiAccent = RGB(0x64ffda),
        .uiBorder = RGBA(100, 255, 218, 0.25),
        .selected = RGB(0x64ffda),
    },
    {
        .name = "Nórdico",
        .kinds = {RGB(0x8a624a), RGB(0x5a7684), RGB(0x6e8b68), RGB(0xad6857), RGB(0xb5844f), RGB(0x0284c7)},
        .labelBg = RGB(0xfbf8f2),
        .labelFg = RGB(0x2c2621),
        .labelRadius = 6,
        .board = RGB(0xd4be9b),
        .bg = BG_WOOD,
        .tile = 256,
        .vignette = RGBA(50, 35, 20, 0.25),
        .vignetteSize = 180,
        .colors = {RGB(0xfdfbf7), RGB(0xf3ebe1), RGB(0xe5ede4), RGB(0xe1e8ee), RGB(0xf5e8e4)},
        .fg = RGB(0x2c2621),
        .muted = RGBA(44, 38, 33, 0.55),
        .radius = 10,
        .borderW = 1.0f,
        .shadow = SH_SOFT,
        .titleFont = F_INTER_700,
        .titleSize = 16,
        .bodyFont = F_INTER_400,
        .bodySize = 13,
        .tilt = 0.5f,
        .pinSize = 6,
        .pin = RGB(0xc87d55),
        .pinHi = RGB(0xf2b599),
        .thread = RGB(0x8a624a),
        .threadW = 2.0f,
        .threadShadow = true,
        .uiBg = RGBA(250, 247, 242, 0.94),
        .uiFg = RGB(0x2c2621),
        .uiMuted = RGBA(44, 38, 33, 0.5),
        .uiAccent = RGB(0xb36b44),
        .uiBorder = RGBA(0, 0, 0, 0.12),
        .selected = RGB(0xb36b44),
    },
    {
        .name = "Obsidiana",
        .kinds = {RGB(0x818cf8), RGB(0x38bdf8), RGB(0x34d399), RGB(0xf472b6), RGB(0xfbbf24), RGB(0x06b6d4)},
        .labelBg = RGB(0x16181f),
        .labelFg = RGB(0xf0f2f5),
        .labelRadius = 6,
        .board = RGB(0x111317),
        .bg = BG_OBSIDIAN,
        .tile = 160,
        .vignette = RGBA(0, 0, 0, 0.5),
        .vignetteSize = 220,
        .colors = {RGB(0x181a20), RGB(0x1c1e26), RGB(0x161e24), RGB(0x1a1824), RGB(0x1e1c18)},
        .darkFill = true,
        .darkColor = RGBA(24, 27, 34, 0.96),
        .fg = RGB(0xf0f2f5),
        .muted = RGBA(155, 165, 180, 0.6),
        .radius = 8,
        .borderW = 1.2f,
        .shadow = SH_SOFT,
        .titleFont = F_INTER_700,
        .titleSize = 16,
        .bodyFont = F_INTER_400,
        .bodySize = 13,
        .tilt = 0,
        .pinSize = 5,
        .pin = RGB(0x818cf8),
        .pinHi = RGB(0xc7d2fe),
        .thread = RGB(0x6366f1),
        .threadW = 1.8f,
        .threadGlow = true,
        .uiBg = RGBA(18, 20, 26, 0.94),
        .uiFg = RGB(0xf0f2f5),
        .uiMuted = RGBA(140, 150, 170, 0.55),
        .uiAccent = RGB(0x818cf8),
        .uiBorder = RGBA(255, 255, 255, 0.12),
        .selected = RGB(0x818cf8),
    },
    {
        .name = "Cuaderno",
        .kinds = {RGB(0x2980b9), RGB(0x8e44ad), RGB(0x27ae60), RGB(0xd35400), RGB(0xc0392b), RGB(0x0284c7)},
        .labelBg = RGB(0xffffff),
        .labelFg = RGB(0x222226),
        .labelRadius = 4,
        .board = RGB(0xfcfcf9),
        .bg = BG_GRAPH,
        .tile = 160,
        .vignette = RGBA(0, 0, 0, 0.05),
        .vignetteSize = 140,
        .colors = {RGB(0xfffef5), RGB(0xfbf7ed), RGB(0xf4f9f4), RGB(0xf3f6fa), RGB(0xfdf3f3)},
        .fg = RGB(0x222226),
        .muted = RGBA(34, 34, 38, 0.55),
        .radius = 4,
        .borderW = 1.0f,
        .shadow = SH_PAPER,
        .titleFont = F_CAVEAT_700,
        .titleSize = 25,
        .bodyFont = F_INTER_400,
        .bodySize = 13,
        .tilt = 0.5f,
        .pinSize = 7,
        .pin = RGB(0xe74c3c),
        .pinHi = RGB(0xff7675),
        .pinShadow = true,
        .thread = RGB(0x2980b9),
        .threadW = 2.0f,
        .uiBg = RGBA(255, 255, 255, 0.94),
        .uiFg = RGB(0x222226),
        .uiMuted = RGBA(34, 34, 38, 0.5),
        .uiAccent = RGB(0x2980b9),
        .uiBorder = RGBA(0, 0, 0, 0.12),
        .selected = RGB(0x2980b9),
    },
};

// ---------- Ruido que se repite sin costuras (para el corcho y la pizarra) ----------

static float lattice(int x, int y, int period, uint32_t seed) {
  x = ((x % period) + period) % period;
  y = ((y % period) + period) % period;
  uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + seed * 2246822519u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f;
}

/** Ruido de valor: `period` celdas a lo ancho de la baldosa */
static float vnoise(float u, float v, int period, uint32_t seed) {
  float x = u * period, y = v * period;
  int x0 = (int)floorf(x), y0 = (int)floorf(y);
  float fx = x - x0, fy = y - y0;
  fx = fx * fx * (3 - 2 * fx);
  fy = fy * fy * (3 - 2 * fy);
  float a = lattice(x0, y0, period, seed), b = lattice(x0 + 1, y0, period, seed);
  float c = lattice(x0, y0 + 1, period, seed), d = lattice(x0 + 1, y0 + 1, period, seed);
  return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fy;
}

static float fbm(float u, float v, int period, int octaves, uint32_t seed) {
  float sum = 0, amp = 0.5f, norm = 0;
  for (int o = 0; o < octaves; o++) {
    sum += vnoise(u, v, period, seed + o) * amp;
    norm += amp;
    period *= 2;
    amp *= 0.5f;
  }
  return sum / norm;
}

static Color mix(Color a, Color b, float t) {
  if (t < 0) t = 0;
  if (t > 1) t = 1;
  return (Color){(unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t),
                 (unsigned char)(a.b + (b.b - a.b) * t), 255};
}

static Texture2D textures[THEME_COUNT];
static bool loaded[THEME_COUNT];

Texture2D theme_background(int idx) {
  if (loaded[idx]) return textures[idx];
  const Theme *t = &THEMES[idx];
  int s = t->tile;
  Image img = GenImageColor(s, s, t->board);
  Color *px = img.data;
  for (int y = 0; y < s; y++) {
    for (int x = 0; x < s; x++) {
      float u = (float)x / s, v = (float)y / s;
      Color c = t->board;
      switch (t->bg) {
      case BG_CORK: {
        // manchas claras grandes + grano oscuro fino, como el corcho real
        float blot = fbm(u, v, 8, 3, 7);
        c = mix(c, (Color){217, 158, 97, 255}, (blot - 0.45f) * 1.3f);
        float grain = fbm(u, v, 96, 2, 3);
        c = mix(c, (Color){77, 46, 18, 255}, (grain - 0.52f) * 2.4f);
        float speck = lattice(x, y, s, 11);
        if (speck > 0.985f) c = mix(c, (Color){60, 35, 10, 255}, 0.6f);
        else if (speck < 0.012f) c = mix(c, (Color){230, 185, 125, 255}, 0.5f);
        break;
      }
      case BG_SLATE: {
        float n = fbm(u, v, 128, 2, 5);
        c = mix(c, (Color){255, 255, 255, 255}, (n - 0.4f) * 0.12f);
        float speck = lattice(x, y, s, 9);
        if (speck > 0.99f) c = mix(c, (Color){255, 255, 255, 255}, 0.08f);
        break;
      }
      case BG_GRID:
        if (x % 28 == 0 || y % 28 == 0) c = mix(c, (Color){0, 0, 0, 255}, 0.045f);
        break;
      case BG_DOTS: {
        int dx = (x % 24) - 12, dy = (y % 24) - 12;
        if (dx >= 0 && dx <= 1 && dy >= 0 && dy <= 1) c = mix(c, (Color){140, 120, 255, 255}, 0.3f);
        break;
      }
      case BG_BLUEPRINT: {
        if (x % 64 == 0 || y % 64 == 0) c = mix(c, (Color){30, 136, 229, 255}, 0.45f);
        else if (x % 16 == 0 || y % 16 == 0) c = mix(c, (Color){21, 101, 192, 255}, 0.22f);
        break;
      }
      case BG_WOOD: {
        float grain = fbm(u * 1.5f, v * 32.0f, 64, 3, 15);
        c = mix(c, (Color){185, 150, 110, 255}, (grain - 0.45f) * 0.4f);
        float fine = fbm(u * 0.8f, v * 64.0f, 96, 2, 7);
        c = mix(c, (Color){140, 105, 75, 255}, (fine - 0.52f) * 0.25f);
        break;
      }
      case BG_OBSIDIAN: {
        int dx = (x % 20) - 10, dy = (y % 20) - 10;
        if (dx >= 0 && dx <= 1 && dy >= 0 && dy <= 1) {
          bool major = (x % 100 < 20) && (y % 100 < 20);
          c = mix(c, major ? (Color){129, 140, 248, 255} : (Color){75, 85, 99, 255}, major ? 0.6f : 0.35f);
        }
        break;
      }
      case BG_GRAPH: {
        if (x % 20 == 0 || y % 20 == 0) c = mix(c, (Color){180, 205, 230, 255}, 0.35f);
        if (x == 40) c = mix(c, (Color){239, 68, 68, 255}, 0.25f);
        break;
      }
      }
      px[y * s + x] = c;
    }
  }
  Texture2D tex = LoadTextureFromImage(img);
  UnloadImage(img);
  GenTextureMipmaps(&tex);
  SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
  SetTextureWrap(tex, TEXTURE_WRAP_REPEAT);
  textures[idx] = tex;
  loaded[idx] = true;
  return tex;
}
