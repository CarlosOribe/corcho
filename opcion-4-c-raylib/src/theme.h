// Temas visuales como datos (equivalen a themes.css de las otras versiones).
#pragma once
#include "raylib.h"
#include "text.h"

typedef enum { BG_PLAIN, BG_GRID, BG_DOTS, BG_CORK } BgKind;
typedef enum { SH_PAPER, SH_SOFT, SH_GLOW, SH_NONE } ShadowKind;
/** Forma de los hilos: curva que cuelga, líneas de metro a 45° o codos en ángulo recto */
typedef enum { TH_CURVE, TH_METRO, TH_ELBOW } ThreadStyle;

typedef struct {
  const char *name;
  Color board;
  BgKind bg;
  int tile;
  int bgStep;     // separación de la cuadrícula o de los puntos
  Color bgInk;    // color de la cuadrícula o de los puntos
  Color boardFg;  // texto escrito directamente sobre el tablero (nombres de zona)
  Color vignette; // alfa = intensidad
  float vignetteSize;
  Color colors[5];
  bool darkFill;   // relleno fijo (darkColor) y el color de la tarjeta va al borde o a la pestaña
  Color darkColor; // relleno fijo
  Color borderColor; // si alfa > 0, borde de este color en vez del de la tarjeta
  bool cardTab;    // pestaña de color arriba a la izquierda (cuaderno)
  bool autoFg;     // texto claro sobre las tarjetas de color oscuro (suiza)
  Color fg, muted;
  float radius;
  float borderW;
  bool borderDashed;
  ShadowKind shadow;
  bool foldedCorner; // esquina levantada (corcho)
  FontId titleFont;
  float titleSize;
  bool titleUpper, titleUseColor;
  Color titleColor; // si alfa > 0, color fijo de los títulos (tinta)
  FontId bodyFont;
  float bodySize;
  float tilt;
  float pinSize;
  Color pin, pinHi;
  bool pinUseCard, pinShadow, pinRing;
  Color pinRingColor; // anillo de la chincheta (blanco si alfa = 0)
  Color thread;
  float threadW;
  bool threadDashed, threadGlow, threadShadow;
  ThreadStyle threadStyle;
  Color kinds[5]; // color de cada tipo de hilo (0 = el hilo normal)
  Color labelBg, labelFg;
  float labelRadius;
  Color uiBg, uiFg, uiMuted, uiAccent, uiBorder, selected;
  Color uiAccentFg;  // texto sobre el color de acento
  float selectedW;   // grosor del marco de selección
  bool selectedFill; // selección como pasada de fosforito detrás de la tarjeta (cuaderno)
} Theme;

extern const Theme THEMES[THEME_COUNT];

/** Textura de fondo (baldosa que se repite), generada al vuelo y guardada */
Texture2D theme_background(int theme);
