// Interfaz sobre el lienzo, en "modo inmediato": cada fotograma se dibuja y se
// comprueba si se ha pulsado. No hay árbol de componentes como en HTML.
// Las medidas se calculan en ui_layout() (antes de que el lienzo procese el ratón)
// y el dibujo y los clics en ui_frame().

#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "icons.h"
#include "platform.h"
#include "raymath.h"
#include "text.h"
#include "theme.h"

#define MARGIN 12.0f
#define BAR_H 48.0f // barra de arriba, pegada al borde de la ventana
#define BTN_H 30.0f
#define BAR_Y ((BAR_H - BTN_H) / 2)

static const Theme *T(void) { return &THEMES[g_board.theme]; }
static Color fade(Color c, float a) { return (Color){c.r, c.g, c.b, (unsigned char)(c.a * a)}; }
static Font F(FontId id, int px) { return text_ui(id, px); }
static const Color INK = {17, 17, 17, 255};
static const Color MIDG = {127, 127, 127, 255};

static bool dark_ui(void) { return T()->uiFg.r + T()->uiFg.g + T()->uiFg.b > 384; }
/** Mundo de esquinas rectas (suiza): toda la interfaz pasa a ángulos rectos y sin sombras */
static bool square(void) { return T()->radius <= 0; }
/** Fondo de un control al pasar el ratón: el propio color del texto, muy suave */
static Color hover_bg(void) { return fade(T()->uiFg, dark_ui() ? 0.1f : 0.07f); }

static void rrect(Rectangle r, float radius, Color c) {
  if (square()) {
    DrawRectangleRec(r, c);
    return;
  }
  float m = fminf(r.width, r.height);
  DrawRectangleRounded(r, fminf(1, 2 * radius / m), 10, c);
}
static void rrect_lines(Rectangle r, float radius, Color c) {
  if (square()) {
    DrawRectangleLinesEx(r, 1.5f, c);
    return;
  }
  float m = fminf(r.width, r.height);
  DrawRectangleRoundedLinesEx(r, fminf(1, 2 * radius / m), 10, 1, c);
}

/** Panel flotante (menús, zoom, minimapa): sombra desplazada y suave, salvo en el mundo recto */
static void panel(Rectangle r, float radius) {
  if (!square()) {
    float strength = dark_ui() ? 0.09f : 0.035f;
    for (int k = 4; k >= 1; k--)
      rrect((Rectangle){r.x + 4 - k, r.y + 2 + k * 1.5f, r.width - 8 + k * 2, r.height + k}, radius + k, fade(BLACK, strength));
  }
  rrect(r, radius, T()->uiBg);
  rrect_lines(r, radius, T()->uiBorder);
}

static Rectangle inflate_r(Rectangle r, float d) { return (Rectangle){r.x - d, r.y - d, r.width + 2 * d, r.height + 2 * d}; }

static bool inMenu; // dibujando el menú (con un menú abierto, lo de debajo no recibe el ratón)
static bool menu_open(void);
static bool hovered(Rectangle r) { return (inMenu || !menu_open()) && CheckCollisionPointRec(GetMousePosition(), r); }
static bool clicked(Rectangle r) { return hovered(r) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT); }
static float tw(FontId f, int px, const char *s) { return text_width(F(f, px), (float)px, s, (int)strlen(s)); }
static void label(FontId f, int px, const char *s, float x, float y, Color c) { text_draw(F(f, px), s, (int)strlen(s), x, y, (float)px, c); }

static void label_center(Rectangle r, FontId f, int px, const char *s, Color c) {
  float w = tw(f, px, s);
  text_draw(F(f, px), s, (int)strlen(s), roundf(r.x + (r.width - w) / 2), roundf(r.y + (r.height - px) / 2 - 1), (float)px, c);
}

typedef enum { B_NORMAL, B_PRIMARY, B_SEGMENT, B_SEGMENT_ON, B_GHOST } BtnKind;

static void button_bg(Rectangle r, BtnKind kind, bool h, bool disabled) {
  const Theme *t = T();
  switch (kind) {
  case B_PRIMARY:
    rrect(r, 7, t->uiAccent);
    if (h) rrect(r, 7, fade(t->uiAccentFg, 0.12f));
    break;
  case B_SEGMENT_ON:
    rrect(r, 6, t->uiAccent);
    break;
  case B_SEGMENT:
  case B_GHOST:
    if (h && !disabled) rrect(r, 6, hover_bg());
    break;
  default:
    if (h && !disabled) rrect(r, 7, hover_bg());
    rrect_lines(r, 7, t->uiBorder);
  }
}

static Color button_fg(BtnKind kind, bool disabled) {
  if (kind == B_PRIMARY || kind == B_SEGMENT_ON) return T()->uiAccentFg;
  return disabled ? fade(T()->uiFg, 0.3f) : T()->uiFg;
}

