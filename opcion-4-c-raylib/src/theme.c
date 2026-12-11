#include "theme.h"


#define RGB(h) ((Color){((h) >> 16) & 255, ((h) >> 8) & 255, (h) & 255, 255})
#define RGBA(r, g, b, a) ((Color){r, g, b, (unsigned char)((a) * 255)})

// Cinco mundos: Cuaderno, Metro, Suiza, Lienzo y Corcho. Los ids guardados ("corcho", "pizarra"…) no cambian.
const Theme THEMES[THEME_COUNT] = {
    {
        // Cuaderno cuadriculado: boli azul, pestañas de color y fosforito
        .name = "Cuaderno",
        .board = RGB(0xfbfcfe),
        .bg = BG_GRID,
        .tile = 240,
        .bgStep = 20,
        .bgInk = RGB(0xdde5f2),
        .boardFg = RGB(0x1f3a8a),
        .colors = {RGB(0xffe14d), RGB(0xf59bb0), RGB(0x7fd3a3), RGB(0x8fb8f2), RGB(0xb9c4d8)},
        .darkFill = true,
        .darkColor = RGB(0xffffff),
        .borderColor = RGB(0xc9d6ea),
        .cardTab = true,
        .fg = RGB(0x3b4660),
        .muted = RGBA(59, 70, 96, 0.8),
        .radius = 3,
        .borderW = 1,
        .shadow = SH_SOFT,
        .titleFont = F_CAVEAT_700,
        .titleSize = 27,
        .titleColor = RGB(0x1f3a8a),
        .bodyFont = F_INTER_400,
        .bodySize = 13,
        .pinSize = 5,
        .pin = RGB(0x1f3a8a),
        .pinHi = RGB(0x1f3a8a),
        .pinRing = true,
        .thread = RGB(0x1f3a8a),
        .threadW = 2,
        .kinds = {RGB(0x1f3a8a), RGB(0xd8343f), RGB(0x1f3a8a), RGB(0x1f8a4c), RGB(0xd8343f)},
        .labelBg = RGB(0xfbfcfe),
        .labelFg = RGB(0x1f3a8a),
        .labelRadius = 3,
        .uiBg = RGB(0xffffff),
        .uiFg = RGB(0x1d2a4a),
        .uiMuted = RGBA(29, 42, 74, 0.74),
        .uiAccent = RGB(0x1f3a8a),
        .uiAccentFg = RGB(0xffffff),
        .uiBorder = RGB(0xd5deec),
        .selected = RGBA(255, 222, 0, 0.6),
        .selectedW = 5,
        .selectedFill = true,
    },
    {
        // Plano de metro: esmalte azul noche, placas de porcelana, líneas gruesas a 45°
        .name = "Metro",
        .board = RGB(0x0f1b3d),
        .bg = BG_DOTS,
        .tile = 240,
        .bgStep = 40,
        .bgInk = RGB(0x1a2a55),
        .boardFg = RGB(0xc7cde0),
        .colors = {RGB(0xe0362c), RGB(0x2c62d6), RGB(0xf2a900), RGB(0x1f9d55), RGB(0x8b93ad)},
        .darkFill = true,
        .darkColor = RGB(0xf4f1e8),
        .fg = RGB(0x1a2547),
        .muted = RGBA(26, 37, 71, 0.76),
        .radius = 7,
        .borderW = 3,
        .shadow = SH_SOFT,
        .titleFont = F_INTER_800,
        .titleSize = 16,
        .bodyFont = F_INTER_400,
        .bodySize = 13,
        .pinSize = 5.5f,
        .pin = RGB(0xf4f1e8),
        .pinHi = RGB(0xf4f1e8),
        .pinRing = true,
        .pinRingColor = RGB(0x0f1b3d),
        .thread = RGB(0x8b93ad),
        .threadW = 6,
        .threadStyle = TH_METRO,
        .kinds = {RGB(0x8b93ad), RGB(0xe0362c), RGB(0x2c62d6), RGB(0x1f9d55), RGB(0xf2a900)},
        .labelBg = RGB(0x0f1b3d),
        .labelFg = RGB(0xf4f1e8),
        .labelRadius = 4,
        .uiBg = RGB(0x0a1430),
        .uiFg = RGB(0xeef0f6),
        .uiMuted = RGBA(238, 240, 246, 0.6),
        .uiAccent = RGB(0xf2a900),
        .uiAccentFg = RGB(0x0f1b3d),
        .uiBorder = RGB(0x22325f),
        .selected = RGB(0xf2a900),
        .selectedW = 3,
    },
    {
        // Rejilla suiza: bloques de color plano, esquinas rectas, hilos en ángulo recto
        .name = "Suiza",
        .board = RGB(0xf2f2ef),
        .bg = BG_DOTS,
        .tile = 240,
        .bgStep = 24,
        .bgInk = RGB(0xc2c2bb),
        .boardFg = RGB(0x141414),
        .colors = {RGB(0xf5c400), RGB(0xe2231a), RGB(0x141414), RGB(0x1d4fd8), RGB(0xffffff)},
        .autoFg = true,
        .borderColor = RGB(0x141414),
        .fg = RGB(0x141414),
        .muted = RGBA(20, 20, 20, 0.72),
        .radius = 0,
        .borderW = 1.5f,
        .shadow = SH_NONE,
        .titleFont = F_INTER_800,
        .titleSize = 19,
        .bodyFont = F_INTER_400,
        .bodySize = 13,
        .pinSize = 4.5f,
        .pin = RGB(0x141414),
        .pinHi = RGB(0x141414),
        .pinRing = true,
        .pinRingColor = RGB(0xf2f2ef),
        .thread = RGB(0x141414),
        .threadW = 2.5f,
        .threadStyle = TH_ELBOW,
        .kinds = {RGB(0x141414), RGB(0x141414), RGB(0x141414), RGB(0x141414), RGB(0x141414)}, // el tipo se lee por la forma
        .labelBg = RGB(0x141414),
        .labelFg = RGB(0xf2f2ef),
        .labelRadius = 0,
        .uiBg = RGB(0xf2f2ef),
        .uiFg = RGB(0x141414),
        .uiMuted = RGBA(20, 20, 20, 0.7),
        .uiAccent = RGB(0x141414),
        .uiAccentFg = RGB(0xf2f2ef),
        .uiBorder = RGB(0x141414),
        .selected = RGB(0xe2231a),
        .selectedW = 3,
    },
    {
        // Lienzo: el estándar de la categoría, hecho con cuidado
        .name = "Lienzo",
        .board = RGB(0xf5f6f8),
        .bg = BG_DOTS,
        .tile = 220,
        .bgStep = 22,
        .bgInk = RGB(0xcfd3da),
        .boardFg = RGB(0x1f2328),
        .colors = {RGB(0xfff4a8), RGB(0xffd8e4), RGB(0xd2f3df), RGB(0xd6e6ff), RGB(0xffffff)},
        .borderColor = RGBA(16, 24, 40, 0.08),
        .fg = RGB(0x1f2328),
        .muted = RGBA(31, 35, 40, 0.74),
        .radius = 6,
        .borderW = 1,
        .shadow = SH_SOFT,
        .titleFont = F_INTER_700,
        .titleSize = 15,
        .bodyFont = F_INTER_400,
        .bodySize = 13,
        .pinSize = 4.5f,
        .pin = RGB(0x3b6cf6),
        .pinHi = RGB(0x3b6cf6),
        .pinRing = true,
        .thread = RGB(0x8c959f),
        .threadW = 2,
        .kinds = {RGB(0x8c959f), RGB(0xd1453b), RGB(0x3b6cf6), RGB(0x1f9d55), RGB(0xd97706)},
        .labelBg = RGB(0xffffff),
        .labelFg = RGB(0x1f2328),
        .labelRadius = 4,
        .uiBg = RGB(0xffffff),
        .uiFg = RGB(0x1f2328),
        .uiMuted = RGBA(31, 35, 40, 0.72),
        .uiAccent = RGB(0x3b6cf6),
        .uiAccentFg = RGB(0xffffff),
        .uiBorder = RGB(0xe1e4e8),
        .selected = RGB(0x3b6cf6),
        .selectedW = 2,
    },
    {
        // Tablero de corcho: notas de papel algo torcidas, chinchetas rojas e hilo de lana
        .name = "Corcho",
        .board = RGB(0xb5844f),
        .bg = BG_CORK,
        .tile = 256,
        .boardFg = RGB(0x1e1a15),
        .vignette = RGBA(45, 22, 4, 0.35),
        .vignetteSize = 260,
        .colors = {RGB(0xfff3a3), RGB(0xffc9d6), RGB(0xc7efcf), RGB(0xcfe2ff), RGB(0xfbfaf5)},
        .fg = RGB(0x2b2620),
        .muted = RGBA(43, 38, 32, 0.74),
        .radius = 2,
        .shadow = SH_PAPER,
        .foldedCorner = true,
        .titleFont = F_CAVEAT_700,
        .titleSize = 27,
        .bodyFont = F_INTER_400,
        .bodySize = 13,
        .tilt = 1,
        .pinSize = 8,
        .pin = RGB(0xc81d25),
        .pinHi = RGB(0xff8a8a),
        .pinShadow = true,
        .thread = RGB(0xb3121c),
        .threadW = 2.4f,
        .threadShadow = true,
        .kinds = {RGB(0xb3121c), RGB(0x1d4e89), RGB(0x2b2620), RGB(0x2d7a3e), RGB(0xe76f00)},
        .labelBg = RGB(0xfbf6e9),
        .labelFg = RGB(0x2b2620),
        .labelRadius = 2,
        .uiBg = RGB(0xfbf6ec),
        .uiFg = RGB(0x2b2620),
        .uiMuted = RGBA(43, 38, 32, 0.72),
        .uiAccent = RGB(0xa3161d),
        .uiAccentFg = RGB(0xffffff),
        .uiBorder = RGB(0xe2d5bd),
        .selected = RGB(0xffb703),
        .selectedW = 3,
    },
};

