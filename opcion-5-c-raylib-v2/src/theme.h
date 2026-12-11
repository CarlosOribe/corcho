// Temas visuales como datos (equivalen a themes.css de las otras versiones).
#pragma once
#include "raylib.h"
#include "text.h"

typedef enum { BG_CORK, BG_SLATE, BG_GRID, BG_DOTS, BG_BLUEPRINT, BG_WOOD, BG_OBSIDIAN, BG_GRAPH } BgKind;
typedef enum { SH_PAPER, SH_SOFT, SH_GLOW, SH_NONE } ShadowKind;

typedef struct {
  const char *name;
  Color board;
  BgKind bg;
  int tile;
  Color vignette; // alfa = intensidad
  float vignetteSize;
  Color colors[5];
  bool darkFill;   // fondo oscuro y el color va al borde (pizarra, neón)
  Color darkColor; // relleno en modo oscuro
  Color fg, muted;
  float radius;
  float borderW;
  Color border;    // color fijo del borde; con alfa 0 se usa el de siempre
  bool borderDashed;
  ShadowKind shadow;
  bool foldedCorner; // esquina levantada (corcho)
  FontId titleFont;
  float titleSize;
  bool titleUpper, titleUseColor;
  FontId bodyFont;
  float bodySize;
  float tilt;
  float pinSize;
  Color pin, pinHi;
  bool pinUseCard, pinShadow, pinRing;
  Color thread;
  float threadW;
  bool threadDashed, threadGlow, threadShadow;
  Color kinds[6]; // color de cada tipo de hilo (0 = el hilo normal, 5 = ortogonal)
  Color labelBg, labelFg;
  float labelRadius;
  Color uiBg, uiFg, uiMuted, uiAccent, uiBorder, selected;
} Theme;

extern const Theme THEMES[THEME_COUNT];

/** Textura de fondo (baldosa que se repite), generada al vuelo y guardada */
Texture2D theme_background(int theme);