static bool button(Rectangle r, const char *s, BtnKind kind) {
  bool h = hovered(r);
  if (h) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
  button_bg(r, kind, h, false);
  label_center(r, kind == B_PRIMARY || kind == B_SEGMENT_ON ? F_INTER_600 : F_INTER_500, 13, s, button_fg(kind, false));
  return h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static bool icon_button(Rectangle r, IconId ic, BtnKind kind, bool disabled) {
  bool h = hovered(r);
  if (h && !disabled) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
  button_bg(r, kind, h, disabled);
  icon_draw(ic, (Vector2){r.x + r.width / 2, r.y + r.height / 2}, 16, button_fg(kind, disabled));
  return h && !disabled && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

/** Botón con icono y texto */
static float icon_text_w(const char *s) { return 22 + tw(F_INTER_500, 13, s) + 12; }
static bool icon_text_button(Rectangle r, IconId ic, const char *s, BtnKind kind) {
  bool h = hovered(r);
  if (h) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
  button_bg(r, kind, h, false);
  Color c = button_fg(kind, false);
  icon_draw(ic, (Vector2){r.x + 16, r.y + r.height / 2}, 15, c);
  label(F_INTER_500, 13, s, r.x + 28, roundf(r.y + (r.height - 13) / 2 - 1), c);
  return h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static void swatch(Vector2 c, int k, float r) {
  DrawCircleV(c, r, fade(BLACK, 0.25f));
  DrawCircleV(c, r - 1.5f, T()->colors[k]);
}

static void sep(float x, float y) { DrawRectangleRec((Rectangle){x, y + 6, 1, BTN_H - 12}, T()->uiBorder); }

// ---------------------------------------------------------------------------
// Campos de texto (solo uno tiene el cursor a la vez)
// ---------------------------------------------------------------------------

enum { FLD_NONE, FLD_SEARCH, FLD_BOARD_NAME, FLD_LINK_LABEL, FLD_ZONE_TITLE, FLD_URL };
static int focus;
static char **focusTarget;
static int fcaret, fanchor; // cursor y otro extremo de la selección
static bool fdragging;       // arrastrando el ratón para seleccionar
static float fscroll;        // desplazamiento del texto (cuando no cabe)
static double fcaretTime;
static bool focusNext; // poner el cursor en el campo de la zona en cuanto aparezca
static int focusNextId;

static char *search, *urlInput;

/** Campo de una línea. Devuelve true si cambió el texto. *enter = se pulsó Enter */
static bool text_field(int id, Rectangle r, char **s, const char *ph, bool *enter) {
  const Theme *t = T();
  bool changed = false;
  if (enter) *enter = false;
  if (hovered(r)) SetMouseCursor(MOUSE_CURSOR_IBEAM);
  Font f = F(F_INTER_500, 13);
  float pad = id == FLD_SEARCH ? 30 : 10; // la búsqueda lleva la lupa a la izquierda
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && hovered(r)) {
    if (focus != id) {
      // primer clic: el cursor va al final (como en un navegador al entrar con el ratón)
      view_stop_editing();
      focus = id;
      focusTarget = s;
      fcaret = fanchor = (int)strlen(*s);
    } else {
      // ya tenía el foco: el cursor va donde se hizo clic (Shift amplía la selección)
      int at = text_index_at(f, 13, *s, GetMousePosition().x - (r.x + pad) + fscroll);
      fcaret = at;
      if (!(IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT))) fanchor = at;
      fdragging = true;
    }
    fcaretTime = GetTime();
  }
  if (focusNext && focusNextId == id) {
    focusNext = false;
    view_stop_editing();
    focus = id;
    focusTarget = s;
    fcaret = fanchor = (int)strlen(*s);
    fcaretTime = GetTime();
  }
  bool on = focus == id;
  if (on && focusTarget != s) { // el campo apunta a otra cosa (otra zona, otro hilo)
    focusTarget = s;
    fcaret = fanchor = (int)strlen(*s);
  }
  if (on && fdragging) {
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) fcaret = text_index_at(f, 13, *s, GetMousePosition().x - (r.x + pad) + fscroll);
    else fdragging = false;
  }
  if (on) {
    if (fcaret > (int)strlen(*s)) fcaret = (int)strlen(*s);
    if (fanchor > (int)strlen(*s)) fanchor = fcaret;
    if (IsKeyPressed(KEY_ESCAPE)) focus = FLD_NONE;
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
      if (enter) *enter = true;
      focus = FLD_NONE;
    }
    if (IsKeyPressed(KEY_HOME)) text_move_caret(&fcaret, &fanchor, 0);
    if (IsKeyPressed(KEY_END)) text_move_caret(&fcaret, &fanchor, (int)strlen(*s));
    int before = fcaret;
    if (text_edit_keys(s, &fcaret, &fanchor, false)) changed = true;
    if (before != fcaret || changed) fcaretTime = GetTime();
  }
  rrect(r, 7, fade(t->uiFg, on ? 0.02f : 0.05f));
  rrect_lines(r, 7, on ? t->uiAccent : t->uiBorder);
  if (on && !square()) rrect_lines(inflate_r(r, 1), 8, t->uiAccent); // borde de 2 px con el foco
  if (id == FLD_SEARCH) icon_draw(IC_SEARCH, (Vector2){r.x + 16, r.y + r.height / 2}, 14, t->uiMuted);
  BeginScissorMode((int)(r.x + pad - 4), (int)r.y, (int)(r.width - pad - 2), (int)r.height);
  float tx = r.x + pad, ty = r.y + (r.height - 13) / 2 - 1;
  // si no cabe, se desplaza para que el cursor se vea
  float cx = text_width(f, 13, *s, on ? fcaret : 0);
  if (on) fscroll = cx > r.width - pad - 16 ? cx - (r.width - pad - 16) : 0;
  if (on) tx -= fscroll;
  if (on && fanchor != fcaret) { // selección
    float ax = text_width(f, 13, *s, fanchor);
    float x0 = fminf(ax, cx), x1 = fmaxf(ax, cx);
    DrawRectangleRec((Rectangle){tx + x0, r.y + (r.height - 18) / 2, x1 - x0, 18}, fade(t->uiAccent, 0.35f));
  }
  if (!(*s)[0] && !on) text_draw(f, ph, (int)strlen(ph), tx, ty, 13, t->uiMuted);
  text_draw(f, *s, (int)strlen(*s), tx, ty, 13, t->uiFg);
  if (on && fmod(GetTime() - fcaretTime, 1.0) < 0.55) DrawRectangleRec((Rectangle){tx + cx, r.y + (r.height - 16) / 2, 1.5f, 16}, t->uiFg);
  EndScissorMode();
  return changed;
}

// ---------------------------------------------------------------------------
// Menús emergentes
// ---------------------------------------------------------------------------

typedef enum { MENU_NONE, MENU_BOARDS, MENU_LINK, MENU_ADD, MENU_TAGS, MENU_MORE, MENU_SWALLOW } MenuKind;
static MenuKind menu;
static Rectangle menuR;
static Vector2 menuAt;
static char menuIdea[40];  // idea del menú "enlazar"
static char armed[72];     // tablero a punto de borrarse (pide dos clics)
static double armedAt;
static double clearArmed = -100;
static bool menuOpenedNow;
static void layout_menu(void);

#define ITEM_H 30.0f
#define MENU_W 300.0f

typedef struct {
  char tag[128];
  int count;
} TagCount;
static TagCount tags[64];
static int ntags;

typedef struct {
  char tags[32][128];
  int n;
} IdeaTags;

static void idea_tag(const char *t, void *ud) {
  IdeaTags *it = ud;
  for (int k = 0; k < it->n; k++)
    if (!strcmp(it->tags[k], t)) return;
  if (it->n < 32) snprintf(it->tags[it->n++], 128, "%s", t);
}

static int tag_cmp(const void *a, const void *b) {
  const TagCount *x = a, *y = b;
  return x->count != y->count ? y->count - x->count : strcmp(x->tag, y->tag);
}

/** Todas las etiquetas con cuántas tarjetas las usan (las más usadas primero) */
static void collect_tags(void) {
  ntags = 0;
  static IdeaTags it;
  for (int k = 0; k < g_board.n; k++) {
    Idea *i = g_board.ideas[k];
    it.n = 0;
    tags_each(i->title, idea_tag, &it);
    tags_each(i->body, idea_tag, &it);
    for (int q = 0; q < it.n; q++) {
      int j = 0;
      while (j < ntags && strcmp(tags[j].tag, it.tags[q])) j++;
      if (j == ntags) {
        if (ntags == 64) continue;
        snprintf(tags[ntags].tag, sizeof tags[ntags].tag, "%s", it.tags[q]);
        tags[ntags++].count = 0;
      }
      tags[j].count++;
    }
  }
  qsort(tags, (size_t)ntags, sizeof *tags, tag_cmp);
}

static bool menu_open(void) { return menu != MENU_NONE; }

static Idea *menu_idea(void) { return board_find(&g_board, menuIdea); }

