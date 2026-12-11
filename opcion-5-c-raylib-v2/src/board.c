// Vista del tablero: todo lo que pasa dentro del lienzo.
// Las tarjetas se dibujan con rlgl (la capa de OpenGL de raylib): se traslada y gira
// el sistema de coordenadas y se dibuja la tarjeta "recta" en coordenadas locales.
//
// Orden de dibujo: fondo → zonas → hilos (con flechas y etiquetas) → tarjetas → rectángulo de selección.

#include "board.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "icons.h"
#include "md.h"
#include "platform.h"
#include "raymath.h"
#include "rlgl.h"
#include "text.h"
#include "theme.h"
#include "ui.h"

#define PIN_Y 4.0f
#define DOUBLE_CLICK 0.32
#define MIN_ZOOM 0.05f
#define MAX_ZOOM 3.0f
#define ZONE_BAR 40.0f

typedef enum { M_NONE, M_PAN, M_PRESS, M_DRAG, M_CONNECT, M_BAND, M_RESIZE, M_ZDRAG, M_ZRESIZE, M_DRAW, M_WAYPOINT, M_TEXTSEL } Mode;

/** Medidas de una tarjeta (dependen del tema, del tipo, del ancho y del texto) */
typedef struct CardView {
  MdLayout md;
  float w, cw, padX, padTop, padBottom;
  FontId tFont, bFont;
  float tSize, tLh, bSize, bLh;
  bool center;
  int photoIdx; // adjunto que hace de foto (tipo foto), o -1
  Rectangle photo;
  bool web;
  Rectangle webBox;
  float webImgH;
  float titleY, titleH;
  bool showBody, rawBody;
  float bodyY, bodyH;
  int done, total;
  float progY;
  Rectangle *attR; // un rectángulo por adjunto (el de la foto queda vacío)
  int nattR;
  Rectangle boardR;
  float toolsY;
} CardView;

static Camera2D cam = {.zoom = 1};
static int layoutGen = 1;

// ---- selección ----
static Idea **selv;
static int nsel, csel;
static Group *selGroup;
static int selLink = -1;
static Idea *hover;
static Group *hoverGroup;
static int hoverLink = -1;

// ---- arrastres ----
static Mode mode;
static Idea *modeCard;
static Group *modeGroup;
static Vector2 pressScreen, pressWorld, panMouse, panTarget;
static Vector2 *dragStart; // posición inicial de cada seleccionada (o de los miembros de la zona)
static Idea **dragSet;
static int ndrag;
static Vector2 groupStart, groupSize;
static float resizeStartW;
static int pressField = -1, pressCaret;
static int caret_at_local(Idea *i, int field, Vector2 l);
static bool pressWasSelected;

// ---- edición ----
static Idea *edit;
static int editField; // 0 título, 1 texto
static int caret;
static int anchor;
static double caretTime;

static double lastClickTime = -10;
static void *lastClickTarget;
static Vector2 lastClickPos;

// ---- filtros ----
static char query[256];
static char tagFilter[128];
static bool focusMode;
static int markGen = 1;

static int thumbsThisFrame;
static int wantCursor;

static void sel_none(void);
static void finish_edit(void);

static const Theme *T(void) { return &THEMES[g_board.theme]; }
static Color fade(Color c, float a) { return (Color){c.r, c.g, c.b, (unsigned char)(c.a * a)}; }
static Rectangle inflate(Rectangle r, float d) { return (Rectangle){r.x - d, r.y - d, r.width + 2 * d, r.height + 2 * d}; }
static bool ctrl_down(void) { return IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL); }
static bool shift_down(void) { return IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT); }
static bool alt_down(void) { return IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT); }

static bool snapVActive = false;
static float snapVX = 0.0f;
static bool snapHActive = false;
static float snapHY = 0.0f;

static bool drawMode = false;
static float drawWidth = 3.0f;
static int drawColorIdx = -1;
static bool drawEraser = false;

void view_toggle_draw_mode(void) {
  drawMode = !drawMode;
  if (drawMode) {
    sel_none();
    finish_edit();
    snprintf(g_status, sizeof g_status, "Modo boceto activo (P o Esc para salir · Shift línea recta)");
  } else {
    snprintf(g_status, sizeof g_status, "Modo boceto desactivado");
  }
}
bool view_is_drawing(void) { return drawMode; }
void view_toggle_eraser(void) {
  drawEraser = !drawEraser;
  if (drawEraser) snprintf(g_status, sizeof g_status, "Borrador activo: toca un trazo para borrarlo");
  else snprintf(g_status, sizeof g_status, "Lápiz activo");
}
bool view_is_eraser(void) { return drawEraser; }
void view_set_draw_width(float w) { drawWidth = w; }
float view_get_draw_width(void) { return drawWidth; }
void view_set_draw_color(int colorIdx) { drawColorIdx = colorIdx; }
int view_get_draw_color(void) { return drawColorIdx; }

void view_delete_stroke_near(Vector2 worldPos, float radius) {
  for (int s = g_board.nstrokes - 1; s >= 0; s--) {
    Stroke *st = &g_board.strokes[s];
    bool hit = false;
    for (int p = 0; p < st->npts; p++) {
      if (Vector2Distance(st->pts[p], worldPos) <= radius + st->width) {
        hit = true;
        break;
      }
    }
    if (hit) {
      stroke_free(st);
      memmove(&g_board.strokes[s], &g_board.strokes[s + 1], sizeof(Stroke) * (size_t)(g_board.nstrokes - s - 1));
      g_board.nstrokes--;
      app_changed();
      break;
    }
  }
}

int view_cursor(void) { return wantCursor; }

// ---------------------------------------------------------------------------
// Selección
// ---------------------------------------------------------------------------

static bool is_sel(const Idea *i) {
  for (int k = 0; k < nsel; k++)
    if (selv[k] == i) return true;
  return false;
}

static void sel_add(Idea *i) {
  if (!i || is_sel(i)) return;
  if (nsel == csel) {
    csel = csel ? csel * 2 : 16;
    selv = realloc(selv, sizeof(Idea *) * (size_t)csel);
  }
  selv[nsel++] = i;
}

static void sel_remove(const Idea *i) {
  for (int k = 0; k < nsel; k++) {
    if (selv[k] != i) continue;
    memmove(&selv[k], &selv[k + 1], sizeof(Idea *) * (size_t)(nsel - k - 1));
    nsel--;
    return;
  }
}

static void sel_none(void) {
  nsel = 0;
  selGroup = NULL;
  selLink = -1;
}

static void sel_only(Idea *i) {
  sel_none();
  sel_add(i);
}

static Idea *single(void) { return nsel == 1 ? selv[0] : NULL; }

int view_selection(Idea ***out) {
  *out = selv;
  return nsel;
}
Group *view_selected_group(void) { return selGroup; }
int view_selected_link(void) { return selLink; }
void view_clear_selection(void) { sel_none(); }

void view_select_all(void) {
  sel_none();
  for (int k = 0; k < g_board.n; k++) sel_add(g_board.ideas[k]);
}

// ---------------------------------------------------------------------------
// Cámara
// ---------------------------------------------------------------------------

Vector2 view_screen_to_world(Vector2 s) { return GetScreenToWorld2D(s, cam); }
float view_zoom(void) { return cam.zoom; }

void view_zoom_at(float factor, Vector2 screen) {
  Vector2 before = GetScreenToWorld2D(screen, cam);
  cam.zoom = Clamp(cam.zoom * factor, MIN_ZOOM, MAX_ZOOM);
  cam.offset = (Vector2){0, 0};
  cam.target = Vector2Subtract(before, Vector2Scale(screen, 1.0f / cam.zoom));
}

Rectangle view_visible_world(void) {
  return (Rectangle){cam.target.x, cam.target.y, GetScreenWidth() / cam.zoom, GetScreenHeight() / cam.zoom};
}

void view_center_on(Vector2 w) {
  cam.target = (Vector2){w.x - GetScreenWidth() / 2.0f / cam.zoom, w.y - GetScreenHeight() / 2.0f / cam.zoom};
}

Vector2 view_drop_point(void) {
  Vector2 m = GetMousePosition();
  bool inside = m.x > 0 && m.y > 0 && m.x < GetScreenWidth() && m.y < GetScreenHeight();
  return GetScreenToWorld2D(inside ? m : (Vector2){GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f}, cam);
}

static void forget_hook(Idea *i) { view_forget(i); }

void view_init(void) {
  cam = (Camera2D){.zoom = 1};
  idea_cache_free = forget_hook;
}
void view_relayout(void) { layoutGen++; }

void view_reset(void) {
  sel_none();
  hover = NULL;
  hoverGroup = NULL;
  hoverLink = -1;
  edit = NULL;
  mode = M_NONE;
  modeCard = NULL;
  modeGroup = NULL;
  ndrag = 0;
  layoutGen++;
}

// ---------------------------------------------------------------------------
// Miniaturas (adjuntos, foto y vista previa web)
// ---------------------------------------------------------------------------

static bool is_image(const char *name) {
  const char *dot = strrchr(name, '.');
  if (!dot) return false;
  char ext[8] = {0};
  for (int k = 0; k < 7 && dot[k + 1]; k++) ext[k] = (char)tolower((unsigned char)dot[k + 1]);
  return !strcmp(ext, "png") || !strcmp(ext, "jpg") || !strcmp(ext, "jpeg") || !strcmp(ext, "gif") || !strcmp(ext, "bmp") ||
         !strcmp(ext, "tga") || !strcmp(ext, "qoi");
}