/** Grano del corcho: motas oscuras y claras de 0,3–1,9 px, repartidas en mosaico (el borde se repite sin costura) */
static void cork_specks(Image *img) {
  const struct { Color c; int n; } layers[] = {
      {{80, 48, 18, 140}, 2600}, {{214, 170, 110, 128}, 1400}, {{60, 35, 10, 90}, 500}};
  unsigned seed = 12345u; // fija: el fondo es siempre el mismo
  int s = img->width;
  for (int l = 0; l < 3; l++)
    for (int k = 0; k < layers[l].n; k++) {
      seed = seed * 1664525u + 1013904223u; float x = (float)(seed >> 8 & 0xffff) / 65536.0f * s;
      seed = seed * 1664525u + 1013904223u; float y = (float)(seed >> 8 & 0xffff) / 65536.0f * s;
      seed = seed * 1664525u + 1013904223u; float r = 0.3f + (float)(seed >> 8 & 0xff) / 256.0f * 1.6f;
      for (int dx = -1; dx <= 1; dx++) // copias en los bordes para que la baldosa encaje
        for (int dy = -1; dy <= 1; dy++) ImageDrawCircleV(img, (Vector2){x + dx * s, y + dy * s}, (int)(r + 0.5f), layers[l].c);
    }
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
      Color c = t->board;
      int st = t->bgStep;
      if (t->bg == BG_GRID && (x % st == 0 || y % st == 0)) c = t->bgInk;
      // puntos de 2×2 px en el centro de cada celda
      if (t->bg == BG_DOTS && x % st >= st / 2 - 1 && x % st <= st / 2 && y % st >= st / 2 - 1 && y % st <= st / 2) c = t->bgInk;
      px[y * s + x] = c;
    }
  }
  if (t->bg == BG_CORK) cork_specks(&img);
  Texture2D tex = LoadTextureFromImage(img);
  UnloadImage(img);
  GenTextureMipmaps(&tex);
  SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
  SetTextureWrap(tex, TEXTURE_WRAP_REPEAT);
  textures[idx] = tex;
  loaded[idx] = true;
  return tex;
}