// Atajos (antes en una barra fija abajo; ahora en el menú «más», a un clic)
static const char *SHORTCUTS[][2] = {
    {"Doble clic", "Nueva idea, o editarla"},
    {"Arrastrar el punto", "Unir con un hilo"},
    {"Shift + arrastrar", "Seleccionar varias"},
    {"Ctrl + C · V · D", "Copiar, pegar, duplicar"},
    {"Ctrl + Z · Shift + Z", "Deshacer, rehacer"},
    {"F", "Enfocar la seleccionada"},
    {"[[idea]] · #etiqueta", "Enlazar y etiquetar"},
};
#define NSHORT (int)(sizeof SHORTCUTS / sizeof *SHORTCUTS)

static float menu_height(void) {
  switch (menu) {
  case MENU_BOARDS:
    return 10 + 20 + 34 + 26 + g_nboards * ITEM_H + 8 + ITEM_H + 14 + 20 + 34 + ITEM_H + 10;
  case MENU_LINK: {
    int others = 0;
    for (int k = 0; k < g_nboards; k++) others += strcmp(g_boards[k].id, g_board.id) != 0;
    Idea *i = menu_idea();
    return 10 + 26 + (others ? others : 1) * ITEM_H + 8 + ITEM_H + (i && i->board[0] ? ITEM_H : 0) + 10;
  }
  case MENU_ADD:
    return 10 + 7 * ITEM_H + 12 + 20 + 34 + 10;
  case MENU_TAGS:
    return 10 + 26 + (ntags ? (ntags > 14 ? 14 : ntags) : 1) * ITEM_H + 10;
  case MENU_MORE:
    return 10 + 24 + 2 * ITEM_H + 13 + 24 + NSHORT * 21 + 13 + 24 + 2 * 19 + 10;
  default:
    return 0;
  }
}

static void open_menu(MenuKind k, Vector2 at) {
  menu = k;
  menuAt = at;
  armed[0] = 0;
  if (k == MENU_TAGS) collect_tags();
  if (k == MENU_BOARDS) {
    focusNext = true;
    focusNextId = FLD_BOARD_NAME;
  }
}

static void close_menu(void) {
  menu = MENU_NONE;
  if (focus == FLD_BOARD_NAME || focus == FLD_URL) focus = FLD_NONE;
}

void ui_open_link_menu(Idea *i, Vector2 screen) {
  snprintf(menuIdea, sizeof menuIdea, "%s", i->id);
  open_menu(MENU_LINK, (Vector2){screen.x - 20, screen.y + 16});
  layout_menu();
  menuOpenedNow = true; // el clic que lo abrió no debe cerrarlo
}

void ui_edit_zone_title(void) {
  focusNext = true;
  focusNextId = FLD_ZONE_TITLE;
}

void ui_reset(void) {
  menu = MENU_NONE;
  focus = FLD_NONE;
}

static void menu_heading(float x, float *y, const char *s) {
  label(F_INTER_600, 11, s, x, *y + 6, T()->uiMuted);
  *y += 24;
}

