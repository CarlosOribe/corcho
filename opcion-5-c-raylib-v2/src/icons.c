#include "icons.h"

#include <math.h>

#include "rlgl.h"

static Vector2 P(Vector2 c, float s, float x, float y) { return (Vector2){c.x + x * s / 16, c.y + y * s / 16}; }
static void L(Vector2 c, float s, float x0, float y0, float x1, float y1, float w, Color col) {
  DrawLineEx(P(c, s, x0, y0), P(c, s, x1, y1), w, col);
}
static void arc(Vector2 c, float s, float cx, float cy, float r, float a0, float a1, float w, Color col) {
  int n = 14;
  Vector2 prev = P(c, s, cx + r * cosf(a0 * DEG2RAD), cy + r * sinf(a0 * DEG2RAD));
  for (int k = 1; k <= n; k++) {
    float a = (a0 + (a1 - a0) * k / n) * DEG2RAD;
    Vector2 p = P(c, s, cx + r * cosf(a), cy + r * sinf(a));
    DrawLineEx(prev, p, w, col);
    DrawCircleV(p, w / 2, col);
    prev = p;
  }
}
static void box(Vector2 c, float s, float x, float y, float w, float h, float lw, Color col) {
  Rectangle r = {c.x + x * s / 16, c.y + y * s / 16, w * s / 16, h * s / 16};
  DrawRectangleRoundedLinesEx(r, 0.25f, 4, lw, col);
}

