// Markdown sencillo para el texto de las tarjetas (lo mismo que markdown.ts de las otras versiones):
//   # Título  ## Subtítulo  ### Apartado   - lista  1. numerada  - [ ] tarea  > cita  ---
//   **negrita**  *cursiva*  `código`  ~~tachado~~  [[Otra idea]]  #etiqueta  https://enlaces
// Se "coloca" una vez (cada trozo de texto con su posición, fuente y estilo) y se dibuja muchas.
#pragma once
#include "raylib.h"
#include "text.h"

enum {
  MD_BOLD = 1 << 0,
  MD_ITALIC = 1 << 1,
  MD_CODE = 1 << 2,
  MD_STRIKE = 1 << 3,
  MD_TAG = 1 << 4,
  MD_WIKI = 1 << 5,
  MD_URL = 1 << 6,
  MD_DIM = 1 << 7,  // viñetas (algo más claras)
  MD_DONE = 1 << 8, // tarea hecha (tachada y clara)
  MD_QUOTE = 1 << 9,
};

typedef struct {
  float x, y, w, size, lh; // y = arriba de la línea; lh = alto de la línea
  int start, len;          // texto en buf
  int flags;
  FontId font;
  int payload; // etiqueta / destino / dirección (desplazamiento en buf), o -1
} MdRun;

typedef enum { DECO_CHECK, DECO_CHECK_DONE, DECO_HR, DECO_QUOTE } DecoKind;
typedef struct {
  DecoKind kind;
  Rectangle r;
  int task; // número de tarea (casillas)
} MdDeco;

typedef struct {
  FontId regular, bold, semibold, code;
  float size, width;
  bool center;
  int maxLines; // 0 = sin límite
} MdStyle;

typedef struct MdLayout {
  char *buf;
  int nbuf, cbuf;
  MdRun *runs;
  int n, cap;
  MdDeco *deco;
  int nd, cd;
  float h;
} MdLayout;

typedef enum { HIT_NONE, HIT_TASK, HIT_TAG, HIT_WIKI, HIT_URL } HitKind;
typedef struct {
  HitKind kind;
  int task;         // HIT_TASK
  const char *text; // etiqueta, destino o dirección
} MdHit;

void md_layout(MdLayout *m, const char *src, const MdStyle *st);
void md_free(MdLayout *m);
/** Dibuja en (x, y). `activeTag` resalta esa etiqueta (filtro activo) */
void md_draw(const MdLayout *m, float x, float y, Color fg, Color accent, float alpha, const char *activeTag, Vector2 mouseLocal);
/** ¿Qué hay en ese punto (relativo a la esquina del texto)? */
MdHit md_hit(const MdLayout *m, Vector2 p);