static bool menu_item(Rectangle r, const char *s, bool current) {
  const Theme *t = T();
  bool h = hovered(r);
  if (h) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
  if (current) rrect(r, 6, fade(t->uiAccent, 0.16f));
  else if (h) rrect(r, 6, hover_bg());
  text_draw_clip(F(current ? F_INTER_600 : F_INTER_500, 13), s, r.x + 10, r.y + (r.height - 13) / 2 - 1, 13, r.width - 20, t->uiFg);
  return h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static bool menu_icon_item(Rectangle r, IconId ic, const char *s, const char *note) {
  const Theme *t = T();
  bool h = hovered(r);
  if (h) {
    SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    rrect(r, 6, hover_bg());
  }
  icon_draw(ic, (Vector2){r.x + 18, r.y + r.height / 2}, 16, t->uiFg);
  label(F_INTER_500, 13, s, r.x + 36, r.y + (r.height - 13) / 2 - 1, t->uiFg);
  if (note) label(F_INTER_400, 11, note, r.x + r.width - 10 - tw(F_INTER_400, 11, note), r.y + (r.height - 11) / 2, t->uiMuted);
  return h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static void boards_menu(float x, float y, float w) {
  const Theme *t = T();
  menu_heading(x, &y, "Este tablero");
  if (text_field(FLD_BOARD_NAME, (Rectangle){x, y, w, 30}, &g_board.name, "Nombre del tablero", NULL)) app_rename_board(g_board.name);
  y += 36;
  menu_heading(x, &y, "Tableros");
  if (armed[0] && GetTime() - armedAt > 3) armed[0] = 0;
  for (int k = 0; k < g_nboards; k++) {
    BoardMeta *b = &g_boards[k];
    bool cur = !strcmp(b->id, g_board.id);
    Rectangle r = {x, y, w - (cur ? 0 : 74), ITEM_H - 2};
    if (menu_item(r, b->name[0] ? b->name : "Sin nombre", cur) && !cur) {
      char id[72];
      snprintf(id, sizeof id, "%s", b->id);
      close_menu();
      app_open_board(id, false);
      return;
    }
    if (!cur) {
      bool isArmed = !strcmp(armed, b->id);
      Rectangle d = {x + w - 70, y, 70, ITEM_H - 2};
      bool h = hovered(d);
      if (h || isArmed) rrect(d, 7, isArmed ? fade((Color){229, 72, 77, 255}, 0.85f) : fade(MIDG, 0.16f));
      if (h) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
      if (isArmed) label_center(d, F_INTER_600, 12, "¿Borrar?", WHITE);
      else icon_draw(IC_TRASH, (Vector2){d.x + d.width / 2, d.y + d.height / 2}, 15, t->uiMuted);
      if (h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (isArmed) {
          char id[72];
          snprintf(id, sizeof id, "%s", b->id);
          armed[0] = 0;
          app_delete_board(id);
          return;
        }
        snprintf(armed, sizeof armed, "%s", b->id);
        armedAt = GetTime();
      }
    }
    y += ITEM_H;
  }
  y += 4;
  if (menu_icon_item((Rectangle){x, y, w, ITEM_H - 2}, IC_PLUS, "Nuevo tablero", NULL)) {
    const char *id = app_create_board("Nuevo tablero", NULL);
    if (id) {
      char copy[72];
      snprintf(copy, sizeof copy, "%s", id);
      app_open_board(copy, false);
      open_menu(MENU_BOARDS, menuAt); // para poner el nombre enseguida
    }
    return;
  }
  y += ITEM_H + 4;
  DrawRectangleRec((Rectangle){x, y + 4, w, 1}, t->uiBorder);
  y += 10;
  menu_heading(x, &y, "Carpeta de tableros");
  text_draw_clip(F(F_INTER_400, 11), plat_vault_dir(), x, y + 4, 11, w, t->uiMuted);
  y += 24;
  if (menu_icon_item((Rectangle){x, y, w, ITEM_H - 2}, IC_FOLDER, "Cambiar carpeta…", NULL)) {
    close_menu();
    app_choose_vault();
  }
}

static void link_menu(float x, float y, float w) {
  const Theme *t = T();
  Idea *i = menu_idea();
  if (!i) {
    close_menu();
    return;
  }
  char head[200];
  snprintf(head, sizeof head, "Enlazar «%s» con…", i->title[0] ? i->title : "idea");
  text_draw_clip(F(F_INTER_600, 12), head, x, y + 6, 12, w, t->uiMuted);
  y += 26;
  int shown = 0;
  for (int k = 0; k < g_nboards; k++) {
    BoardMeta *b = &g_boards[k];
    if (!strcmp(b->id, g_board.id)) continue;
    shown++;
    Rectangle r = {x, y, w, ITEM_H - 2};
    bool cur = !strcmp(b->id, i->board);
    if (menu_item(r, b->name[0] ? b->name : "Sin nombre", cur)) {
      snprintf(i->board, sizeof i->board, "%s", b->id);
      idea_touch(i);
      app_changed();
      close_menu();
      return;
    }
    y += ITEM_H;
  }
  if (!shown) {
    label(F_INTER_400, 12, "Todavía no hay otros tableros.", x + 10, y + 8, t->uiMuted);
    y += ITEM_H;
  }
  y += 4;
  char nw[200];
  snprintf(nw, sizeof nw, "Nuevo tablero «%s»", i->title[0] ? i->title : "idea");
  if (menu_icon_item((Rectangle){x, y, w, ITEM_H - 2}, IC_PLUS, nw, NULL)) {
    const char *id = app_create_board(i->title[0] ? i->title : "Nuevo tablero", i);
    if (id) {
      snprintf(i->board, sizeof i->board, "%s", id);
      idea_touch(i);
      app_changed();
    }
    close_menu();
    return;
  }
  y += ITEM_H;
  if (i->board[0] && menu_icon_item((Rectangle){x, y, w, ITEM_H - 2}, IC_TRASH, "Quitar enlace", NULL)) {
    i->board[0] = 0;
    idea_touch(i);
    app_changed();
    close_menu();
  }
}

static void add_web(void) {
  char *s = urlInput;
  while (*s == ' ') s++;
  if (!*s) return;
  char url[2048];
  snprintf(url, sizeof url, "%s%s", strncmp(s, "http://", 7) && strncmp(s, "https://", 8) ? "https://" : "", s);
  size_t n = strlen(url);
  while (n && url[n - 1] == ' ') url[--n] = 0;
  const char *h = strstr(url, "://") + 3;
  if (!strncmp(h, "www.", 4)) h += 4;
  char site[256];
  snprintf(site, sizeof site, "%.*s", (int)strcspn(h, "/?#:"), h);
  Idea *i = view_add_kind(K_WEB, site, "");
  idea_set_web(i, url, site);
  app_fetch_web(i);
  urlInput[0] = 0;
  close_menu();
}

static void add_menu(float x, float y, float w) {
  const Theme *t = T();
  struct {
    IconId ic;
    const char *name, *note;
  } list[] = {{IC_NOTE, "Nota", NULL},       {IC_MINI, "Nota mini", "pequeña"}, {IC_TITLE, "Cartulina de título", "grande"},
              {IC_PHOTO, "Foto (polaroid)", NULL}, {IC_TASKS, "Lista de tareas", "- [ ]"}, {IC_ZONE, "Zona", "agrupa"},
              {IC_COPY, "Pegar", "Ctrl+V"}};
  for (int k = 0; k < 7; k++) {
    if (!menu_icon_item((Rectangle){x, y, w, ITEM_H - 2}, list[k].ic, list[k].name, list[k].note)) {
      y += ITEM_H;
      continue;
    }
    close_menu();
    switch (k) {
    case 0:
      view_add_kind(K_NOTA, NULL, "");
      break;
    case 1:
      view_add_kind(K_MINI, NULL, "");
      break;
    case 2:
      view_add_kind(K_TITULO, "Título", "");
      break;
    case 3:
      view_add_kind(K_FOTO, "", "");
      break;
    case 4:
      view_add_kind(K_NOTA, "Por hacer", "- [ ] \n- [ ] ");
      break;
    case 5:
      view_add_zone();
      break;
    default:
      view_paste();
    }
    return;
  }
  y += 4;
  DrawRectangleRec((Rectangle){x, y + 4, w, 1}, t->uiBorder);
  y += 10;
  icon_draw(IC_GLOBE, (Vector2){x + 8, y + 12}, 14, t->uiMuted);
  label(F_INTER_600, 11, "Enlace web (guarda título, texto e imagen)", x + 20, y + 6, t->uiMuted);
  y += 24;
  bool enter;
  text_field(FLD_URL, (Rectangle){x, y, w - 80, 30}, &urlInput, "https://…", &enter);
  bool go = button((Rectangle){x + w - 74, y, 74, 30}, "Añadir", B_PRIMARY);
  if (enter || go) add_web();
}

static void tags_menu(float x, float y, float w) {
  const Theme *t = T();
  menu_heading(x, &y, "Filtrar por etiqueta");
  if (!ntags) {
    label(F_INTER_400, 12, "Escribe #algo en una tarjeta.", x + 10, y + 8, t->uiMuted);
    return;
  }
  for (int k = 0; k < ntags && k < 14; k++) {
    char s[140], n[16];
    snprintf(s, sizeof s, "#%s", tags[k].tag);
    snprintf(n, sizeof n, "%d", tags[k].count);
    Rectangle r = {x, y, w, ITEM_H - 2};
    bool cur = view_tag() && !strcmp(view_tag(), tags[k].tag);
    if (menu_item(r, s, cur)) {
      view_set_tag(cur ? NULL : tags[k].tag);
      close_menu();
      return;
    }
    label(F_INTER_400, 11, n, r.x + r.width - 10 - tw(F_INTER_400, 11, n), r.y + (r.height - 11) / 2, t->uiMuted);
    y += ITEM_H;
  }
}


static void menu_rule(float x, float *y, float w) {
  DrawRectangleRec((Rectangle){x, *y + 6, w, 1}, T()->uiBorder);
  *y += 13;
}

/** Menú «más»: lo que se usa poco o es técnico (prueba de velocidad, vaciar, atajos, carpeta) */
static void more_menu(float x, float y, float w) {
  const Theme *t = T();
  menu_heading(x, &y, "Tablero");
  if (menu_icon_item((Rectangle){x, y, w, ITEM_H - 2}, IC_PLUS, "Añadir 1000 ideas de prueba", NULL)) {
    close_menu();
    app_stress();
    return;
  }
  y += ITEM_H;
  // vaciar pide confirmación con un segundo clic
  bool armedClear = GetTime() - clearArmed < 3;
  if (menu_icon_item((Rectangle){x, y, w, ITEM_H - 2}, IC_TRASH, armedClear ? "Pulsa otra vez para vaciar" : "Vaciar el tablero…",
                     armedClear ? NULL : "Ctrl+Z lo deshace")) {
    if (armedClear) {
      clearArmed = -100;
      close_menu();
      app_clear();
      return;
    }
    clearArmed = GetTime();
  }
  y += ITEM_H;
  menu_rule(x, &y, w);
  menu_heading(x, &y, "Atajos");
  for (int k = 0; k < NSHORT; k++) {
    label(F_INTER_600, 12, SHORTCUTS[k][0], x + 10, y + 3, t->uiFg);
    label(F_INTER_400, 12, SHORTCUTS[k][1], x + 146, y + 3, t->uiMuted);
    y += 21;
  }
  menu_rule(x, &y, w);
  menu_heading(x, &y, "Sistema");
  char fps[64];
  snprintf(fps, sizeof fps, "%d fps · solo redibuja cuando algo cambia", GetFPS());
  label(F_INTER_400, 12, fps, x + 10, y + 2, t->uiMuted);
  y += 19;
  icon_draw(IC_FOLDER, (Vector2){x + 17, y + 9}, 13, t->uiMuted);
  text_draw_clip(F(F_INTER_400, 12), plat_vault_dir(), x + 30, y + 2, 12, w - 40, t->uiMuted);
}

static void layout_menu(void) {
  if (menu == MENU_NONE) return;
  float h = menu_height();
  float w = menu == MENU_TAGS ? 240 : MENU_W;
  float x = fminf(menuAt.x, GetScreenWidth() - w - 10), y = fminf(menuAt.y, GetScreenHeight() - h - 10);
  menuR = (Rectangle){fmaxf(10, x), fmaxf(10, y), w, h};
}

static void draw_menu(void) {
  if (menu == MENU_NONE) return;
  if (IsKeyPressed(KEY_ESCAPE) && focus == FLD_NONE) {
    close_menu();
    return;
  }
  panel(menuR, 10);
  inMenu = true;
  float x = menuR.x + 10, y = menuR.y + 10, w = menuR.width - 20;
  switch (menu) {
  case MENU_BOARDS:
    boards_menu(x, y, w);
    break;
  case MENU_LINK:
    link_menu(x, y, w);
    break;
  case MENU_ADD:
    add_menu(x, y, w);
    break;
  case MENU_TAGS:
    tags_menu(x, y, w);
    break;
  case MENU_MORE:
    more_menu(x, y, w);
    break;
  default:
    break;
  }
  inMenu = false;
}

// ---------------------------------------------------------------------------
// Barra de arriba
// ---------------------------------------------------------------------------

typedef struct {
  Rectangle brand, back, board, undo, redo, add, more, search, tag, focus, themes, theme[THEME_COUNT], menu;
  float sep[2];
  Rectangle all;
} Toolbar;
static Toolbar tb;
static Rectangle bottomR, controlsR, minimapR;

static const char *board_label(void) { return g_board.name && g_board.name[0] ? g_board.name : "Sin nombre"; }

static float clip_w(FontId f, int px, const char *s, float max) { return fminf(max, tw(f, px, s)); }

/** Barra pegada arriba: [marca · volver · tablero | deshacer rehacer | + Idea ▾ · buscar · # · enfocar] … [temas · más] */
static void layout_toolbar(void) {
  float sw = (float)GetScreenWidth(), y = BAR_Y, h = BTN_H;
  // a la derecha: el menú «más» y los temas
  float rx = sw - 12;
  tb.menu = (Rectangle){rx - h, y, h, h};
  rx -= h + 8;
  float gw = 6;
  for (int k = 0; k < THEME_COUNT; k++) gw += tw(F_INTER_600, 13, THEMES[k].name) + 20 + (k ? 2 : 0);
  tb.themes = (Rectangle){rx - gw, y, gw, h};
  float gx = tb.themes.x + 3;
  for (int k = 0; k < THEME_COUNT; k++) {
    float w = tw(F_INTER_600, 13, THEMES[k].name) + 20;
    tb.theme[k] = (Rectangle){gx, y + 3, w, h - 6};
    gx += w + 2;
  }
  // a la izquierda
  float x = 18;
  tb.brand = (Rectangle){x, y, tw(F_INTER_800, 13, "Corcho"), h};
  x += tb.brand.width + 14;
  if (g_ntrail) {
    float w = 28 + clip_w(F_INTER_500, 13, g_trail[g_ntrail - 1].name, 120) + 12;
    tb.back = (Rectangle){x, y, w, h};
    x += w + 4;
  } else tb.back = (Rectangle){0};
  float w = 30 + clip_w(F_INTER_600, 13, board_label(), 180) + 28;
  tb.board = (Rectangle){x, y, w, h};
  x += w + 8;
  tb.sep[0] = x;
  x += 9;
  tb.undo = (Rectangle){x, y, h, h};
  x += h + 2;
  tb.redo = (Rectangle){x, y, h, h};
  x += h + 8;
  tb.sep[1] = x;
  x += 9;
  tb.add = (Rectangle){x, y, 26 + tw(F_INTER_600, 13, "Idea") + 12, h};
  x += tb.add.width + 1;
  tb.more = (Rectangle){x, y, 26, h};
  x += 26 + 10;
  // la búsqueda ocupa lo que sobra (entre 140 y 280 px)
  float tagW = h;
  if (view_tag()) {
    char s[160];
    snprintf(s, sizeof s, "#%s", view_tag());
    tagW = clip_w(F_INTER_600, 13, s, 110) + 34;
  }
  float room = tb.themes.x - 16 - x - (tagW + 2 + h);
  float sw_ = fmaxf(140, fminf(280, room - 8));
  tb.search = (Rectangle){x, y, sw_, h};
  x += sw_ + 6;
  tb.tag = (Rectangle){x, y, tagW, h};
  x += tagW + 2;
  tb.focus = (Rectangle){x, y, h, h};
  tb.all = (Rectangle){0, 0, sw, BAR_H};
}

static void toolbar(void) {
  const Theme *t = T();
  float sw = (float)GetScreenWidth();
  DrawRectangleRec(tb.all, t->uiBg);
  DrawRectangleRec((Rectangle){0, BAR_H - (square() ? 2 : 1), sw, square() ? 2 : 1}, t->uiBorder);
  label(F_INTER_800, 13, "Corcho", tb.brand.x, roundf(tb.brand.y + (BTN_H - 13) / 2 - 1), t->uiFg);

  if (g_ntrail) {
    bool h = hovered(tb.back);
    if (h) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    button_bg(tb.back, B_NORMAL, h, false);
    icon_draw(IC_BACK, (Vector2){tb.back.x + 15, tb.back.y + BTN_H / 2}, 15, t->uiFg);
    text_draw_clip(F(F_INTER_500, 13), g_trail[g_ntrail - 1].name, tb.back.x + 28, tb.back.y + 7, 13, 120, t->uiFg);
    if (h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      app_back();
      return;
    }
  }
  {
    bool on = menu == MENU_BOARDS, h = hovered(tb.board);
    if (h) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    if (on || h) rrect(tb.board, 6, hover_bg());
    icon_draw(IC_BOARD, (Vector2){tb.board.x + 15, tb.board.y + BTN_H / 2}, 15, t->uiMuted);
    text_draw_clip(F(F_INTER_600, 13), board_label(), tb.board.x + 30, tb.board.y + 7, 13, 180, t->uiFg);
    icon_draw(IC_CHEVRON, (Vector2){tb.board.x + tb.board.width - 14, tb.board.y + BTN_H / 2 + 1}, 13, t->uiMuted);
    if (h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      if (on) close_menu();
      else open_menu(MENU_BOARDS, (Vector2){tb.board.x, BAR_H + 6});
    }
  }
  sep(tb.sep[0], BAR_Y);
  if (icon_button(tb.undo, IC_UNDO, B_GHOST, !app_can_undo())) app_undo();
  if (icon_button(tb.redo, IC_REDO, B_GHOST, !app_can_redo())) app_redo();
  sep(tb.sep[1], BAR_Y);

  // «+ Idea» con un botón pegado para los otros tipos
  {
    bool h = hovered(tb.add);
    if (h) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    button_bg(tb.add, B_PRIMARY, h, false);
    icon_draw(IC_PLUS, (Vector2){tb.add.x + 15, tb.add.y + BTN_H / 2}, 14, t->uiAccentFg);
    label(F_INTER_600, 13, "Idea", tb.add.x + 26, roundf(tb.add.y + (BTN_H - 13) / 2 - 1), t->uiAccentFg);
    if (h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) app_add_idea_center();
  }
  if (icon_button(tb.more, IC_CHEVRON, B_PRIMARY, false)) {
    if (menu == MENU_ADD) close_menu();
    else open_menu(MENU_ADD, (Vector2){tb.add.x, BAR_H + 6});
  }
  // búsqueda
  if (text_field(FLD_SEARCH, tb.search, &search, "Buscar en el tablero", NULL)) view_set_query(search);
  if (search[0]) {
    Rectangle x = {tb.search.x + tb.search.width - 26, tb.search.y + 5, 20, 20};
    bool h = hovered(x);
    if (h) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    icon_draw(IC_CLOSE, (Vector2){x.x + 10, x.y + 10}, 13, h ? t->uiFg : t->uiMuted);
    if (clicked(x)) {
      search[0] = 0;
      view_set_query("");
    }
  }
  // etiqueta
  if (view_tag()) {
    char s[160];
    snprintf(s, sizeof s, "#%s", view_tag());
    bool h = hovered(tb.tag);
    if (h) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    rrect(tb.tag, 6, t->uiAccent);
    text_draw_clip(F(F_INTER_600, 13), s, tb.tag.x + 10, tb.tag.y + 7, 13, 110, t->uiAccentFg);
    icon_draw(IC_CLOSE, (Vector2){tb.tag.x + tb.tag.width - 14, tb.tag.y + BTN_H / 2}, 12, t->uiAccentFg);
    if (h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) view_set_tag(NULL);
  } else {
    bool on = menu == MENU_TAGS;
    if (icon_button(tb.tag, IC_HASH, on ? B_SEGMENT_ON : B_GHOST, false)) {
      if (on) close_menu();
      else open_menu(MENU_TAGS, (Vector2){tb.tag.x, BAR_H + 6});
    }
  }
  if (icon_button(tb.focus, IC_FOCUS, view_focus() ? B_SEGMENT_ON : B_GHOST, false)) view_toggle_focus();

  // temas: control segmentado
  rrect(tb.themes, 8, fade(t->uiFg, 0.06f));
  for (int k = 0; k < THEME_COUNT; k++)
    if (button(tb.theme[k], THEMES[k].name, g_board.theme == k ? B_SEGMENT_ON : B_SEGMENT)) app_set_theme(k);
  {
    bool on = menu == MENU_MORE;
    if (icon_button(tb.menu, IC_MORE, on ? B_SEGMENT_ON : B_GHOST, false)) {
      if (on) close_menu();
      else open_menu(MENU_MORE, (Vector2){sw - MENU_W - 10, BAR_H + 6});
    }
  }

  // consejo al pasar el ratón por los botones de iconos
  struct {
    Rectangle r;
    const char *tip;
  } tips[] = {{tb.undo, "Deshacer (Ctrl+Z)"},
              {tb.redo, "Rehacer (Ctrl+Shift+Z)"},
              {tb.add, "Nueva idea (doble clic en el tablero)"},
              {tb.more, "Otros tipos: mini, título, foto, tareas, enlace web, zona…"},
              {tb.tag, "Filtrar por etiqueta"},
              {tb.focus, "Enfocar: atenúa lo que no está unido a la seleccionada (F)"},
              {tb.menu, "Más: prueba de velocidad, vaciar, atajos y carpeta"},
              {tb.board, "Cambiar de tablero, renombrarlo o crear otro"}};
  for (size_t k = 0; k < sizeof tips / sizeof *tips; k++) {
    if (!hovered(tips[k].r) || menu != MENU_NONE) continue;
    float w = tw(F_INTER_500, 12, tips[k].tip) + 18;
    Rectangle r = {fmaxf(8, fminf(tips[k].r.x, sw - w - 8)), BAR_H + 6, w, 26};
    rrect(r, 6, dark_ui() ? t->uiFg : (Color){24, 24, 27, 240});
    label(F_INTER_500, 12, tips[k].tip, r.x + 9, r.y + 6, dark_ui() ? t->uiBg : WHITE);
  }
}

// ---------------------------------------------------------------------------
// Barra de abajo: editor del hilo, de la zona, selección múltiple o consejos
// ---------------------------------------------------------------------------

typedef enum { BOT_HINT, BOT_LINK, BOT_ZONE, BOT_SELECTION } BottomKind;
static BottomKind bottomKind(void) {
  Idea **s;
  if (view_selected_link() >= 0 && view_selected_link() < g_board.nl) return BOT_LINK;
  if (view_selected_group()) return BOT_ZONE;
  if (view_selection(&s) > 1) return BOT_SELECTION;
  return BOT_HINT;
}

static float kind_btn_w(int k) { return tw(F_INTER_500, 12, LINK_NAMES[k]) + 26 + (LINK_ARROW[k] ? 14 : 0); }

static float bottom_width(BottomKind k) {
  switch (k) {
  case BOT_LINK: {
    float w = 8;
    for (int q = 0; q < LINK_KIND_COUNT; q++) w += kind_btn_w(q) + 3;
    return w + 10 + 170 + 6 + 30 + 6 + icon_text_w("Cortar") + 8;
  }
  case BOT_ZONE:
    return 14 + tw(F_INTER_600, 13, "Zona") + 10 + 180 + 10 + COLOR_COUNT * 22 + 10 + icon_text_w("Quitar zona") + 8;
  case BOT_SELECTION: {
    char s[40];
    Idea **v;
    snprintf(s, sizeof s, "%d seleccionadas", view_selection(&v));
    return 14 + tw(F_INTER_600, 13, s) + 12 + COLOR_COUNT * 22 + 10 + icon_text_w("Duplicar") + 6 + icon_text_w("Agrupar en zona") + 6 +
           icon_text_w("Borrar") + 8;
  }
  default:
    return 0;
  }
}

static void link_bar(Rectangle r) {
  const Theme *t = T();
  int li = view_selected_link();
  Link *l = &g_board.links[li];
  float x = r.x + 8, y = r.y + 7;
  for (int q = 0; q < LINK_KIND_COUNT; q++) {
    Rectangle b = {x, y, kind_btn_w(q), 30};
    bool on = l->kind == (LinkKind)q, h = hovered(b);
    if (h) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    if (on) rrect(b, 6, fade(t->kinds[q], 0.9f));
    else if (h) rrect(b, 6, hover_bg());
    Color fg = on ? (t->kinds[q].r + t->kinds[q].g + t->kinds[q].b > 400 ? INK : WHITE) : t->uiFg;
    DrawCircleV((Vector2){b.x + 11, b.y + 15}, 4, on ? fg : t->kinds[q]);
    label(F_INTER_500, 12, LINK_NAMES[q], b.x + 20, b.y + 8, fg);
    if (LINK_ARROW[q]) {
      float ax = b.x + b.width - 16;
      DrawLineEx((Vector2){ax, b.y + 15}, (Vector2){ax + 9, b.y + 15}, 1.5f, fg);
      DrawTriangle((Vector2){ax + 11, b.y + 15}, (Vector2){ax + 7, b.y + 11.5f}, (Vector2){ax + 7, b.y + 18.5f}, fg);
    }
    if (h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !on) {
      l->kind = (LinkKind)q;
      app_changed();
    }
    x += b.width + 3;
  }
  sep(x + 2, y);
  x += 10;
  if (text_field(FLD_LINK_LABEL, (Rectangle){x, y, 170, 30}, &l->label, "Etiqueta del hilo…", NULL)) app_changed();
  x += 176;
  if (icon_button((Rectangle){x, y, 30, 30}, IC_SWAP, B_NORMAL, false)) {
    Idea *a = l->a;
    l->a = l->b;
    l->b = a;
    app_changed();
  }
  if (hovered((Rectangle){x, y, 30, 30})) {
    const char *tip = "Invertir la dirección";
    float w = tw(F_INTER_500, 12, tip) + 16;
    Rectangle tr = {x - w / 2 + 15, r.y - 30, w, 24};
    rrect(tr, 6, fade(BLACK, 0.85f));
    label(F_INTER_500, 12, tip, tr.x + 8, tr.y + 5, WHITE);
  }
  x += 36;
  if (icon_text_button((Rectangle){x, y, icon_text_w("Cortar"), 30}, IC_SCISSORS, "Cortar", B_NORMAL)) view_delete_selected();
}

static void zone_bar(Rectangle r) {
  const Theme *t = T();
  Group *g = view_selected_group();
  float x = r.x + 14, y = r.y + 7;
  label(F_INTER_600, 13, "Zona", x, y + 7, t->uiFg);
  x += tw(F_INTER_600, 13, "Zona") + 10;
  if (text_field(FLD_ZONE_TITLE, (Rectangle){x, y, 180, 30}, &g->title, "Nombre de la zona", NULL)) app_changed();
  x += 190;
  for (int k = 0; k < COLOR_COUNT; k++) {
    Vector2 c = {x + 11, y + 15};
    if (g->color == k) DrawCircleV(c, 10, t->uiFg);
    swatch(c, k, 8.5f);
    if (Vector2Distance(GetMousePosition(), c) < 10) {
      SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
      if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) view_color_selection(k);
    }
    x += 22;
  }
  x += 10;
  if (icon_text_button((Rectangle){x, y, icon_text_w("Quitar zona"), 30}, IC_TRASH, "Quitar zona", B_NORMAL)) {
    focus = FLD_NONE;
    view_delete_selected();
  }
}

static void selection_bar(Rectangle r) {
  const Theme *t = T();
  Idea **v;
  int n = view_selection(&v);
  char s[40];
  snprintf(s, sizeof s, "%d seleccionadas", n);
  float x = r.x + 14, y = r.y + 7;
  label(F_INTER_600, 13, s, x, y + 7, t->uiFg);
  x += tw(F_INTER_600, 13, s) + 12;
  for (int k = 0; k < COLOR_COUNT; k++) {
    Vector2 c = {x + 11, y + 15};
    swatch(c, k, 8.5f);
    if (Vector2Distance(GetMousePosition(), c) < 10) {
      SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
      if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) view_color_selection(k);
    }
    x += 22;
  }
  sep(x + 2, y);
  x += 10;
  if (icon_text_button((Rectangle){x, y, icon_text_w("Duplicar"), 30}, IC_COPY, "Duplicar", B_NORMAL)) view_duplicate();
  x += icon_text_w("Duplicar") + 6;
  if (icon_text_button((Rectangle){x, y, icon_text_w("Agrupar en zona"), 30}, IC_ZONE, "Agrupar en zona", B_NORMAL)) view_group_selection();
  x += icon_text_w("Agrupar en zona") + 6;
  if (icon_text_button((Rectangle){x, y, icon_text_w("Borrar"), 30}, IC_TRASH, "Borrar", B_NORMAL)) view_delete_selected();
}