static Texture2D thumb_tex(const Attachment *a) {
  return (Texture2D){a->thumbId, a->thumbW, a->thumbH, 2, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
}

static void unload_thumb(Attachment *a) {
  if (a->thumbState == 1) UnloadTexture(thumb_tex(a));
  a->thumbState = 0;
}

static void load_thumb(Idea *i, Attachment *a) {
  if (a->thumbState != 0) return;
  if (!is_image(a->name) && !is_image(a->stored)) {
    a->thumbState = -1;
    return;
  }
  if (thumbsThisFrame >= 2) return;
  thumbsThisFrame++;
  char path[2048];
  snprintf(path, sizeof path, "%s%c%s", plat_attach_dir(), plat_sep(), a->stored);
  size_t len = 0;
  char *data = plat_read_file(path, &len);
  a->thumbState = -1;
  if (data) {
    const char *dot = strrchr(a->stored, '.');
    Image img = LoadImageFromMemory(dot ? dot : ".png", (unsigned char *)data, (int)len);
    free(data);
    if (img.data) {
      ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
      if (img.width > 520) ImageResize(&img, 520, img.height * 520 / img.width);
      Texture2D t = LoadTextureFromImage(img);
      UnloadImage(img);
      GenTextureMipmaps(&t);
      SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
      a->thumbId = t.id;
      a->thumbW = t.width;
      a->thumbH = t.height;
      a->thumbState = 1;
    }
  }
  idea_touch(i);
}

/** Dibuja la imagen llenando el rectángulo (como object-fit: cover) */
static void draw_cover(const Attachment *a, Rectangle r, float alpha) {
  Texture2D tex = thumb_tex(a);
  float sr = r.width / r.height, ir = (float)tex.width / tex.height;
  Rectangle src = {0, 0, (float)tex.width, (float)tex.height};
  if (ir > sr) {
    src.width = tex.height * sr;
    src.x = (tex.width - src.width) / 2;
  } else {
    src.height = tex.width / sr;
    src.y = (tex.height - src.height) / 2;
  }
  DrawTexturePro(tex, src, r, (Vector2){0, 0}, 0, fade(WHITE, alpha));
}

void view_forget(Idea *i) {
  for (int k = 0; k < i->natt; k++) unload_thumb(&i->att[k]);
  if (i->hasWebImg) unload_thumb(&i->webImg);
  if (i->cv) {
    md_free(&i->cv->md);
    free(i->cv->attR);
    free(i->cv);
    i->cv = NULL;
  }
  sel_remove(i);
  for (int k = 0; k < ndrag; k++)
    if (dragSet[k] == i) dragSet[k] = NULL;
  if (edit == i) edit = NULL;
  if (hover == i) hover = NULL;
  if (modeCard == i) {
    mode = M_NONE;
    modeCard = NULL;
  }
  selLink = hoverLink = -1; // los índices de los hilos cambian
}

// ---------------------------------------------------------------------------
// Medidas de la tarjeta
// ---------------------------------------------------------------------------

/** Mayúsculas (ASCII y Latín-1) sin cambiar la longitud en bytes */
static void upper_copy(char *dst, const char *src, size_t cap) {
  size_t k = 0;
  for (; src[k] && k + 1 < cap; k++) {
    unsigned char c = (unsigned char)src[k];
    if (c >= 'a' && c <= 'z') c -= 32;
    else if (k > 0 && (unsigned char)src[k - 1] == 0xC3 && c >= 0xA0 && c <= 0xBE && c != 0xB7) c -= 0x20;
    dst[k] = (char)c;
  }
  dst[k] = 0;
}

static const char *title_text(const Idea *i) {
  static char buf[4096];
  if (!T()->titleUpper || i->kind == K_FOTO) return i->title;
  upper_copy(buf, i->title, sizeof buf);
  return buf;
}

static FontId bold_of(FontId f) { return f == F_CAVEAT_600 || f == F_CAVEAT_700 ? F_CAVEAT_700 : F_INTER_700; }
static FontId semi_of(FontId f) { return f == F_CAVEAT_600 || f == F_CAVEAT_700 ? F_CAVEAT_700 : F_INTER_600; }

static float att_height(const CardView *v, const Attachment *a) {
  if (a->thumbState == 1) return fminf(160, v->cw * a->thumbH / (float)a->thumbW);
  if (a->thumbState == 0 && is_image(a->name)) return 120; // aún cargando
  return 28;
}

static bool editing_body(const Idea *i) { return edit == i && editField == 1; }

static void layout(Idea *i) {
  if (i->layoutGen == layoutGen && i->cv) return;
  const Theme *t = T();
  if (!i->cv) i->cv = calloc(1, sizeof(CardView));
  CardView *v = i->cv;
  v->w = idea_width(i);
  v->padX = 14;
  v->padTop = 18;
  v->padBottom = 10;
  v->tFont = t->titleFont;
  v->tSize = t->titleSize;
  v->tLh = t->titleSize * 1.1f;
  v->bFont = t->bodyFont;
  v->bSize = t->bodySize;
  v->center = false;
  switch (i->kind) {
  case K_MINI:
    v->padX = 10;
    v->padTop = 13;
    v->padBottom = 8;
    v->tSize *= 0.78f;
    v->tLh = v->tSize * 1.1f;
    v->bSize *= 0.92f;
    break;
  case K_TITULO:
    v->padX = 18;
    v->padTop = 26;
    v->padBottom = 14;
    v->tSize *= 1.9f;
    v->tLh = v->tSize * 1.05f;
    v->center = true;
    break;
  case K_CODE:
    v->padX = 14;
    v->padTop = 18;
    v->padBottom = 12;
    v->tSize *= 0.85f;
    v->tLh = v->tSize * 1.15f;
    v->bFont = F_INTER_500;
    v->bSize *= 0.95f;
    break;
  case K_FOTO:
    v->padX = 12;
    v->padTop = 12;
    v->padBottom = 8;
    v->tFont = F_CAVEAT_700;
    v->tSize *= 0.85f;
    if (t->titleFont != F_CAVEAT_700 && t->titleFont != F_CAVEAT_600) v->tSize *= 1.5f; // Caveat es más pequeña que Inter
    v->tLh = v->tSize * 1.1f;
    v->center = true;
    break;
  default:
    break;
  }
  v->bLh = v->bSize * 1.45f;
  v->cw = v->w - 2 * v->padX;
  float y = v->padTop;

  // foto: la primera imagen adjunta
  v->photoIdx = -1;
  if (i->kind == K_FOTO) {
    for (int k = 0; k < i->natt && v->photoIdx < 0; k++)
      if (is_image(i->att[k].name)) v->photoIdx = k;
    v->photo = (Rectangle){v->padX, y, v->cw, v->cw};
    y += v->cw + 8;
  }
  // vista previa web
  v->web = i->kind == K_WEB && i->webUrl;
  if (v->web) {
    float ih = 0;
    if (i->hasWebImg) {
      if (i->webImg.thumbState == 1) ih = fminf(150, v->cw * i->webImg.thumbH / (float)i->webImg.thumbW);
      else if (i->webImg.thumbState == 0) ih = 100;
    }
    v->webImgH = ih;
    v->webBox = (Rectangle){v->padX, y, v->cw, ih + (ih > 0 ? 7 : 0) + 15};
    y += v->webBox.height + 8;
  }
  // título
  text_wrap(text_world(v->tFont), v->tSize, title_text(i), v->cw, &i->titleLines);
  v->titleY = y;
  v->titleH = fmaxf(1, (float)i->titleLines.n) * v->tLh;
  y += v->titleH;
  // texto
  v->rawBody = editing_body(i);
  v->showBody = v->rawBody || i->body[0] || i->kind == K_NOTA || i->kind == K_MINI;
  v->bodyH = 0;
  if (v->showBody) {
    y += 6;
    v->bodyY = y;
    if (v->rawBody) {
      text_wrap(text_world(v->bFont), v->bSize, i->body, v->cw, &i->bodyLines);
      v->bodyH = fmaxf(1, (float)i->bodyLines.n) * v->bLh;
    } else if (i->body[0]) {
      MdStyle st = {v->bFont, bold_of(v->bFont), semi_of(v->bFont), F_INTER_500, v->bSize, v->cw, v->center, i->kind == K_WEB ? 4 : 0};
      md_layout(&v->md, i->body, &st);
      v->bodyH = fmaxf(v->md.h, v->bLh);
    } else v->bodyH = v->bLh;
    y += v->bodyH;
  }
  // progreso de las tareas
  task_progress(i->body, &v->done, &v->total);
  if (v->total) {
    y += 8;
    v->progY = y;
    y += 11;
  }
  // adjuntos
  v->attR = realloc(v->attR, sizeof(Rectangle) * (size_t)(i->natt ? i->natt : 1));
  v->nattR = i->natt;
  bool first = true;
  for (int k = 0; k < i->natt; k++) {
    if (k == v->photoIdx) {
      v->attR[k] = (Rectangle){0};
      continue;
    }
    y += first ? 10 : 4;
    first = false;
    float h = att_height(v, &i->att[k]);
    v->attR[k] = (Rectangle){v->padX, y, v->cw, h};
    y += h;
  }
  // enlace a otro tablero
  if (i->board[0]) {
    y += 10;
    v->boardR = (Rectangle){v->padX, y, v->cw, 28};
    y += 28;
  }
  y += 10;
  v->toolsY = y;
  y += 20 + v->padBottom;
  i->h = y;
  i->layoutGen = layoutGen;
}

void view_measure(Idea *i) { layout(i); }

static float cw_of(const Idea *i) { return i->cv ? i->cv->w : idea_width(i); }
static bool dragging(const Idea *i) { return mode == M_DRAG && is_sel(i); }
static float card_rot(const Idea *i) { return dragging(i) || (mode == M_RESIZE && modeCard == i) ? 0 : i->tilt * T()->tilt; }
static float card_scale(const Idea *i) { return dragging(i) ? 1.03f : 1; }
static Vector2 card_center(const Idea *i) { return (Vector2){i->x + cw_of(i) / 2, i->y + i->h / 2}; }

static Vector2 to_local(const Idea *i, Vector2 w) {
  Vector2 d = Vector2Rotate(Vector2Subtract(w, card_center(i)), -card_rot(i) * DEG2RAD);
  d = Vector2Scale(d, 1 / card_scale(i));
  return (Vector2){d.x + cw_of(i) / 2, d.y + i->h / 2};
}

static Vector2 to_world(const Idea *i, Vector2 l) {
  Vector2 d = {(l.x - cw_of(i) / 2) * card_scale(i), (l.y - i->h / 2) * card_scale(i)};
  return Vector2Add(card_center(i), Vector2Rotate(d, card_rot(i) * DEG2RAD));
}

static Vector2 pin_world(const Idea *i) { return to_world(i, (Vector2){cw_of(i) / 2, PIN_Y}); }

static bool contains(const Idea *i, Vector2 w) {
  Vector2 l = to_local(i, w);
  // un poco más por abajo a la derecha: el asa de cambiar el ancho
  return l.x >= 0 && l.x <= cw_of(i) + 5 && l.y >= -8 && l.y <= i->h + 5 && !(l.x > cw_of(i) && l.y < i->h - 12);
}

static Idea *card_at(Vector2 w) {
  for (int k = g_board.n - 1; k >= 0; k--) {
    Idea *i = g_board.ideas[k];
    layout(i);
    if (contains(i, w)) return i;
  }
  return NULL;
}

Idea *view_card_at_screen(Vector2 s) { return card_at(GetScreenToWorld2D(s, cam)); }

// ---------------------------------------------------------------------------
// Filtros: búsqueda, #etiqueta y enfoque
// ---------------------------------------------------------------------------

void view_set_query(const char *q) {
  char tmp[256];
  snprintf(tmp, sizeof tmp, "%s", q);
  char *s = tmp;
  while (*s == ' ') s++;
  size_t n = strlen(s);
  while (n && s[n - 1] == ' ') s[--n] = 0;
  lower_copy(query, s, sizeof query);
}

void view_set_tag(const char *tag) { snprintf(tagFilter, sizeof tagFilter, "%s", tag ? tag : ""); }
const char *view_tag(void) { return tagFilter[0] ? tagFilter : NULL; }
void view_toggle_focus(void) { focusMode = !focusMode; }
bool view_focus(void) { return focusMode; }

/** La idea enfocada y sus vecinas llevan la marca de este fotograma */
static Idea *focus_card(void) { return focusMode ? single() : NULL; }

static void mark_focus(void) {
  markGen++;
  Idea *f = focus_card();
  if (!f) return;
  f->mark = markGen;
  for (int l = 0; l < g_board.nl; l++) {
    Link *k = &g_board.links[l];
    if (k->a == f) k->b->mark = markGen;
    if (k->b == f) k->a->mark = markGen;
  }
}

static bool any_filter(void) { return query[0] || tagFilter[0] || focus_card(); }

static bool dimmed(const Idea *i) {
  if (focus_card() && i->mark != markGen) return true;
  if (tagFilter[0] && !idea_has_tag(i, tagFilter)) return true;
  if (!query[0]) return false;
  static char hay[8192], low[8192];
  int used = snprintf(hay, sizeof hay, "%s %s ", i->title, i->body);
  for (int a = 0; a < i->natt && used < (int)sizeof hay - 1; a++) used += snprintf(hay + used, sizeof hay - used, "%s ", i->att[a].name);
  if (i->webUrl && used < (int)sizeof hay - 1) snprintf(hay + used, sizeof hay - used, "%s %s", i->webUrl, i->webSite ? i->webSite : "");
  lower_copy(low, hay, sizeof low);
  return strstr(low, query) == NULL;
}

static bool group_dimmed(const Group *g) {
  if (!any_filter()) return false;
  for (int k = 0; k < g_board.n; k++)
    if (group_contains(g, g_board.ideas[k]) && !dimmed(g_board.ideas[k])) return false;
  return true;
}

// ---------------------------------------------------------------------------
// Líneas discontinuas y formas
// ---------------------------------------------------------------------------

static void rrect(Rectangle r, float radius, Color c) {
  float m = fminf(r.width, r.height);
  if (radius * cam.zoom <= 0.75f || m <= 0) DrawRectangleRec(r, c);
  else DrawRectangleRounded(r, fminf(1, 2 * radius / m), 8, c);
}

static void rrect_lines(Rectangle r, float radius, float w, Color c) {
  float m = fminf(r.width, r.height);
  DrawRectangleRoundedLinesEx(r, radius <= 0.5f ? 0 : fminf(1, 2 * radius / m), 8, w, c);
}

/** Recorre una línea quebrada dibujando solo los tramos "con tinta" */
static void dashed_path(const Vector2 *p, int n, float on, float off, float w, Color c) {
  float dist = 0;
  for (int k = 1; k < n; k++) {
    float len = Vector2Distance(p[k - 1], p[k]);
    float d = 0;
    while (d < len) {
      float phase = fmodf(dist + d, on + off);
      float step = phase < on ? fminf(on - phase, len - d) : fminf(on + off - phase, len - d);
      if (phase < on) DrawLineEx(Vector2Lerp(p[k - 1], p[k], d / len), Vector2Lerp(p[k - 1], p[k], (d + step) / len), w, c);
      d += step;
    }
    dist += len;
  }
}

/** Contorno de un rectángulo redondeado como línea quebrada (para dibujarlo discontinuo) */
static int rounded_outline(Rectangle r, float rad, Vector2 *out) {
  rad = fminf(rad, fminf(r.width, r.height) / 2);
  int n = 0;
  const int seg = 6;
  Vector2 cs[4] = {{r.x + r.width - rad, r.y + rad}, {r.x + r.width - rad, r.y + r.height - rad}, {r.x + rad, r.y + r.height - rad}, {r.x + rad, r.y + rad}};
  float a0[4] = {-90, 0, 90, 180};
  for (int q = 0; q < 4; q++)
    for (int s = 0; s <= seg; s++) {
      float a = (a0[q] + 90.0f * s / seg) * DEG2RAD;
      out[n++] = (Vector2){cs[q].x + rad * cosf(a), cs[q].y + rad * sinf(a)};
    }
  out[n] = out[0];
  return n + 1;
}

static void dashed_rrect(Rectangle r, float rad, float w, float on, float off, Color c) {
  Vector2 pts[32];
  int n = rounded_outline(r, rad, pts);
  dashed_path(pts, n, on, off, w, c);
}

// ---------------------------------------------------------------------------
// Zonas
// ---------------------------------------------------------------------------

static Rectangle zone_rect(const Group *g) { return (Rectangle){g->x, g->y, g->w, g->h}; }
static Rectangle zone_bar(const Group *g) { return (Rectangle){g->x, g->y, g->w, ZONE_BAR}; }
static Rectangle zone_resize(const Group *g) { return (Rectangle){g->x + g->w - 18, g->y + g->h - 18, 20, 20}; }
static Vector2 zone_swatch(const Group *g, int k) { return (Vector2){g->x + g->w - 14 - (COLOR_COUNT - 1 - k) * 20, g->y + ZONE_BAR / 2}; }
static bool zone_tools(const Group *g) { return g == hoverGroup || g == selGroup; }

static Group *zone_at(Vector2 w, bool barOnly) {
  for (int k = g_board.ng - 1; k >= 0; k--) {
    Group *g = g_board.groups[k];
    if (CheckCollisionPointRec(w, zone_bar(g)) || CheckCollisionPointRec(w, zone_resize(g))) return g;
    if (!barOnly && CheckCollisionPointRec(w, zone_rect(g))) return g;
  }
  return NULL;
}

static void draw_zone(Group *g) {
  const Theme *t = T();
  Color c = t->colors[g->color % COLOR_COUNT];
  float a = group_dimmed(g) ? 0.35f : 1;
  float rad = t->radius + 10;
  Rectangle r = zone_rect(g);
  if (g == selGroup) rrect_lines(inflate(r, 2), rad + 2, 2, t->selected);
  rrect(r, rad, fade(c, 0.16f * a));
  dashed_rrect(r, rad, 2, 7, 5, fade(c, a));
  // título
  bool papel = g_board.theme == 2;
  Color fg = papel ? (Color){29, 29, 31, 255} : t->uiFg;
  Font f = text_world(t->titleFont == F_INTER_400 ? F_INTER_700 : t->titleFont);
  float size = t->titleFont == F_CAVEAT_600 || t->titleFont == F_CAVEAT_700 ? 26 : 20;
  const char *title = g->title[0] ? g->title : "Zona";
  float maxw = g->w - 24 - (zone_tools(g) ? COLOR_COUNT * 20 + 8 : 0);
  if (!papel) text_draw_clip(f, title, g->x + 13, g->y + (ZONE_BAR - size) / 2 + 1.5f, size, maxw, fade(BLACK, 0.25f * a));
  text_draw_clip(f, title, g->x + 12, g->y + (ZONE_BAR - size) / 2, size, maxw, fade(fg, (g->title[0] ? 1 : 0.5f) * a));
  if (zone_tools(g)) {
    for (int k = 0; k < COLOR_COUNT; k++) {
      Vector2 sc = zone_swatch(g, k);
      if (g->color == k) DrawCircleV(sc, 9.5f, fg);
      DrawCircleV(sc, 8, fade(BLACK, 0.25f));
      DrawCircleV(sc, 6.8f, t->colors[k]);
    }
    // asa de cambiar el tamaño
    Vector2 p = {g->x + g->w - 7, g->y + g->h - 7};
    DrawLineEx((Vector2){p.x, p.y - 9}, p, 2.5f, c);
    DrawLineEx((Vector2){p.x - 9, p.y}, p, 2.5f, c);
  }
}

// ---------------------------------------------------------------------------
// Hilos
// ---------------------------------------------------------------------------

/** El hilo "cuelga" un poco: curva cuadrática con el control por debajo del centro */
static Vector2 sag_control(Vector2 a, Vector2 b) {
  float sag = fminf(90, Vector2Distance(a, b) * 0.12f);
  return (Vector2){(a.x + b.x) / 2, (a.y + b.y) / 2 + sag * 2};
}

static Vector2 quad(Vector2 a, Vector2 c, Vector2 b, float t) {
  float u = 1 - t;
  return (Vector2){u * u * a.x + 2 * u * t * c.x + t * t * b.x, u * u * a.y + 2 * u * t * c.y + t * t * b.y};
}

static float seg_dist(Vector2 p, Vector2 a, Vector2 b) {
  Vector2 ab = Vector2Subtract(b, a);
  float len2 = Vector2LengthSqr(ab);
  float t = len2 > 0 ? Clamp(Vector2DotProduct(Vector2Subtract(p, a), ab) / len2, 0, 1) : 0;
  return Vector2Distance(p, Vector2Add(a, Vector2Scale(ab, t)));
}

static Vector2 card_port(const Idea *i, int port) {
  float w = cw_of(i), h = i->h;
  switch (port) {
  case 0: return to_world(i, (Vector2){w / 2, PIN_Y}); // Norte (chincheta)
  case 1: return to_world(i, (Vector2){w / 2, h});     // Sur
  case 2: return to_world(i, (Vector2){0, h / 2});     // Oeste
  case 3: return to_world(i, (Vector2){w, h / 2});     // Este
  default: return pin_world(i);
  }
}

static void best_link_ports(const Idea *from, const Idea *to, Vector2 *outA, Vector2 *outB) {
  float bestDist = 1e9f;
  Vector2 bestA = pin_world(from);
  Vector2 bestB = pin_world(to);
  for (int p1 = 0; p1 < 4; p1++) {
    Vector2 pa = card_port(from, p1);
    for (int p2 = 0; p2 < 4; p2++) {
      Vector2 pb = card_port(to, p2);
      float d = Vector2Distance(pa, pb);
      if (d < bestDist) {
        bestDist = d;
        bestA = pa;
        bestB = pb;
      }
    }
  }
  *outA = bestA;
  *outB = bestB;
}

static void link_points(const Link *k, Vector2 *a, Vector2 *c, Vector2 *b) {
  layout(k->a);
  layout(k->b);
  best_link_ports(k->a, k->b, a, b);
  if (k->cx != 0.0f || k->cy != 0.0f) {
    *c = (Vector2){k->cx, k->cy};
  } else {
    *c = sag_control(*a, *b);
  }
}

static Font label_font(void) { return text_world(g_board.theme == 1 ? F_CAVEAT_600 : F_INTER_600); }
static float label_size(void) { return g_board.theme == 1 ? 16 : 11.5f; }

/** Etiqueta de papel que cuelga del hilo (vacía si no tiene) */
static Rectangle link_label_rect(const Link *k) {
  if (!k->label || !k->label[0]) return (Rectangle){0};
  Vector2 a, c, b;
  link_points(k, &a, &c, &b);
  Vector2 mid = quad(a, c, b, 0.5f);
  if (LINK_ARROW[k->kind]) mid.y += 20;
  float w = text_width(label_font(), label_size(), k->label, (int)strlen(k->label)) + 16;
  float h = label_size() * 1.2f + 6;
  return (Rectangle){mid.x - w / 2, mid.y - h / 2, w, h};
}

/** Hilo más cercano a un punto (distancia real a la curva) o cuya etiqueta está debajo */
static int link_near(Vector2 w) {
  float tol = fmaxf(10 / cam.zoom, 4);
  int best = -1;
  float bestD = tol;
  for (int l = 0; l < g_board.nl; l++) {
    Link *k = &g_board.links[l];
    if (CheckCollisionPointRec(w, link_label_rect(k))) return l;
    Vector2 a, c, b;
    link_points(k, &a, &c, &b);
    if (k->kind == L_ORTO) {
      Vector2 p1 = a, p4 = b;
      Vector2 p2 = (k->cx != 0 || k->cy != 0) ? (Vector2){c.x, a.y} : (Vector2){(a.x + b.x) / 2, a.y};
      Vector2 p3 = (k->cx != 0 || k->cy != 0) ? (Vector2){c.x, b.y} : (Vector2){(a.x + b.x) / 2, b.y};
      float d1 = seg_dist(w, p1, p2), d2 = seg_dist(w, p2, p3), d3 = seg_dist(w, p3, p4);
      float d = fminf(d1, fminf(d2, d3));
      if (d < bestD) {
        bestD = d;
        best = l;
      }
      continue;
    }
    Vector2 prev = a;
    for (int s = 1; s <= 32; s++) {
      Vector2 p = quad(a, c, b, s / 32.0f);
      float d = seg_dist(w, prev, p);
      if (d < bestD) {
        bestD = d;
        best = l;
      }
      prev = p;
    }
  }
  return best;
}

static void draw_orthogonal(Vector2 a, Vector2 c, Vector2 b, float w, Color col, bool hasCustomC) {
  Vector2 p1 = a;
  Vector2 p4 = b;
  Vector2 p2, p3;
  if (hasCustomC) {
    p2 = (Vector2){c.x, a.y};
    p3 = (Vector2){c.x, b.y};
  } else {
    float midX = (a.x + b.x) / 2.0f;
    p2 = (Vector2){midX, a.y};
    p3 = (Vector2){midX, b.y};
  }
  DrawLineEx(p1, p2, w, col);
  DrawLineEx(p2, p3, w, col);
  DrawLineEx(p3, p4, w, col);
  DrawCircleV(p2, w * 0.75f, col);
  DrawCircleV(p3, w * 0.75f, col);
}

static void draw_curve(Vector2 a, Vector2 c, Vector2 b, float w, Color col, float on, float off) {
  if (on <= 0) {
    DrawSplineSegmentBezierQuadratic(a, c, b, w, col);
    return;
  }
  int steps = (int)fmaxf(8, Vector2Distance(a, b) / 3);
  if (steps > 200) steps = 200;
  Vector2 pts[201];
  for (int s = 0; s <= steps; s++) pts[s] = quad(a, c, b, (float)s / steps);
  dashed_path(pts, steps + 1, on, off, w, col);
}

static void draw_links(void) {
  const Theme *t = T();
  Rectangle vis = inflate(view_visible_world(), 200);
  for (int l = 0; l < g_board.nl; l++) {
    Link *k = &g_board.links[l];
    Vector2 a, c, b;
    link_points(k, &a, &c, &b);
    Rectangle bb = {fminf(a.x, b.x), fminf(a.y, b.y), fabsf(a.x - b.x) + 1, fabsf(a.y - b.y) + 100};
    if (!CheckCollisionRecs(vis, bb)) continue;
    bool s = l == selLink;
    float alpha = dimmed(k->a) || dimmed(k->b) ? 0.12f : 1;
    float w = t->threadW + (s ? 1.5f : 0) + (l == hoverLink && !s ? 0.8f : 0);
    Color col = fade(s ? t->selected : t->kinds[k->kind], alpha);
    if (k->kind == L_ORTO) {
      bool hasC = k->cx != 0.0f || k->cy != 0.0f;
      Vector2 sh = {1, 2};
      if (t->threadShadow) draw_orthogonal(Vector2Add(a, sh), Vector2Add(c, sh), Vector2Add(b, sh), w, fade(BLACK, 0.3f * alpha), hasC);
      draw_orthogonal(a, c, b, w, col, hasC);
      Vector2 mid = hasC ? c : (Vector2){(a.x + b.x) / 2.0f, (a.y + b.y) / 2.0f};
      if (s) {
        DrawCircleV(mid, 6.0f / cam.zoom, fade(BLACK, 0.4f));
        DrawCircleV(mid, 4.5f / cam.zoom, WHITE);
        DrawCircleV(mid, 3.0f / cam.zoom, t->uiAccent);
      }
      continue;
    }
    float on = 0, off = 0;
    if (k->kind == L_DEPENDE) on = 9, off = 6;
    else if (k->kind == L_CONTRADICE) on = 2, off = 6;
    else if (t->threadDashed) on = 7, off = 6;
    if (s) on = off = 0;
    Vector2 sh = {1, 2};
    if (t->threadShadow) draw_curve(Vector2Add(a, sh), Vector2Add(c, sh), Vector2Add(b, sh), w, fade(BLACK, 0.3f * alpha), on, off);
    if (t->threadGlow) draw_curve(a, c, b, w * 4, fade(col, 0.18f), 0, 0);
    draw_curve(a, c, b, w, col, on, off);
    Vector2 mid = quad(a, c, b, 0.5f);
    if (LINK_ARROW[k->kind]) {
      // flecha en el centro, de "desde" hacia "hasta"
      float len = fmaxf(1, Vector2Distance(a, b)), dx = (b.x - a.x) / len, dy = (b.y - a.y) / len, sz = 7 + (s ? 1.5f : 0);
      Vector2 p1 = {mid.x + dx * sz, mid.y + dy * sz};
      Vector2 p2 = {mid.x - dx * sz - dy * sz * 0.85f, mid.y - dy * sz + dx * sz * 0.85f};
      Vector2 p3 = {mid.x - dx * sz + dy * sz * 0.85f, mid.y - dy * sz - dx * sz * 0.85f};
      if (t->threadShadow) DrawTriangle(Vector2Add(p1, sh), Vector2Add(p3, sh), Vector2Add(p2, sh), fade(BLACK, 0.3f * alpha));
      DrawTriangle(p1, p3, p2, col); // en sentido antihorario para raylib
      DrawTriangle(p1, p2, p3, col);
    }
    if (s) {
      DrawCircleV(c, 6.0f / cam.zoom, fade(BLACK, 0.4f));
      DrawCircleV(c, 4.5f / cam.zoom, WHITE);
      DrawCircleV(c, 3.0f / cam.zoom, t->uiAccent);
    }
  }
  if (mode == M_CONNECT && modeCard) {
    Vector2 a = pin_world(modeCard), b = GetScreenToWorld2D(GetMousePosition(), cam);
    draw_curve(a, sag_control(a, b), b, t->threadW, fade(t->thread, 0.7f), 7, 6);
  }
}

/** Etiquetas de los hilos: encima de las tarjetas, para que siempre se lean */
static void draw_link_labels(void) {
  const Theme *t = T();
  for (int l = 0; l < g_board.nl; l++) {
    Link *k = &g_board.links[l];
    if (!k->label || !k->label[0]) continue;
    bool s = l == selLink;
    float alpha = dimmed(k->a) || dimmed(k->b) ? 0.12f : 1;
    Rectangle lr = link_label_rect(k);
    if (lr.width > 0) {
      float rad = t->labelRadius;
      rrect((Rectangle){lr.x, lr.y + 2, lr.width, lr.height}, rad, fade(BLACK, 0.25f * alpha));
      if (s) rrect(inflate(lr, 2), rad + 2, fade(t->selected, alpha));
      rrect(lr, rad, fade(t->labelBg, alpha));
      rrect_lines(lr, rad, 1.5f, fade(s ? t->selected : t->kinds[k->kind], alpha));
      text_draw(label_font(), k->label, (int)strlen(k->label), lr.x + 8, lr.y + 3 + (g_board.theme == 1 ? -1 : 0.5f), label_size(),
                fade(t->labelFg, alpha));
    }
  }
}

// ---------------------------------------------------------------------------
// Dibujo de la tarjeta (en coordenadas locales)
// ---------------------------------------------------------------------------

static void dashed_rect(Rectangle r, float w, Color c) {
  Vector2 p[5] = {{r.x, r.y}, {r.x + r.width, r.y}, {r.x + r.width, r.y + r.height}, {r.x, r.y + r.height}, {r.x, r.y}};
  dashed_path(p, 5, 8, 6, w, c);
}

static float line_off(const CardView *v, Font f, float size, const char *s, const Lines *ls, int line) {
  if (!v->center || line < 0 || line >= ls->n) return 0;
  return (v->cw - text_width(f, size, s + ls->start[line], ls->len[line])) / 2;
}

static void draw_lines(const CardView *v, Font f, float size, float lh, const char *s, const Lines *ls, float y, Color c) {
  for (int k = 0; k < ls->n; k++)
    text_draw(f, s + ls->start[k], ls->len[k], v->padX + line_off(v, f, size, s, ls, k), y + k * lh + (lh - size) / 2, size, c);
}

static void draw_caret(const CardView *v, Font f, float size, float lh, const char *s, const Lines *ls, float y, Color c) {
  if (fmod(GetTime() - caretTime, 1.0) > 0.55) return;
  int line;
  float x;
  text_caret_pos(f, size, s, ls, caret, &line, &x);
  x += line_off(v, f, size, s, ls, line);
  if (ls->n == 0 && v->center) x = v->cw / 2;
  DrawRectangleRec((Rectangle){v->padX + x, y + line * lh + (lh - size * 1.05f) / 2, 1.5f, size * 1.1f}, c);
}

/** Etiqueta pequeña con la extensión del archivo (PDF, TXT…) */
static void file_chip(const char *name, float x, float y, Color fg, float a) {
  const char *dot = strrchr(name, '.');
  char ext[6] = "?";
  if (dot && dot[1]) {
    int k = 0;
    for (; k < 4 && dot[k + 1]; k++) ext[k] = (char)toupper((unsigned char)dot[k + 1]);
    ext[k] = 0;
  }
  Font f = text_world(F_INTER_700);
  float w = text_width(f, 8.5f, ext, (int)strlen(ext)) + 8;
  rrect((Rectangle){x, y, w, 15}, 3, fade(fg, 0.14f * a));
  text_draw(f, ext, (int)strlen(ext), x + 4, y + 3, 8.5f, fade(fg, 0.85f * a));
}

static void format_size(long long b, char *out, size_t cap) {
  if (b < 1024) snprintf(out, cap, "%lld B", b);
  else if (b < 1024 * 1024) snprintf(out, cap, "%.0f KB", b / 1024.0);
  else snprintf(out, cap, "%.1f MB", b / (1024.0 * 1024.0));
}

// herramientas: colores a la izquierda y botones a la derecha
typedef enum { TB_REFRESH, TB_BOARD, TB_CLIP } ToolBtn;
static float swatch_step(const Idea *i) { return i->kind == K_MINI ? 15 : 19; }
static Vector2 swatch_center(const Idea *i, int k) {
  return (Vector2){i->cv->padX + 7 + k * swatch_step(i), i->cv->toolsY + 10};
}
static int tool_count(const Idea *i) { return i->kind == K_WEB && i->webUrl ? 3 : 2; }
static Rectangle tool_rect(const Idea *i, int slot) { // slot 0 = el de más a la derecha
  return (Rectangle){i->cv->w - i->cv->padX - 22 - slot * 24, i->cv->toolsY - 1, 22, 22};
}
static ToolBtn tool_kind(const Idea *i, int slot) { return slot == 0 ? TB_CLIP : slot == 1 ? TB_BOARD : TB_REFRESH; }
static Rectangle resize_rect(const Idea *i) { return (Rectangle){i->cv->w - 11, i->h - 11, 16, 16}; }

static void draw_card(Idea *i) {
  const Theme *t = T();
  layout(i);
  CardView *v = i->cv;
  bool dim = dimmed(i);
  float a = dim ? 0.18f : 1;
  Color col = t->colors[i->color % COLOR_COUNT];
  float W = v->w, h = i->h;
  Rectangle r = {0, 0, W, h};
  bool detail = t->titleSize * cam.zoom > 4.5f; // muy lejos no se dibuja el texto
  bool selected = is_sel(i);

  rlPushMatrix();
  Vector2 c = card_center(i);
  rlTranslatef(c.x, c.y, 0);
  rlRotatef(card_rot(i), 0, 0, 1);
  rlScalef(card_scale(i), card_scale(i), 1);
  rlTranslatef(-W / 2, -h / 2, 0);
  Vector2 local = to_local(i, GetScreenToWorld2D(GetMousePosition(), cam));
  bool tools = (hover == i || (selected && nsel == 1)) && detail;

  // ---- sombra ----
  if (!detail) {
    if (t->shadow == SH_GLOW) DrawRectangleRec(inflate(r, 3), fade(col, 0.15f * a));
    else if (t->shadow != SH_NONE) DrawRectangleRec((Rectangle){1, 3, W, h}, fade(BLACK, 0.18f * a));
  } else if (t->shadow == SH_PAPER) {
    float lift = dragging(i) ? 2.2f : 1;
    for (int k = 5; k >= 1; k--)
      rrect((Rectangle){-k * 0.8f, 6 * lift + k * 1.6f * lift - 4, W + k * 1.6f, h - 2}, t->radius + k, fade(BLACK, 0.055f * a));
    rrect((Rectangle){0, 1, W, h}, t->radius, fade(BLACK, 0.2f * a));
  } else if (t->shadow == SH_SOFT) {
    for (int k = 4; k >= 1; k--) rrect(inflate((Rectangle){0, 4 + k, W, h - 4}, k * 1.5f), t->radius + k, fade(BLACK, 0.025f * a));
  } else if (t->shadow == SH_GLOW) {
    for (int k = 6; k >= 1; k--) rrect(inflate(r, k * 2.2f), t->radius + k * 2.2f, fade(col, 0.045f * a));
  }

  // ---- fondo y borde ----
  if (t->darkFill) rrect(r, t->radius, fade(t->board, a));
  rrect(r, t->radius, fade(t->darkFill ? t->darkColor : col, a));
  if (t->darkFill && t->shadow == SH_GLOW) rrect(inflate(r, -1), t->radius, fade(col, 0.05f * a));
  if (t->foldedCorner && i->kind != K_FOTO)
    DrawTriangle((Vector2){W, h - 38}, (Vector2){W - 38, h}, (Vector2){W, h}, fade(BLACK, 0.08f * a));
  if (t->borderW > 0) {
    Color bc = t->border.a ? fade(t->border, a) : t->darkFill ? fade(col, a) : fade(BLACK, 0.08f * a);
    if (t->borderDashed) dashed_rect(r, t->borderW, bc);
    else rrect_lines(r, t->radius, t->borderW, bc);
  }
  if (selected) rrect_lines(inflate(r, 6), t->radius + 6, 2, t->selected);
  if (query[0] && !dim) {
    float pulse = 0.5f + 0.5f * sinf(GetTime() * 6.0f);
    rrect_lines(inflate(r, 7), t->radius + 7, 2.5f, fade(t->uiAccent, 0.7f + 0.3f * pulse));
  }

  Color titleCol = fade(t->titleUseColor ? col : t->fg, a);
  Color bodyCol = fade(t->fg, a);
  Color muted = fade(t->muted, a);
  Color gray = {127, 127, 127, 255};

  if (i->kind == K_CODE) {
    titleCol = (Color){56, 189, 248, (unsigned char)(255 * a)};
    bodyCol = (Color){241, 245, 249, (unsigned char)(255 * a)};
    muted = (Color){148, 163, 184, (unsigned char)(255 * a)};
  }

  // Puertos magnéticos visibles al pasar el ratón o conectar
  if (hover == i || (mode == M_CONNECT && modeCard != i)) {
    float pr = 3.5f;
    Color portCol = t->uiAccent;
    DrawCircleV((Vector2){W / 2, 3}, pr, portCol);
    DrawCircleV((Vector2){W / 2, h - 3}, pr, portCol);
    DrawCircleV((Vector2){3, h / 2}, pr, portCol);
    DrawCircleV((Vector2){W - 3, h / 2}, pr, portCol);
  }

  // ---- foto ----
  if (i->kind == K_FOTO) {
    Rectangle pr = v->photo;
    if (v->photoIdx >= 0) {
      Attachment *ph = &i->att[v->photoIdx];
      load_thumb(i, ph);
      if (ph->thumbState == 1) draw_cover(ph, pr, a);
      else DrawRectangleRec(pr, fade(BLACK, 0.12f * a));
    } else {
      DrawRectangleRec(pr, fade(BLACK, 0.06f * a));
      dashed_rect(pr, 1.5f, fade(gray, 0.5f * a));
      if (detail) {
        Font f = text_world(F_INTER_500);
        const char *l1 = "Suelta una imagen aquí", *l2 = "o pulsa para elegirla";
        float w1 = text_width(f, 12, l1, (int)strlen(l1)), w2 = text_width(f, 12, l2, (int)strlen(l2));
        icon_draw(IC_PHOTO, (Vector2){pr.x + pr.width / 2, pr.y + pr.height / 2 - 26}, 26, muted);
        text_draw(f, l1, (int)strlen(l1), pr.x + (pr.width - w1) / 2, pr.y + pr.height / 2, 12, muted);
        text_draw(f, l2, (int)strlen(l2), pr.x + (pr.width - w2) / 2, pr.y + pr.height / 2 + 17, 12, muted);
      }
    }
    DrawRectangleLinesEx(pr, 1, fade(BLACK, 0.08f * a));
  }

  // ---- vista previa web ----
  if (v->web) {
    Rectangle wb = v->webBox;
    if (v->webImgH > 0) {
      Rectangle ir = {wb.x, wb.y, wb.width, v->webImgH};
      load_thumb(i, &i->webImg);
      if (i->webImg.thumbState == 1) draw_cover(&i->webImg, ir, a);
      else rrect(ir, t->radius / 2, fade(t->fg, 0.08f * a));
    }
    bool over = CheckCollisionPointRec(local, wb);
    float sy = wb.y + wb.height - 13;
    icon_draw(IC_GLOBE, (Vector2){wb.x + 6, sy + 6}, 12, muted);
    const char *site = i->webSite && i->webSite[0] ? i->webSite : i->webUrl;
    if (detail) text_draw_clip(text_world(F_INTER_500), site, wb.x + 16, sy, 11, wb.width - 16, muted);
    if (over && detail) DrawRectangleRec((Rectangle){wb.x + 16, sy + 13, fminf(wb.width - 16, text_width(text_world(F_INTER_500), 11, site, (int)strlen(site))), 1}, muted);
    if (app_web_busy(i) && detail) {
      const char *l = "Cargando vista previa…";
      text_draw(text_world(F_INTER_500), l, (int)strlen(l), wb.x, wb.y - 0, 11, muted);
    }
  }

  // ---- texto ----
  Font tf = text_world(v->tFont), bf = text_world(v->bFont);
  if (detail) {
    const char *tt = title_text(i);
    if (i->title[0]) draw_lines(v, tf, v->tSize, v->tLh, tt, &i->titleLines, v->titleY, titleCol);
    else {
      const char *ph = i->kind == K_FOTO ? "Pie de foto" : "Título";
      float pw = v->center ? (v->cw - text_width(tf, v->tSize, ph, (int)strlen(ph))) / 2 : 0;
      text_draw(tf, ph, (int)strlen(ph), v->padX + pw, v->titleY + (v->tLh - v->tSize) / 2, v->tSize, muted);
    }
    if (v->showBody) {
      if (v->rawBody) {
        if (i->body[0]) draw_lines(v, bf, v->bSize, v->bLh, i->body, &i->bodyLines, v->bodyY, bodyCol);
        else {
          const char *ph = "**negrita**, - [ ] tarea, [[idea]], #etiqueta";
          text_draw_clip(bf, ph, v->padX, v->bodyY + (v->bLh - v->bSize) / 2, v->bSize, v->cw, muted);
        }
      } else if (i->body[0]) {
        md_draw(&v->md, v->padX, v->bodyY, bodyCol, t->selected, 1, tagFilter, (Vector2){local.x - v->padX, local.y - v->bodyY});
      } else {
        const char *ph = "Escribe aquí…";
        float pw = v->center ? (v->cw - text_width(bf, v->bSize, ph, (int)strlen(ph))) / 2 : 0;
        text_draw(bf, ph, (int)strlen(ph), v->padX + pw, v->bodyY + (v->bLh - v->bSize) / 2, v->bSize, muted);
      }
    }
    if (edit == i) {
      if (editField == 0) draw_caret(v, tf, v->tSize, v->tLh, tt, &i->titleLines, v->titleY, titleCol);
      else draw_caret(v, bf, v->bSize, v->bLh, i->body, &i->bodyLines, v->bodyY, bodyCol);
    }
  } else {
    rrect((Rectangle){v->padX, v->titleY + 2, v->cw * 0.8f, v->titleH * 0.6f}, 3, fade(titleCol, 0.5f));
    if (v->showBody) rrect((Rectangle){v->padX, v->bodyY + 2, v->cw * 0.9f, v->bodyH * 0.7f}, 3, fade(bodyCol, 0.25f));
  }

  // ---- progreso de las tareas ----
  if (v->total && detail) {
    char txt[32];
    snprintf(txt, sizeof txt, "%d/%d", v->done, v->total);
    Font f = text_world(F_INTER_600);
    float tw = text_width(f, 11, txt, (int)strlen(txt));
    Rectangle bar = {v->padX, v->progY + 3, v->cw - tw - 7, 5};
    rrect(bar, 2.5f, fade(gray, 0.25f * a));
    bool complete = v->done == v->total;
    Rectangle fill = {bar.x, bar.y, bar.width * v->done / v->total, bar.height};
    if (fill.width > 0) rrect(fill, 2.5f, complete ? fade((Color){45, 157, 85, 255}, a) : fade(t->fg, 0.75f * a));
    text_draw(f, txt, (int)strlen(txt), bar.x + bar.width + 7, v->progY, 11, muted);
  }

  // ---- adjuntos ----
  for (int k = 0; k < i->natt; k++) {
    if (k == v->photoIdx) continue;
    Attachment *at = &i->att[k];
    load_thumb(i, at);
    Rectangle ar = v->attR[k];
    if (at->thumbState == 1) {
      rrect((Rectangle){ar.x, ar.y + 1, ar.width, ar.height}, 3, fade(BLACK, 0.2f * a));
      draw_cover(at, ar, a);
    } else if (at->thumbState == 0 && is_image(at->name)) {
      rrect(ar, 4, fade(t->fg, 0.08f * a));
    } else {
      rrect(ar, 6, fade(gray, 0.1f * a));
      rrect_lines(ar, 6, 1, fade(gray, 0.3f * a));
      if (detail) {
        file_chip(at->name, ar.x + 6, ar.y + 6.5f, t->fg, a);
        Font f = text_world(F_INTER_400);
        char sz[32];
        format_size(at->size, sz, sizeof sz);
        float sw = text_width(f, 11, sz, (int)strlen(sz));
        text_draw(f, sz, (int)strlen(sz), ar.x + ar.width - sw - 7, ar.y + 8, 11, muted);
        text_draw_clip(f, at->name, ar.x + 40, ar.y + 7.5f, 12, ar.width - 40 - sw - 14, bodyCol);
      }
    }
    if (hover == i && CheckCollisionPointRec(local, inflate(ar, 6))) {
      Vector2 xc = {ar.x + ar.width, ar.y};
      DrawCircleV(xc, 9, fade(BLACK, 0.65f));
      text_draw(text_world(F_INTER_600), "×", 2, xc.x - 4, xc.y - 8, 14, WHITE);
    }
  }

  // ---- enlace a otro tablero ----
  if (i->board[0]) {
    Rectangle br = v->boardR;
    const char *name = app_board_name(i->board);
    bool over = hover == i && CheckCollisionPointRec(local, br);
    rrect(br, 8, fade(gray, (over && name ? 0.2f : 0.1f) * a));
    dashed_rrect(br, 8, 1.5f, 5, 3.5f, fade(t->fg, (name ? 0.6f : 0.3f) * a));
    if (detail) {
      icon_draw(IC_OPEN, (Vector2){br.x + 15, br.y + br.height / 2}, 13, name ? bodyCol : muted);
      text_draw_clip(text_world(name ? F_INTER_600 : F_INTER_400), name ? name : "tablero borrado", br.x + 28, br.y + 7.5f, 12,
                     br.width - 36, name ? bodyCol : muted);
    }
  }

  // ---- herramientas (al pasar el ratón o con la tarjeta seleccionada) ----
  if (tools) {
    for (int k = 0; k < COLOR_COUNT; k++) {
      Vector2 sc = swatch_center(i, k);
      float rr = i->kind == K_MINI ? 0.8f : 1;
      if (i->color == k) DrawCircleV(sc, 9 * rr, t->fg);
      DrawCircleV(sc, 7.5f * rr, fade(BLACK, 0.25f));
      DrawCircleV(sc, 6.2f * rr, t->colors[k]);
    }
    for (int s = 0; s < tool_count(i); s++) {
      Rectangle tr = tool_rect(i, s);
      bool over = CheckCollisionPointRec(local, tr);
      if (over) rrect(tr, 6, fade(t->fg, 0.12f));
      Color ic = over ? t->fg : t->muted;
      Vector2 cc = {tr.x + 11, tr.y + 11};
      ToolBtn kb = tool_kind(i, s);
      icon_draw(kb == TB_CLIP ? IC_CLIP : kb == TB_BOARD ? IC_OPEN : IC_REFRESH, cc, 14, ic);
    }
    // asa para cambiar el ancho
    DrawLineEx((Vector2){W, h - 7}, (Vector2){W, h}, 2, fade(t->fg, 0.55f));
    DrawLineEx((Vector2){W - 7, h}, (Vector2){W, h}, 2, fade(t->fg, 0.55f));
  }

  // ---- chincheta ----
  float pr = t->pinSize;
  Color pc = t->pinUseCard ? col : t->pin;
  Vector2 pp = {W / 2, PIN_Y};
  if (t->pinShadow) DrawCircleV((Vector2){pp.x + 2, pp.y + 3}, pr + 0.5f, fade(BLACK, 0.4f * a));
  if (t->pinUseCard) {
    DrawCircleV(pp, pr + 5, fade(col, 0.15f * a));
    DrawCircleV(pp, pr + 2.5f, fade(col, 0.3f * a));
  }
  if (t->pinRing) DrawCircleV(pp, pr + 3, fade(WHITE, a));
  bool pinHover = hover == i && Vector2Distance(local, pp) < 12;
  DrawCircleV(pp, pinHover ? pr * 1.3f : pr, fade(pc, a));
  DrawCircleV((Vector2){pp.x - pr * 0.3f, pp.y - pr * 0.3f}, pr * 0.42f, fade(t->pinHi, 0.75f * a));

  // ---- Sello / Badge de estado ----
  if (i->badge != BADGE_NONE && detail) {
    const char *labels[] = {"", "PRIO", "BLOQ", "OK", "IDEA", "TOP"};
    Color bcols[] = {
      BLANK,
      (Color){239, 68, 68, 255},
      (Color){245, 158, 11, 255},
      (Color){16, 185, 129, 255},
      (Color){6, 182, 212, 255},
      (Color){234, 179, 8, 255}
    };
    const char *lbl = labels[i->badge % BADGE_COUNT];
    Font bf = text_world(F_INTER_600);
    float bw = text_width(bf, 9.5f, lbl, (int)strlen(lbl)) + 14;
    Rectangle badgeR = {W - bw - 8, 7, bw, 17};
    rrect(badgeR, 4, fade(bcols[i->badge % BADGE_COUNT], 0.9f * a));
    text_draw(bf, lbl, (int)strlen(lbl), badgeR.x + 7, badgeR.y + 4, 9.5f, WHITE);
  }

  rlPopMatrix();
}

// ---------------------------------------------------------------------------
// Dibujo general
// ---------------------------------------------------------------------------

static void draw_background(void) {
  Texture2D bg = theme_background(g_board.theme);
  float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
  Rectangle src = {cam.target.x, cam.target.y, sw / cam.zoom, sh / cam.zoom};
  DrawTexturePro(bg, src, (Rectangle){0, 0, sw, sh}, (Vector2){0, 0}, 0, WHITE);
}

static void draw_vignette(void) {
  const Theme *t = T();
  if (t->vignette.a == 0) return;
  float s = t->vignetteSize, w = (float)GetScreenWidth(), h = (float)GetScreenHeight();
  Color v = t->vignette, z = fade(v, 0);
  DrawRectangleGradientV(0, 0, (int)w, (int)s, v, z);
  DrawRectangleGradientV(0, (int)(h - s), (int)w, (int)s, z, v);
  DrawRectangleGradientH(0, 0, (int)s, (int)h, v, z);
  DrawRectangleGradientH((int)(w - s), 0, (int)s, (int)h, z, v);
}

static Rectangle band_rect(void) {
  Vector2 b = GetScreenToWorld2D(GetMousePosition(), cam);
  return (Rectangle){fminf(pressWorld.x, b.x), fminf(pressWorld.y, b.y), fabsf(b.x - pressWorld.x), fabsf(b.y - pressWorld.y)};
}

void view_draw(void) {
  thumbsThisFrame = 0;
  mark_focus();
  draw_background();
  BeginMode2D(cam);
  Rectangle vis = inflate(view_visible_world(), 60);
  for (int k = 0; k < g_board.ng; k++)
    if (CheckCollisionRecs(vis, zone_rect(g_board.groups[k]))) draw_zone(g_board.groups[k]);
  // Trazos libres a mano alzada
  for (int s = 0; s < g_board.nstrokes; s++) {
    Stroke *st = &g_board.strokes[s];
    for (int p = 0; p < st->npts - 1; p++) {
      DrawLineEx(st->pts[p], st->pts[p + 1], st->width, st->color);
      DrawCircleV(st->pts[p], st->width / 2.0f, st->color);
    }
    if (st->npts > 0) DrawCircleV(st->pts[st->npts - 1], st->width / 2.0f, st->color);
  }
  draw_links();
  for (int k = 0; k < g_board.n; k++) {
    Idea *i = g_board.ideas[k];
    layout(i);
    if (CheckCollisionRecs(vis, (Rectangle){i->x - 10, i->y - 10, cw_of(i) + 20, i->h + 20})) draw_card(i);
  }
  draw_link_labels();
  // Guías de alineación magnética
  if (snapVActive) {
    Rectangle vw = view_visible_world();
    DrawLineEx((Vector2){snapVX, vw.y - 200}, (Vector2){snapVX, vw.y + vw.height + 200}, 1.5f / cam.zoom, T()->uiAccent);
  }
  if (snapHActive) {
    Rectangle vw = view_visible_world();
    DrawLineEx((Vector2){vw.x - 200, snapHY}, (Vector2){vw.x + vw.width + 200, snapHY}, 1.5f / cam.zoom, T()->uiAccent);
  }
  if (mode == M_BAND) {
    Rectangle b = band_rect();
    DrawRectangleRec(b, fade(T()->selected, 0.12f));
    DrawRectangleLinesEx(b, 1 / cam.zoom, fade(T()->selected, 0.8f));
  }
  EndMode2D();
  draw_vignette();
}

// ---------------------------------------------------------------------------
// Acciones
// ---------------------------------------------------------------------------

bool view_content_bounds(Rectangle *out) {
  if (!g_board.n && !g_board.ng && !g_board.nstrokes) return false;
  float x0 = INFINITY, y0 = INFINITY, x1 = -INFINITY, y1 = -INFINITY;
  for (int k = 0; k < g_board.n; k++) {
    Idea *i = g_board.ideas[k];
    layout(i);
    x0 = fminf(x0, i->x);
    y0 = fminf(y0, i->y);
    x1 = fmaxf(x1, i->x + cw_of(i));
    y1 = fmaxf(y1, i->y + i->h);
  }
  for (int k = 0; k < g_board.ng; k++) {
    Group *g = g_board.groups[k];
    x0 = fminf(x0, g->x);
    y0 = fminf(y0, g->y);
    x1 = fmaxf(x1, g->x + g->w);
    y1 = fmaxf(y1, g->y + g->h);
  }
  for (int s = 0; s < g_board.nstrokes; s++) {
    Stroke *st = &g_board.strokes[s];
    for (int p = 0; p < st->npts; p++) {
      x0 = fminf(x0, st->pts[p].x);
      y0 = fminf(y0, st->pts[p].y);
      x1 = fmaxf(x1, st->pts[p].x);
      y1 = fmaxf(y1, st->pts[p].y);
    }
  }
  *out = (Rectangle){x0, y0, x1 - x0, y1 - y0};
  return true;
}

void view_fit(void) {
  Rectangle b;
  if (!view_content_bounds(&b)) {
    cam.zoom = 1;
    view_center_on((Vector2){0, 0});
    return;
  }
  float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
  cam.zoom = Clamp(fminf(sw / (b.width * 1.3f), sh / (b.height * 1.3f)), MIN_ZOOM, 1);
  view_center_on((Vector2){b.x + b.width / 2, b.y + b.height / 2});
}

static void start_edit(Idea *i, int field, int at);

Idea *view_add_idea_at_screen(Vector2 s, const char *title) {
  Vector2 w = GetScreenToWorld2D(s, cam);
  Idea *i = idea_new(w.x - KIND_W[K_NOTA] / 2, w.y - 30, title, "", -1);
  board_add(&g_board, i);
  sel_only(i);
  app_changed();
  return i;
}

Idea *view_add_kind(CardKind k, const char *title, const char *body) {
  Vector2 w = GetScreenToWorld2D((Vector2){GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f}, cam);
  Idea *i = idea_new(w.x - KIND_W[k] / 2, w.y - 60, title, body, -1);
  i->kind = k;
  board_add(&g_board, i);
  sel_only(i);
  app_changed();
  return i;
}

void view_add_zone(void) {
  Vector2 w = GetScreenToWorld2D((Vector2){GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f}, cam);
  Group *g = group_new(w.x - 280, w.y - 190, 560, 380, "Zona", -1);
  board_add_group(&g_board, g);
  sel_none();
  selGroup = g;
  app_changed();
}

void view_go_to(Idea *i) {
  if (!i) return;
  layout(i);
  sel_only(i);
  board_bring_front(&g_board, i);
  view_center_on(card_center(i));
}

bool view_editing(void) { return edit != NULL; }

static void finish_edit(void) {
  Idea *i = edit;
  if (!i) return;
  int field = editField;
  edit = NULL;
  idea_touch(i);
  // los [[enlaces]] se convierten en hilos (y en ideas nuevas si no existen) al dejar de escribir
  if (field == 1 && board_resolve_wiki(&g_board, i)) app_changed();
}

void view_stop_editing(void) { finish_edit(); }

static void start_edit(Idea *i, int field, int at) {
  if (edit && edit != i) finish_edit();
  if (edit == i && editField == 1 && field != 1) finish_edit();
  edit = i;
  editField = field;
  caret = at;
  anchor = at;
  caretTime = GetTime();
  idea_touch(i);
}

void view_delete_selected(void) {
  if (nsel) {
    int n = nsel;
    Idea **copy = malloc(sizeof(Idea *) * (size_t)n);
    memcpy(copy, selv, sizeof(Idea *) * (size_t)n);
    for (int k = 0; k < n; k++) board_remove(&g_board, copy[k]); // idea_free llama a view_forget
    free(copy);
  } else if (selGroup) {
    board_remove_group(&g_board, selGroup); // las tarjetas de dentro se quedan
    selGroup = NULL;
  } else if (selLink >= 0) {
    board_unlink(&g_board, selLink);
  } else return;
  sel_none();
  app_changed();
}

void view_color_selection(int color) {
  for (int k = 0; k < nsel; k++) selv[k]->color = color;
  if (selGroup) selGroup->color = color;
  app_changed();
}

/** Lo seleccionado para copiar: las tarjetas, o la zona con sus tarjetas */
static char *selection_clip(void) {
  if (selGroup) {
    Idea **members = malloc(sizeof(Idea *) * (size_t)(g_board.n ? g_board.n : 1));
    int m = 0;
    for (int k = 0; k < g_board.n; k++)
      if (group_contains(selGroup, g_board.ideas[k])) members[m++] = g_board.ideas[k];
    char *clip = clip_make(&g_board, members, m, &selGroup, 1);
    free(members);
    return clip;
  }
  return clip_make(&g_board, selv, nsel, NULL, 0);
}

static void select_pasted(Idea **ideas, int n, Group **groups, int ng) {
  sel_none();
  for (int k = 0; k < n; k++) sel_add(ideas[k]);
  if (!n && ng) selGroup = groups[0];
}

/** Copia propia por si el portapapeles del sistema no está disponible */
static char *localClip;

void view_copy(bool cut) {
  char *clip = selection_clip();
  if (!clip) return;
  SetClipboardText(clip);
  free(localClip);
  localClip = clip;
  if (cut) {
    if (selGroup) {
      // cortar una zona: se va con sus tarjetas
      for (int k = g_board.n - 1; k >= 0; k--)
        if (group_contains(selGroup, g_board.ideas[k])) board_remove(&g_board, g_board.ideas[k]);
      board_remove_group(&g_board, selGroup);
      sel_none();
      app_changed();
    } else view_delete_selected();
    snprintf(g_status, sizeof g_status, "Cortado");
  } else snprintf(g_status, sizeof g_status, "Copiado");
}

void view_duplicate(void) {
  char *clip = selection_clip();
  if (!clip) return;
  Idea **ideas;
  Group **groups;
  int ng = 0;
  int n = clip_paste(&g_board, clip, NULL, &ideas, &groups, &ng);
  free(clip);
  if (n >= 0) {
    select_pasted(ideas, n, groups, ng);
    free(ideas);
    free(groups);
    app_changed();
  }
}

static void duplicate_in_place(void) {
  char *clip = selection_clip();
  if (!clip) return;
  Idea **ideas;
  Group **groups;
  int ng = 0;
  float minX = INFINITY, minY = INFINITY;
  for (int k = 0; k < nsel; k++) {
    minX = fminf(minX, selv[k]->x);
    minY = fminf(minY, selv[k]->y);
  }
  float at[2] = {minX, minY};
  int n = clip_paste(&g_board, clip, at, &ideas, &groups, &ng);
  free(clip);
  if (n >= 0) {
    select_pasted(ideas, n, groups, ng);
    free(ideas);
    free(groups);
    app_changed();
  }
}

/** Texto pegado → idea: la primera línea es el título y el resto el texto */
static Idea *idea_from_text(const char *text, Vector2 at) {
  char *s = dupstr(text);
  // sin \r ni espacios a los lados
  int w = 0;
  for (int k = 0; s[k]; k++)
    if (s[k] != '\r') s[w++] = s[k];
  s[w] = 0;
  char *a = s;
  while (*a == ' ' || *a == '\n' || *a == '\t') a++;
  int n = (int)strlen(a);
  while (n && (a[n - 1] == ' ' || a[n - 1] == '\n' || a[n - 1] == '\t')) a[--n] = 0;
  char *nl = strchr(a, '\n');
  Idea *i;
  if (!nl && n > 80) i = idea_new(at.x, at.y, "", a, -1);
  else {
    char *body = nl ? nl + 1 : (char *)"";
    if (nl) *nl = 0;
    char title[512];
    snprintf(title, sizeof title, "%s", a);
    // como mucho 120 caracteres (sin romper una letra)
    int cut = 0, chars = 0;
    while (title[cut] && chars < 120) {
      cut = utf8_next(title, cut);
      chars++;
    }
    title[cut] = 0;
    while (*body == ' ' || *body == '\n') body++;
    i = idea_new(at.x, at.y, title, body, -1);
  }
  free(s);
  board_add(&g_board, i);
  return i;
}

void view_paste(void) {
  Vector2 at = view_drop_point();
  const char *clip = GetClipboardText();
  if ((!clip || !*clip) && localClip) clip = localClip;
  if (clip && *clip) {
    float pos[2] = {at.x, at.y};
    Idea **ideas;
    Group **groups;
    int ng = 0;
    int n = clip_paste(&g_board, clip, pos, &ideas, &groups, &ng);
    if (n >= 0) {
      select_pasted(ideas, n, groups, ng);
      free(ideas);
      free(groups);
      app_changed();
      snprintf(g_status, sizeof g_status, "Pegado");
      return;
    }
    if (is_url(clip)) {
      char url[2048];
      const char *s = clip;
      while (*s == ' ' || *s == '\n' || *s == '\t') s++;
      snprintf(url, sizeof url, "%s", s);
      size_t len = strlen(url);
      while (len && strchr(" \n\r\t", url[len - 1])) url[--len] = 0;
      // el nombre del sitio, para empezar
      const char *h = strstr(url, "://") + 3;
      if (!strncmp(h, "www.", 4)) h += 4;
      char site[256];
      snprintf(site, sizeof site, "%.*s", (int)strcspn(h, "/?#:"), h);
      Idea *i = idea_new(at.x - KIND_W[K_WEB] / 2, at.y - 40, site, "", -1);
      i->kind = K_WEB;
      idea_set_web(i, url, site);
      board_add(&g_board, i);
      sel_only(i);
      app_changed();
      app_fetch_web(i);
      return;
    }
    bool blank = true;
    for (const char *p = clip; *p && blank; p++) blank = strchr(" \n\r\t", *p) != NULL;
    if (!blank) {
      Idea *i = idea_from_text(clip, (Vector2){at.x - KIND_W[K_NOTA] / 2, at.y - 30});
      sel_only(i);
      app_changed();
      return;
    }
  }
  if (app_paste_image((Vector2){at.x - KIND_W[K_FOTO] / 2, at.y - 40})) return;
  snprintf(g_status, sizeof g_status, "No hay nada que pegar");
}

void view_group_selection(void) {
  if (!nsel) return;
  float x0 = INFINITY, y0 = INFINITY, x1 = -INFINITY, y1 = -INFINITY;
  for (int k = 0; k < nsel; k++) {
    Idea *i = selv[k];
    layout(i);
    x0 = fminf(x0, i->x);
    y0 = fminf(y0, i->y);
    x1 = fmaxf(x1, i->x + cw_of(i));
    y1 = fmaxf(y1, i->y + i->h);
  }
  const float pad = 36;
  Group *g = group_new(x0 - pad, y0 - pad - 34, x1 - x0 + 2 * pad, y1 - y0 + 2 * pad + 34, "Zona", -1);
  board_add_group(&g_board, g);
  sel_none();
  selGroup = g;
  app_changed();
}

void view_group_auto_layout(Group *g) {
  if (!g) return;
  int count = 0;
  for (int k = 0; k < g_board.n; k++) {
    if (group_contains(g, g_board.ideas[k])) count++;
  }
  if (!count) return;

  Idea **cards = malloc(sizeof(Idea *) * (size_t)count);
  if (!cards) return;
  int idx = 0;
  for (int k = 0; k < g_board.n; k++) {
    if (group_contains(g, g_board.ideas[k])) cards[idx++] = g_board.ideas[k];
  }

  float padX = 20.0f, padTop = 38.0f, padBottom = 20.0f, gap = 16.0f;
  float availW = g->w - padX * 2;
  // la columna mide lo que la tarjeta más ancha: así ninguna pisa a la de al lado
  float cardW = 0;
  for (int k = 0; k < count; k++) cardW = fmaxf(cardW, cw_of(cards[k]));
  int cols = (int)((availW + gap) / (cardW + gap));
  if (cols < 1) cols = 1;

  float *colX = malloc(sizeof(float) * (size_t)cols);
  float *colY = malloc(sizeof(float) * (size_t)cols);
  if (!colX || !colY) {
    free(colX);
    free(colY);
    free(cards);
    return;
  }
  float colWidth = cardW;
  for (int c = 0; c < cols; c++) {
    colX[c] = g->x + padX + c * (colWidth + gap);
    colY[c] = g->y + padTop;
  }

  float maxBottom = g->y + padTop;
  for (int k = 0; k < count; k++) {
    int bestCol = 0;
    for (int c = 1; c < cols; c++) {
      if (colY[c] < colY[bestCol]) bestCol = c;
    }
    cards[k]->x = colX[bestCol];
    cards[k]->y = colY[bestCol];
    layout(cards[k]);
    colY[bestCol] += cards[k]->h + gap;
    if (colY[bestCol] > maxBottom) maxBottom = colY[bestCol];
  }

  // la zona se ajusta a lo que ocupan las tarjetas (crece o encoge); el ancho nunca baja del de una columna
  g->h = (maxBottom - gap - g->y) + padBottom;
  g->w = fmaxf(g->w, cardW + padX * 2);

  free(colX);
  free(colY);
  free(cards);
  app_changed();
}

static bool double_click(void *target) {
  double now = GetTime();
  Vector2 m = GetMousePosition();
  bool dbl = now - lastClickTime < DOUBLE_CLICK && lastClickTarget == target && Vector2Distance(m, lastClickPos) < 8;
  lastClickTime = dbl ? 0 : now;
  lastClickTarget = target;
  lastClickPos = m;
  return dbl;
}

// ---------------------------------------------------------------------------
// Entrada
// ---------------------------------------------------------------------------

/** Empieza a mover lo seleccionado */
static void begin_drag(void) {
  ndrag = nsel;
  size_t count = (size_t)(ndrag > 0 ? ndrag : 1);
  dragSet = realloc(dragSet, sizeof(Idea *) * count);
  dragStart = realloc(dragStart, sizeof(Vector2) * count);
  for (int k = 0; k < ndrag; k++) {
    dragSet[k] = selv[k];
    dragStart[k] = (Vector2){selv[k]->x, selv[k]->y};
  }
}

static bool press_card_parts(Idea *i, Vector2 l) {
  CardView *v = i->cv;
  // colores y botones
  if (hover == i || is_sel(i)) {
    for (int k = 0; k < COLOR_COUNT; k++) {
      if (Vector2Distance(l, swatch_center(i, k)) < 8.5f) {
        i->color = k;
        app_changed();
        return true;
      }
    }
    for (int s = 0; s < tool_count(i); s++) {
      if (!CheckCollisionPointRec(l, tool_rect(i, s))) continue;
      ToolBtn kb = tool_kind(i, s);
      if (kb == TB_CLIP) app_attach_pick(i);
      else if (kb == TB_BOARD) ui_open_link_menu(i, GetMousePosition());
      else app_fetch_web(i);
      return true;
    }
  }
  // foto: abrirla, o elegir una si no hay
  if (i->kind == K_FOTO && CheckCollisionPointRec(l, v->photo)) {
    if (v->photoIdx >= 0) {
      if (double_click(&i->att[v->photoIdx])) app_open_attachment(&i->att[v->photoIdx]);
      return false; // un clic normal también sirve para arrastrar la foto
    }
    app_attach_pick(i);
    return true;
  }
  if (v->web && CheckCollisionPointRec(l, v->webBox)) {
    app_open_url(i->webUrl);
    return true;
  }
  if (i->board[0] && CheckCollisionPointRec(l, v->boardR)) {
    if (app_board_name(i->board)) app_open_board(i->board, true);
    return true;
  }
  // adjuntos: quitar (×) o abrir
  for (int k = 0; k < i->natt; k++) {
    if (k == v->photoIdx) continue;
    Rectangle ar = v->attR[k];
    if (Vector2Distance(l, (Vector2){ar.x + ar.width, ar.y}) < 10) {
      unload_thumb(&i->att[k]);
      idea_remove_attachment(i, k);
      app_changed();
      return true;
    }
    if (CheckCollisionPointRec(l, ar)) {
      app_open_attachment(&i->att[k]);
      return true;
    }
  }
  // dentro del texto: tareas, etiquetas, enlaces
  if (v->showBody && !v->rawBody && i->body[0]) {
    MdHit hit = md_hit(&v->md, (Vector2){l.x - v->padX, l.y - v->bodyY});
    switch (hit.kind) {
    case HIT_TASK: {
      char *nb = task_toggle(i->body, hit.task);
      idea_set_body(i, nb);
      free(nb);
      app_changed();
      return true;
    }
    case HIT_TAG:
      view_set_tag(tagFilter[0] && strcmp(tagFilter, hit.text) == 0 ? NULL : hit.text);
      return true;
    case HIT_WIKI:
      for (int k = 0; k < g_board.n; k++)
        if (g_board.ideas[k] != i && same_title(g_board.ideas[k]->title, hit.text)) {
          view_go_to(g_board.ideas[k]);
          return true;
        }
      return true;
    case HIT_URL:
      app_open_url(hit.text);
      return true;
    default:
      break;
    }
  }
  return false;
}

static void press_card(Idea *i, Vector2 w) {
  const Theme *t = T();
  layout(i);
  CardView *v = i->cv;
  Vector2 l = to_local(i, w);
  // chincheta: empezar a unir
  if (Vector2Distance(l, (Vector2){v->w / 2, PIN_Y}) < 12) {
    finish_edit();
    mode = M_CONNECT;
    modeCard = i;
    return;
  }
  // Ctrl+clic: añadir o quitar de la selección
  if (ctrl_down()) {
    finish_edit();
    selGroup = NULL;
    selLink = -1;
    if (is_sel(i)) sel_remove(i);
    else sel_add(i);
    return;
  }
  // asa del ancho
  if ((hover == i || is_sel(i)) && CheckCollisionPointRec(l, resize_rect(i))) {
    finish_edit();
    sel_only(i);
    mode = M_RESIZE;
    modeCard = i;
    pressWorld = w;
    resizeStartW = v->w;
    return;
  }
  board_bring_front(&g_board, i);
  if (edit && edit != i) finish_edit();
  pressWasSelected = is_sel(i);
  if (!pressWasSelected) {
    if (shift_down()) sel_add(i);
    else sel_only(i);
  }
  selGroup = NULL;
  selLink = -1;

  if (press_card_parts(i, l)) return;

  // texto: al soltar sin mover, se edita donde se hizo clic
  pressField = -1;
  if (l.y >= v->titleY && l.y < v->titleY + v->titleH) pressField = 0;
  else if (v->showBody && l.y >= v->bodyY - 3 && l.y < v->bodyY + v->bodyH) pressField = 1;
  if (pressField >= 0) pressCaret = caret_at_local(i, pressField, l);
  // clic dentro del texto que se está editando: mueve el cursor (Shift amplía la selección)
  // y arrastrar selecciona, en vez de mover la tarjeta
  if (edit == i && pressField == editField) {
    caret = pressCaret;
    if (!shift_down()) anchor = caret;
    caretTime = GetTime();
    mode = M_TEXTSEL;
    modeCard = i;
    return;
  }
  (void)t;
  if (double_click(i) && pressField < 0) {
    sel_only(i);
    start_edit(i, 0, (int)strlen(i->title));
    return;
  }
  mode = M_PRESS;
  modeCard = i;
  pressScreen = GetMousePosition();
  pressWorld = w;
}

static void press_background(Vector2 w) {
  finish_edit();
  Vector2 m = GetMousePosition();
  // Shift+arrastrar: rectángulo de selección
  if (shift_down()) {
    mode = M_BAND;
    pressWorld = w;
    if (!ctrl_down()) sel_none();
    return;
  }
  if (double_click(NULL)) {
    view_add_idea_at_screen(m, NULL);
    return;
  }
  if (selLink >= 0 && selLink < g_board.nl) {
    Link *k = &g_board.links[selLink];
    Vector2 a, c, b;
    link_points(k, &a, &c, &b);
    if (Vector2Distance(w, c) < 14.0f / cam.zoom) {
      if (double_click(k)) {
        k->cx = k->cy = 0;
        app_changed();
        return;
      }
      mode = M_WAYPOINT;
      return;
    }
  }
  int l = link_near(w);
  if (l >= 0) {
    sel_none();
    selLink = l;
    Link *k = &g_board.links[selLink];
    Vector2 a, c, b;
    link_points(k, &a, &c, &b);
    if (Vector2Distance(w, c) < 14.0f / cam.zoom) {
      mode = M_WAYPOINT;
    }
    return;
  }
  Group *g = zone_at(w, true);
  if (g) {
    sel_none();
    selGroup = g;
    {
      for (int k = 0; k < COLOR_COUNT; k++)
        if (Vector2Distance(w, zone_swatch(g, k)) < 9) {
          g->color = k;
          app_changed();
          return;
        }
    }
    if (CheckCollisionPointRec(w, zone_resize(g))) {
      mode = M_ZRESIZE;
      modeGroup = g;
      pressWorld = w;
      groupSize = (Vector2){g->w, g->h};
      return;
    }
    if (double_click(g)) {
      ui_edit_zone_title();
      return;
    }
    // mover la zona con todo lo que tiene dentro
    mode = M_ZDRAG;
    modeGroup = g;
    pressWorld = w;
    groupStart = (Vector2){g->x, g->y};
    ndrag = 0;
    dragSet = realloc(dragSet, sizeof(Idea *) * (size_t)(g_board.n ? g_board.n : 1));
    dragStart = realloc(dragStart, sizeof(Vector2) * (size_t)(g_board.n ? g_board.n : 1));
    for (int k = 0; k < g_board.n; k++) {
      Idea *i = g_board.ideas[k];
      if (!group_contains(g, i)) continue;
      dragSet[ndrag] = i;
      dragStart[ndrag++] = (Vector2){i->x, i->y};
    }
    return;
  }
  sel_none();
  mode = M_PAN;
  panMouse = m;
  panTarget = cam.target;
}

static bool pressed(int key) { return IsKeyPressed(key) || IsKeyPressedRepeat(key); }

static void edit_keys(void) {
  Idea *i = edit;
  layout(i);
  CardView *v = i->cv;
  char **field = editField == 0 ? &i->title : &i->body;
  Font f = text_world(editField == 0 ? v->tFont : v->bFont);
  float size = editField == 0 ? v->tSize : v->bSize;
  const Lines *ls = editField == 0 ? &i->titleLines : &i->bodyLines;
  const char *shown = editField == 0 ? title_text(i) : i->body;
  int before = caret;

  if (IsKeyPressed(KEY_ESCAPE)) {
    finish_edit();
    return;
  }
  if (IsKeyPressed(KEY_TAB)) {
    if (editField == 1) start_edit(i, 0, (int)strlen(i->title));
    else start_edit(i, 1, (int)strlen(i->body));
    return;
  }
  if (pressed(KEY_ENTER) || pressed(KEY_KP_ENTER)) {
    if (editField == 0) start_edit(i, 1, (int)strlen(i->body)); // Enter en el título pasa al texto
    else {
      char *s = *field;
      size_t n = strlen(s);
      s = realloc(s, n + 2);
      memmove(s + caret + 1, s + caret, n - (size_t)caret + 1);
      s[caret++] = '\n';
      *field = s;
      idea_touch(i);
      app_changed();
    }
    caretTime = GetTime();
    return;
  }
  int line;
  float x;
  text_caret_pos(f, size, shown, ls, caret, &line, &x);
  float off = line_off(v, f, size, shown, ls, line);
  if (pressed(KEY_UP)) {
    if (line > 0) text_move_caret(&caret, &anchor, text_caret_at(f, size, shown, ls, line - 1, x + off - line_off(v, f, size, shown, ls, line - 1)));
    else if (editField == 1) {
      start_edit(i, 0, (int)strlen(i->title));
      return;
    }
  } else if (pressed(KEY_DOWN)) {
    if (line < ls->n - 1) text_move_caret(&caret, &anchor, text_caret_at(f, size, shown, ls, line + 1, x + off - line_off(v, f, size, shown, ls, line + 1)));
    else if (editField == 0) {
      start_edit(i, 1, 0);
      return;
    }
  } else if (pressed(KEY_HOME) && ls->n) text_move_caret(&caret, &anchor, ls->start[line]);
  else if (pressed(KEY_END) && ls->n) text_move_caret(&caret, &anchor, ls->start[line] + ls->len[line]);

  if (text_edit_keys(field, &caret, &anchor, editField == 1)) {
    idea_touch(i);
    app_changed();
  }
  if (caret != before) caretTime = GetTime();
}

/** Posición del cursor en el campo (0 título, 1 texto) bajo el punto local `l` de la tarjeta.
 *  Si el punto queda por encima o por debajo del campo, se usa la primera o la última línea. */
static int caret_at_local(Idea *i, int field, Vector2 l) {
  CardView *v = i->cv;
  if (field == 1 && !v->rawBody) return (int)strlen(i->body); // con formato: al final
  Font f = text_world(field == 0 ? v->tFont : v->bFont);
  float size = field == 0 ? v->tSize : v->bSize, lh = field == 0 ? v->tLh : v->bLh, y0 = field == 0 ? v->titleY : v->bodyY;
  const char *shown = field == 0 ? title_text(i) : i->body;
  const Lines *ls = field == 0 ? &i->titleLines : &i->bodyLines;
  if (ls->n == 0) return 0;
  int line = (int)floorf((l.y - y0) / lh);
  if (line < 0) return 0;
  if (line >= ls->n) return (int)strlen(shown);
  return text_caret_at(f, size, shown, ls, line, l.x - v->padX - line_off(v, f, size, shown, ls, line));
}

static bool body_hit(Idea *i, Vector2 l) {
  CardView *v = i->cv;
  if (!v->showBody || v->rawBody || !i->body[0]) return false;
  return md_hit(&v->md, (Vector2){l.x - v->padX, l.y - v->bodyY}).kind != HIT_NONE;
}

static void update_hover(Vector2 w, bool mouseFree) {
  hover = NULL;
  hoverGroup = NULL;
  hoverLink = -1;
  wantCursor = MOUSE_CURSOR_DEFAULT;
  if (!mouseFree) return;
  if (mode == M_DRAG || mode == M_ZDRAG) {
    wantCursor = MOUSE_CURSOR_RESIZE_ALL;
    hover = mode == M_DRAG ? modeCard : NULL;
    return;
  }
  if (mode == M_RESIZE) {
    wantCursor = MOUSE_CURSOR_RESIZE_EW;
    hover = modeCard;
    return;
  }
  if (mode == M_ZRESIZE) {
    wantCursor = MOUSE_CURSOR_RESIZE_NWSE;
    return;
  }
  hover = card_at(w);
  if (hover) {
    Vector2 l = to_local(hover, w);
    CardView *v = hover->cv;
    if (Vector2Distance(l, (Vector2){v->w / 2, PIN_Y}) < 12) wantCursor = MOUSE_CURSOR_CROSSHAIR;
    else if (CheckCollisionPointRec(l, resize_rect(hover))) wantCursor = MOUSE_CURSOR_RESIZE_EW;
    else if (body_hit(hover, l)) wantCursor = MOUSE_CURSOR_POINTING_HAND;
    else if (l.y >= v->titleY && l.y < v->titleY + v->titleH) wantCursor = MOUSE_CURSOR_IBEAM;
    else if (v->showBody && l.y >= v->bodyY && l.y < v->bodyY + v->bodyH) wantCursor = MOUSE_CURSOR_IBEAM;
    return;
  }
  if (drawMode) wantCursor = MOUSE_CURSOR_CROSSHAIR;
  hoverLink = link_near(w);
  if (hoverLink >= 0) {
    wantCursor = MOUSE_CURSOR_POINTING_HAND;
    return;
  }
  Group *g = zone_at(w, false);
  if (g) {
    hoverGroup = g;
    if (CheckCollisionPointRec(w, zone_resize(g))) wantCursor = MOUSE_CURSOR_RESIZE_NWSE;
    else if (CheckCollisionPointRec(w, zone_bar(g))) wantCursor = MOUSE_CURSOR_RESIZE_ALL;
  }
}

void view_update(bool mouseFree, bool keyboardFree) {
  Vector2 m = GetMousePosition();
  Vector2 w = GetScreenToWorld2D(m, cam);
  update_hover(w, mouseFree);

  // ---- ratón ----
  if (mouseFree) {
    float wheel = GetMouseWheelMove();
    if (wheel != 0) view_zoom_at(powf(1.15f, wheel), m);
    if (drawMode) {
      if (drawEraser || IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
          view_delete_stroke_near(w, 14.0f / cam.zoom);
        }
      } else if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        mode = M_DRAW;
        Stroke s;
        memset(&s, 0, sizeof s);
        s.color = drawColorIdx >= 0 ? T()->colors[drawColorIdx % COLOR_COUNT] : T()->uiAccent;
        s.width = drawWidth;
        stroke_add_pt(&s, w);
        board_add_stroke(&g_board, &s);
      }
    } else {
      if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (hover) press_card(hover, w);
        else press_background(w);
      }
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
      mode = M_PAN;
      panMouse = m;
      panTarget = cam.target;
    }
  }

  switch (mode) {
  case M_TEXTSEL: // arrastrar dentro del texto que se edita: seleccionar
    if (!edit || edit != modeCard || !IsMouseButtonDown(MOUSE_BUTTON_LEFT)) mode = M_NONE;
    else {
      int at = caret_at_local(edit, editField, to_local(edit, w));
      if (at != caret) caretTime = GetTime();
      caret = at;
    }
    break;
  case M_PAN:
    cam.target = Vector2Subtract(panTarget, Vector2Scale(Vector2Subtract(m, panMouse), 1 / cam.zoom));
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !IsMouseButtonDown(MOUSE_BUTTON_MIDDLE) && !IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) mode = M_NONE;
    break;
  case M_DRAW:
    if (g_board.nstrokes > 0) {
      Stroke *curr = &g_board.strokes[g_board.nstrokes - 1];
      if (shift_down()) {
        if (curr->npts > 1) curr->npts = 1;
        Vector2 end = w;
        Vector2 start = curr->pts[0];
        if (fabsf(end.x - start.x) < 8.0f / cam.zoom) end.x = start.x;
        else if (fabsf(end.y - start.y) < 8.0f / cam.zoom) end.y = start.y;
        stroke_add_pt(curr, end);
      } else {
        if (curr->npts > 0 && Vector2Distance(curr->pts[curr->npts - 1], w) > (3.0f / cam.zoom)) {
          stroke_add_pt(curr, w);
        }
      }
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
      mode = M_NONE;
      app_changed();
    }
    break;
  case M_WAYPOINT:
    if (selLink >= 0 && selLink < g_board.nl) {
      g_board.links[selLink].cx = w.x;
      g_board.links[selLink].cy = w.y;
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
      mode = M_NONE;
      app_changed();
    }
    break;
  case M_PRESS:
    if (Vector2Distance(m, pressScreen) > 3) {
      finish_edit();
      if (alt_down()) {
        duplicate_in_place();
        if (nsel > 0) modeCard = selv[0];
      }
      mode = M_DRAG;
      begin_drag();
    } else if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
      mode = M_NONE;
      if (pressWasSelected && nsel > 1 && !shift_down()) sel_only(modeCard);
      if (pressField >= 0 && nsel == 1) start_edit(modeCard, pressField, pressCaret);
    }
    break;
  case M_DRAG: {
    Vector2 d = Vector2Subtract(w, pressWorld);
    snapVActive = false;
    snapHActive = false;
    if (ndrag > 0 && dragSet[0]) {
      float threshold = 7.0f / cam.zoom;
      float refX = dragStart[0].x + d.x;
      float refY = dragStart[0].y + d.y;
      float refW = idea_width(dragSet[0]);
      float refH = dragSet[0]->h > 0 ? dragSet[0]->h : 180.0f;
      float refMidX = refX + refW / 2.0f;
      float refMidY = refY + refH / 2.0f;
      float refRight = refX + refW;
      float refBottom = refY + refH;

      for (int k = 0; k < g_board.n; k++) {
        Idea *other = g_board.ideas[k];
        if (is_sel(other)) continue;
        float oW = idea_width(other);
        float oH = other->h > 0 ? other->h : 180.0f;
        float oMidX = other->x + oW / 2.0f;
        float oMidY = other->y + oH / 2.0f;
        float oRight = other->x + oW;
        float oBottom = other->y + oH;

        if (!snapVActive) {
          if (fabsf(refX - other->x) < threshold) {
            d.x = other->x - dragStart[0].x;
            snapVActive = true;
            snapVX = other->x;
          } else if (fabsf(refMidX - oMidX) < threshold) {
            d.x = (oMidX - refW / 2.0f) - dragStart[0].x;
            snapVActive = true;
            snapVX = oMidX;
          } else if (fabsf(refRight - oRight) < threshold) {
            d.x = (oRight - refW) - dragStart[0].x;
            snapVActive = true;
            snapVX = oRight;
          }
        }
        if (!snapHActive) {
          if (fabsf(refY - other->y) < threshold) {
            d.y = other->y - dragStart[0].y;
            snapHActive = true;
            snapHY = other->y;
          } else if (fabsf(refMidY - oMidY) < threshold) {
            d.y = (oMidY - refH / 2.0f) - dragStart[0].y;
            snapHActive = true;
            snapHY = oMidY;
          } else if (fabsf(refBottom - oBottom) < threshold) {
            d.y = (oBottom - refH) - dragStart[0].y;
            snapHActive = true;
            snapHY = oBottom;
          }
        }
        if (snapVActive && snapHActive) break;
      }
    }
    for (int k = 0; k < ndrag; k++)
      if (dragSet[k]) {
        dragSet[k]->x = dragStart[k].x + d.x;
        dragSet[k]->y = dragStart[k].y + d.y;
      }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
      mode = M_NONE;
      snapVActive = false;
      snapHActive = false;
      app_changed();
    }
    break;
  }
  case M_RESIZE:
    if (modeCard) {
      float nw = Clamp(roundf(resizeStartW + (w.x - pressWorld.x)), MIN_W, MAX_W);
      if (nw != idea_width(modeCard)) {
        modeCard->w = nw;
        idea_touch(modeCard);
      }
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
      mode = M_NONE;
      app_changed();
    }
    break;
  case M_ZDRAG: {
    Vector2 d = Vector2Subtract(w, pressWorld);
    if (modeGroup) {
      modeGroup->x = groupStart.x + d.x;
      modeGroup->y = groupStart.y + d.y;
    }
    for (int k = 0; k < ndrag; k++)
      if (dragSet[k]) {
        dragSet[k]->x = dragStart[k].x + d.x;
        dragSet[k]->y = dragStart[k].y + d.y;
      }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
      mode = M_NONE;
      if (Vector2Length(d) > 0.5f) app_changed();
    }
    break;
  }
  case M_ZRESIZE:
    if (modeGroup) {
      modeGroup->w = fmaxf(160, groupSize.x + w.x - pressWorld.x);
      modeGroup->h = fmaxf(100, groupSize.y + w.y - pressWorld.y);
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
      mode = M_NONE;
      app_changed();
    }
    break;
  case M_BAND:
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
      Rectangle b = band_rect();
      for (int k = 0; k < g_board.n; k++) {
        Idea *i = g_board.ideas[k];
        if (CheckCollisionRecs(b, (Rectangle){i->x, i->y, cw_of(i), i->h})) sel_add(i);
      }
      mode = M_NONE;
    }
    break;
  case M_CONNECT:
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
      Idea *target = card_at(w);
      if (target && target != modeCard) {
        Link *k = board_link(&g_board, modeCard, target);
        if (k) {
          sel_none();
          selLink = g_board.nl - 1;
          app_changed();
        }
      }
      mode = M_NONE;
    }
    break;
  default:
    break;
  }

  // ---- teclado ----
  if (!keyboardFree) return;
  bool ctrl = ctrl_down();
  if (ctrl && (IsKeyPressed(KEY_Z) || IsKeyPressed(KEY_Y))) {
    finish_edit();
    if (IsKeyPressed(KEY_Y) || shift_down()) app_redo();
    else app_undo();
    return;
  }
  if (edit) {
    edit_keys();
    return;
  }
  while (GetCharPressed() > 0) {
  } // las letras sueltas no hacen nada fuera de un campo
  if (ctrl) {
    if (IsKeyPressed(KEY_C)) view_copy(false);
    else if (IsKeyPressed(KEY_X)) view_copy(true);
    else if (IsKeyPressed(KEY_V)) view_paste();
    else if (IsKeyPressed(KEY_D)) view_duplicate();
    else if (IsKeyPressed(KEY_A)) view_select_all();
    return;
  }
  if (IsKeyPressed(KEY_F10) || IsKeyPressed(KEY_F11)) app_toggle_zen();
  if (g_zenMode) {
    if (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_RIGHT)) app_zen_next();
    else if (IsKeyPressed(KEY_LEFT)) app_zen_prev();
    else if (IsKeyPressed(KEY_ESCAPE)) app_toggle_zen();
    return;
  }
  if (drawMode && IsKeyPressed(KEY_E)) view_toggle_eraser();
  if (IsKeyPressed(KEY_B) && single()) {
    single()->badge = (single()->badge + 1) % BADGE_COUNT;
    app_changed();
  }
  if (IsKeyPressed(KEY_DELETE) || IsKeyPressed(KEY_BACKSPACE)) view_delete_selected();
  else if ((IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) && single()) start_edit(single(), 0, (int)strlen(single()->title));
  else if (IsKeyPressed(KEY_P)) view_toggle_draw_mode();
  else if (IsKeyPressed(KEY_F)) view_toggle_focus();
  else if (IsKeyPressed(KEY_ESCAPE)) {
    if (drawMode) view_toggle_draw_mode();
    else if (nsel || selGroup || selLink >= 0) sel_none();
    else {
      tagFilter[0] = 0;
      focusMode = false;
    }
  }
}