void icon_draw(IconId id, Vector2 c, float s, Color col) {
  float w = fmaxf(1.2f, s / 11);
  switch (id) {
  case IC_UNDO:
  case IC_REDO: {
    float m = id == IC_UNDO ? 1 : -1;
    // flecha curva: arco y punta
    if (id == IC_UNDO) arc(c, s, 1, 2, 5, -90, 90, w, col);
    else arc(c, s, -1, 2, 5, 90, 270, w, col);
    L(c, s, 1 * m, -3, -6 * m, -3, w, col);
    L(c, s, -6 * m, -3, -3 * m, -6, w, col);
    L(c, s, -6 * m, -3, -3 * m, 0, w, col);
    L(c, s, 1 * m, 7, -4 * m, 7, w, col);
    break;
  }
  case IC_BACK:
    L(c, s, 6, 0, -6, 0, w, col);
    L(c, s, -6, 0, -1.5f, -4.5f, w, col);
    L(c, s, -6, 0, -1.5f, 4.5f, w, col);
    break;
  case IC_CHEVRON:
    L(c, s, -4, -2, 0, 2, w, col);
    L(c, s, 0, 2, 4, -2, w, col);
    break;
  case IC_FOCUS:
    DrawRing(c, 6 * s / 16 - w / 2, 6 * s / 16 + w / 2, 0, 360, 32, col);
    DrawCircleV(c, 2.4f * s / 16, col);
    break;
  case IC_OPEN:
    L(c, s, -4, 4, 5, -5, w, col);
    L(c, s, 5, -5, -1, -5, w, col);
    L(c, s, 5, -5, 5, 1, w, col);
    break;
  case IC_CLIP: {
    // clip: dos óvalos alargados uno dentro del otro, inclinados
    rlPushMatrix();
    rlTranslatef(c.x, c.y, 0);
    rlRotatef(40, 0, 0, 1);
    float k = s / 16;
    DrawRectangleRoundedLinesEx((Rectangle){-3 * k, -7 * k, 6 * k, 13 * k}, 1, 8, w, col);
    DrawRectangleRoundedLinesEx((Rectangle){-1.1f * k, -4 * k, 2.2f * k, 8 * k}, 1, 8, w * 0.9f, col);
    rlPopMatrix();
    break;
  }
  case IC_REFRESH:
    arc(c, s, 0, 0, 5.5f, -60, 240, w, col);
    L(c, s, 2.75f, -4.76f, 3.2f, -8.5f, w, col);
    L(c, s, 2.75f, -4.76f, 6.4f, -3.6f, w, col);
    break;
  case IC_TRASH:
    L(c, s, -6, -4, 6, -4, w, col);
    L(c, s, -2, -4, -2, -6.5f, w, col);
    L(c, s, -2, -6.5f, 2, -6.5f, w, col);
    L(c, s, 2, -6.5f, 2, -4, w, col);
    L(c, s, -4.5f, -4, -3.5f, 6.5f, w, col);
    L(c, s, 4.5f, -4, 3.5f, 6.5f, w, col);
    L(c, s, -3.5f, 6.5f, 3.5f, 6.5f, w, col);
    break;
  case IC_FOLDER:
    L(c, s, -7, -5, -2, -5, w, col);
    L(c, s, -2, -5, 0, -3, w, col);
    box(c, s, -7, -3, 14, 9, w, col);
    break;
  case IC_SWAP:
    L(c, s, -6, -3, 6, -3, w, col);
    L(c, s, 6, -3, 3, -6, w, col);
    L(c, s, 6, 3, -6, 3, w, col);
    L(c, s, -6, 3, -3, 6, w, col);
    break;
  case IC_PLUS:
    L(c, s, -5, 0, 5, 0, w, col);
    L(c, s, 0, -5, 0, 5, w, col);
    break;
  case IC_GLOBE:
    DrawRing(c, 6.5f * s / 16 - w / 2, 6.5f * s / 16 + w / 2, 0, 360, 32, col);
    L(c, s, -6.5f, 0, 6.5f, 0, w * 0.8f, col);
    DrawEllipseLines((int)c.x, (int)c.y, 2.8f * s / 16, 6.5f * s / 16, col);
    break;
  case IC_BOARD:
    box(c, s, -6, -6, 12, 13, w, col);
    L(c, s, -3, -2, 3, -2, w, col);
    L(c, s, -3, 1, 3, 1, w, col);
    L(c, s, -3, 4, 1, 4, w, col);
    break;
  case IC_COPY:
    box(c, s, -6, -6, 9, 9, w, col);
    box(c, s, -3, -3, 9, 9, w, col);
    break;
  case IC_ZONE: {
    Rectangle r = {c.x - 6.5f * s / 16, c.y - 5.5f * s / 16, 13 * s / 16, 11 * s / 16};
    for (float d = 0; d < r.width; d += 3.2f * s / 16) {
      DrawLineEx((Vector2){r.x + d, r.y}, (Vector2){fminf(r.x + d + 1.8f * s / 16, r.x + r.width), r.y}, w, col);
      DrawLineEx((Vector2){r.x + d, r.y + r.height}, (Vector2){fminf(r.x + d + 1.8f * s / 16, r.x + r.width), r.y + r.height}, w, col);
    }
    for (float d = 0; d < r.height; d += 3.2f * s / 16) {
      DrawLineEx((Vector2){r.x, r.y + d}, (Vector2){r.x, fminf(r.y + d + 1.8f * s / 16, r.y + r.height)}, w, col);
      DrawLineEx((Vector2){r.x + r.width, r.y + d}, (Vector2){r.x + r.width, fminf(r.y + d + 1.8f * s / 16, r.y + r.height)}, w, col);
    }
    break;
  }
  case IC_NOTE:
    box(c, s, -6, -6, 12, 12, w, col);
    L(c, s, -3, -2, 3, -2, w, col);
    L(c, s, -3, 1.5f, 2, 1.5f, w, col);
    break;
  case IC_MINI:
    box(c, s, -4, -4, 8, 8, w, col);
    break;
  case IC_TITLE:
    L(c, s, -5, -5, 5, -5, w * 1.3f, col);
    L(c, s, 0, -5, 0, 6, w * 1.3f, col);
    break;
  case IC_PHOTO:
    box(c, s, -6, -7, 12, 14, w, col);
    L(c, s, -4, 1, -1, -2, w, col);
    L(c, s, -1, -2, 1, 0, w, col);
    L(c, s, 1, 0, 2.5f, -1.5f, w, col);
    L(c, s, 2.5f, -1.5f, 4, 1, w, col);
    break;
  case IC_TASKS:
    box(c, s, -6, -6, 5, 5, w, col);
    L(c, s, 1, -3.5f, 6, -3.5f, w, col);
    box(c, s, -6, 1, 5, 5, w, col);
    L(c, s, -5, 3.5f, -3.8f, 4.8f, w, col);
    L(c, s, -3.8f, 4.8f, -1.5f, 1.8f, w, col);
    L(c, s, 1, 3.5f, 6, 3.5f, w, col);
    break;
  case IC_SCISSORS:
    DrawRing(P(c, s, -3.5f, 4), 1.9f * s / 16, 1.9f * s / 16 + w, 0, 360, 16, col);
    DrawRing(P(c, s, 3.5f, 4), 1.9f * s / 16, 1.9f * s / 16 + w, 0, 360, 16, col);
    L(c, s, -2.2f, 2.4f, 4, -6, w, col);
    L(c, s, 2.2f, 2.4f, -4, -6, w, col);
    break;
  case IC_CODE:
    L(c, s, -2, -4, -5.5f, 0, w, col);
    L(c, s, -5.5f, 0, -2, 4, w, col);
    L(c, s, 2, -4, 5.5f, 0, w, col);
    L(c, s, 5.5f, 0, 2, 4, w, col);
    L(c, s, 1, -5, -1, 5, w * 0.9f, col);
    break;
  case IC_MORE:
    DrawCircleV(P(c, s, -4.5f, 0), w * 1.3f, col);
    DrawCircleV(P(c, s, 0, 0), w * 1.3f, col);
    DrawCircleV(P(c, s, 4.5f, 0), w * 1.3f, col);
    break;
  case IC_FIT:
    L(c, s, -6, -2.5f, -6, -6, w, col);
    L(c, s, -6, -6, -2.5f, -6, w, col);
    L(c, s, 6, -2.5f, 6, -6, w, col);
    L(c, s, 6, -6, 2.5f, -6, w, col);
    L(c, s, -6, 2.5f, -6, 6, w, col);
    L(c, s, -6, 6, -2.5f, 6, w, col);
    L(c, s, 6, 2.5f, 6, 6, w, col);
    L(c, s, 6, 6, 2.5f, 6, w, col);
    break;
  case IC_MINUS:
    L(c, s, -5, 0, 5, 0, w * 1.2f, col);
    break;
  case IC_SEARCH:
    DrawRing(P(c, s, -1.8f, -1.8f), 3.2f * s / 16, 3.2f * s / 16 + w, 0, 360, 16, col);
    L(c, s, 1.2f, 1.2f, 5.5f, 5.5f, w * 1.4f, col);
    break;
  }
}