static void bottom(void) {
  BottomKind k = bottomKind();
  if (k == BOT_HINT) return; // sin nada seleccionado no hay barra: los atajos están en el menú «más»
  panel(bottomR, 10);
  if (k == BOT_LINK) link_bar(bottomR);
  else if (k == BOT_ZONE) zone_bar(bottomR);
  else selection_bar(bottomR);
}

// ---------------------------------------------------------------------------
// Estadísticas, zoom y minimapa
// ---------------------------------------------------------------------------

/** Abajo a la izquierda, un solo panel: [− 100 % + encajar | 6 ideas · 5 hilos · último aviso] */
static void controls(void) {
  const Theme *t = T();
  panel(controlsR, 8);
  Vector2 center = {GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f};
  float x = controlsR.x + 3, y = controlsR.y + 3, h = BTN_H;
  if (icon_button((Rectangle){x, y, h, h}, IC_MINUS, B_GHOST, false)) view_zoom_at(1 / 1.2f, center);
  x += h;
  char z[16];
  snprintf(z, sizeof z, "%d %%", (int)roundf(view_zoom() * 100));
  label_center((Rectangle){x, y, 48, h}, F_INTER_500, 12, z, t->uiMuted);
  x += 48;
  if (icon_button((Rectangle){x, y, h, h}, IC_PLUS, B_GHOST, false)) view_zoom_at(1.2f, center);
  x += h;
  if (icon_button((Rectangle){x, y, h, h}, IC_FIT, B_GHOST, false)) view_fit();
  x += h + 6;
  sep(x, y);
  x += 12;
  char st[300];
  int n = snprintf(st, sizeof st, "%d %s · %d %s", g_board.n, g_board.n == 1 ? "idea" : "ideas", g_board.nl, g_board.nl == 1 ? "hilo" : "hilos");
  if (g_board.ng) n += snprintf(st + n, sizeof st - (size_t)n, " · %d %s", g_board.ng, g_board.ng == 1 ? "zona" : "zonas");
  if (g_status[0]) snprintf(st + n, sizeof st - (size_t)n, " · %s", g_status);
  text_draw_clip(F(F_INTER_500, 12), st, x, roundf(y + (h - 12) / 2), 12, controlsR.x + controlsR.width - x - 12, t->uiMuted);
}

static float controls_width(void) {
  char st[300];
  int n = snprintf(st, sizeof st, "%d ideas · %d hilos", g_board.n, g_board.nl);
  if (g_board.ng) n += snprintf(st + n, sizeof st - (size_t)n, " · %d zonas", g_board.ng);
  if (g_status[0]) snprintf(st + n, sizeof st - (size_t)n, " · %s", g_status);
  return 6 + 3 * BTN_H + 48 + 18 + fminf(360, tw(F_INTER_500, 12, st)) + 14;
}

static void minimap(void) {
  const Theme *t = T();
  Rectangle r = minimapR;
  panel(r, 8);
  Rectangle content;
  Rectangle vis = view_visible_world();
  if (!view_content_bounds(&content)) content = vis;
  float x0 = fminf(content.x, vis.x), y0 = fminf(content.y, vis.y);
  float x1 = fmaxf(content.x + content.width, vis.x + vis.width), y1 = fmaxf(content.y + content.height, vis.y + vis.height);
  float pad = 8;
  float s = fminf((r.width - 2 * pad) / (x1 - x0), (r.height - 2 * pad) / (y1 - y0));
  float ox = r.x + (r.width - (x1 - x0) * s) / 2, oy = r.y + (r.height - (y1 - y0) * s) / 2;
  BeginScissorMode((int)r.x, (int)r.y, (int)r.width, (int)r.height);
  for (int k = 0; k < g_board.ng; k++) {
    Group *g = g_board.groups[k];
    DrawRectangleRec((Rectangle){ox + (g->x - x0) * s, oy + (g->y - y0) * s, g->w * s, g->h * s}, fade(t->colors[g->color], 0.3f));
  }
  for (int k = 0; k < g_board.n; k++) {
    Idea *i = g_board.ideas[k];
    // cada tarjeta con su color (las casi blancas, con el color del texto para que se vean)
    Color c = t->colors[i->color % COLOR_COUNT];
    if (c.r + c.g + c.b > 700) c = fade(t->uiFg, 0.35f);
    DrawRectangleRec((Rectangle){ox + (i->x - x0) * s, oy + (i->y - y0) * s, fmaxf(1.5f, idea_width(i) * s), fmaxf(1.5f, i->h * s)}, c);
  }
  Rectangle v = {ox + (vis.x - x0) * s, oy + (vis.y - y0) * s, vis.width * s, vis.height * s};
  Color mask = fade(dark_ui() ? BLACK : t->uiFg, dark_ui() ? 0.35f : 0.06f);
  DrawRectangleRec((Rectangle){r.x, r.y, r.width, v.y - r.y}, mask);
  DrawRectangleRec((Rectangle){r.x, v.y + v.height, r.width, r.y + r.height - v.y - v.height}, mask);
  DrawRectangleRec((Rectangle){r.x, v.y, v.x - r.x, v.height}, mask);
  DrawRectangleRec((Rectangle){v.x + v.width, v.y, r.x + r.width - v.x - v.width, v.height}, mask);
  DrawRectangleLinesEx(v, 1, fade(t->uiAccent, 0.8f)); // lo que se ve ahora
  EndScissorMode();
  if (hovered(r) && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && menu == MENU_NONE) {
    Vector2 m = GetMousePosition();
    view_center_on((Vector2){x0 + (m.x - ox) / s, y0 + (m.y - oy) / s});
  }
}

// ---------------------------------------------------------------------------

void ui_init(void) {
  search = calloc(1, 1);
  urlInput = calloc(1, 1);
}

void ui_layout(void) {
  float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
  layout_toolbar();
  BottomKind k = bottomKind();
  float bw = bottom_width(k), bh = 44;
  bottomR = k == BOT_HINT ? (Rectangle){0} : (Rectangle){roundf(sw / 2 - bw / 2), sh - MARGIN - bh, bw, bh};
  controlsR = (Rectangle){MARGIN, sh - MARGIN - (BTN_H + 6), controls_width(), BTN_H + 6};
  minimapR = (Rectangle){sw - MARGIN - 184, sh - MARGIN - 116, 184, 116};
  // si la barra de abajo choca con el minimapa o con el zoom, sube
  if (k != BOT_HINT && (CheckCollisionRecs(bottomR, minimapR) || CheckCollisionRecs(bottomR, controlsR))) bottomR.y = minimapR.y - bh - 8;
  layout_menu();
  // si el campo con el cursor ya no está (se deseleccionó el hilo o la zona), se suelta
  if ((focus == FLD_LINK_LABEL && k != BOT_LINK) || (focus == FLD_ZONE_TITLE && k != BOT_ZONE)) focus = FLD_NONE;
  if ((focus == FLD_BOARD_NAME && menu != MENU_BOARDS) || (focus == FLD_URL && menu != MENU_ADD)) focus = FLD_NONE;
}

bool ui_mouse_over(void) {
  if (menu != MENU_NONE) return true;
  Vector2 m = GetMousePosition();
  return CheckCollisionPointRec(m, tb.all) || CheckCollisionPointRec(m, bottomR) || CheckCollisionPointRec(m, controlsR) ||
         CheckCollisionPointRec(m, minimapR);
}

bool ui_keyboard_taken(void) { return focus != FLD_NONE || menu != MENU_NONE; }

void ui_frame(void) {
  SetMouseCursor(view_cursor());
  // clic en el lienzo: los campos de la interfaz pierden el cursor
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !ui_mouse_over()) focus = FLD_NONE;
  if (IsKeyPressed(KEY_ESCAPE) && focus == FLD_SEARCH) focus = FLD_NONE;
  // clic fuera del menú: solo lo cierra (no llega ni a la barra ni al tablero)
  bool swallow = !menuOpenedNow && menu != MENU_NONE && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !CheckCollisionPointRec(GetMousePosition(), menuR);
  if (swallow) {
    close_menu();
    menu = MENU_SWALLOW;
  }
  toolbar();
  bottom();
  controls();
  minimap();
  if (menu == MENU_SWALLOW) menu = MENU_NONE;
  if (menuOpenedNow) {
    menuOpenedNow = false;
    return; // el menú se dibuja desde el fotograma siguiente
  }
  draw_menu();
}
