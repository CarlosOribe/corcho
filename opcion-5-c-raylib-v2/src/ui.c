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

#define MARGIN 15.0f
#define BAR_Y (MARGIN + 7)
#define BTN_H 30.0f

static const Theme *T(void) { return &THEMES[g_board.theme]; }
static Color fade(Color c, float a) { return (Color){c.r, c.g, c.b, (unsigned char)(c.a * a)}; }
static Font F(FontId id, int px) { return text_ui(id, px); }
static const Color INK = {17, 17, 17, 255};
static const Color MIDG = {127, 127, 127, 255};

static bool dark_ui(void) { return T()->uiFg.r + T()->uiFg.g + T()->uiFg.b > 384; }

static void rrect(Rectangle r, float radius, Color c) {
  float m = fminf(r.width, r.height);
  DrawRectangleRounded(r, fminf(1, 2 * radius / m), 10, c);
}
static void rrect_lines(Rectangle r, float radius, Color c) {
  float m = fminf(r.width, r.height);
  DrawRectangleRoundedLinesEx(r, fminf(1, 2 * radius / m), 10, 1, c);
}

static void panel(Rectangle r, float radius) {
  float strength = dark_ui() ? 0.07f : 0.025f;
  for (int k = 4; k >= 1; k--)
    rrect((Rectangle){r.x + 6 - k * 2, r.y + 4 + k, r.width - 12 + k * 4, r.height + k * 2}, radius + k * 2, fade(BLACK, strength));
  rrect(r, radius, T()->uiBg);
  rrect_lines(r, radius, T()->uiBorder);
}

static bool inMenu; // dibujando el menú (con un menú abierto, lo de debajo no recibe el ratón)
static bool menu_open(void);
static bool hovered(Rectangle r) { return (inMenu || !menu_open()) && CheckCollisionPointRec(GetMousePosition(), r); }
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
    rrect(r, 9, t->uiAccent);
    break;
  case B_SEGMENT_ON:
    rrect(r, 8, t->uiAccent);
    break;
  case B_SEGMENT:
  case B_GHOST:
    if (h && !disabled) rrect(r, 8, fade(MIDG, 0.18f));
    break;
  default:
    rrect(r, 9, fade(MIDG, 0.12f));
    rrect_lines(r, 9, h && !disabled ? t->uiAccent : t->uiBorder);
  }
}

static Color button_fg(BtnKind kind, bool disabled) {
  if (kind == B_PRIMARY || kind == B_SEGMENT_ON) return INK;
  return disabled ? fade(T()->uiFg, 0.35f) : T()->uiFg;
}

static bool button(Rectangle r, const char *s, BtnKind kind) {
  bool h = hovered(r);
  if (h) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
  button_bg(r, kind, h, false);
  label_center(r, kind == B_PRIMARY ? F_INTER_600 : F_INTER_500, 13, s, button_fg(kind, false));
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

static void sep(float x, float y) { DrawRectangleRec((Rectangle){x, y + 4, 1, 22}, T()->uiBorder); }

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
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && hovered(r)) {
    if (focus != id) {
      // primer clic: el cursor va al final (como en un navegador al entrar con el ratón)
      view_stop_editing();
      focus = id;
      focusTarget = s;
      fcaret = fanchor = (int)strlen(*s);
    } else {
      // ya tenía el foco: el cursor va donde se hizo clic (Shift amplía la selección)
      int at = text_index_at(f, 13, *s, GetMousePosition().x - (r.x + 10) + fscroll);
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
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) fcaret = text_index_at(f, 13, *s, GetMousePosition().x - (r.x + 10) + fscroll);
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
  rrect(r, 8, fade(MIDG, 0.12f));
  rrect_lines(r, 8, on ? t->uiAccent : t->uiBorder);
  BeginScissorMode((int)r.x + 6, (int)r.y, (int)r.width - 12, (int)r.height);
  float tx = r.x + 10, ty = r.y + (r.height - 13) / 2 - 1;
  // si no cabe, se desplaza para que el cursor se vea
  float cx = text_width(f, 13, *s, on ? fcaret : 0);
  if (on) fscroll = cx > r.width - 26 ? cx - (r.width - 26) : 0;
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

typedef enum { MENU_NONE, MENU_BOARDS, MENU_LINK, MENU_ADD, MENU_TAGS, MENU_OPTIONS, MENU_THEMES, MENU_SWALLOW } MenuKind;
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
    return 10 + 8 * ITEM_H + 12 + 20 + 34 + 10;
  case MENU_TAGS:
    return 10 + 26 + (ntags ? (ntags > 14 ? 14 : ntags) : 1) * ITEM_H + 10;
  case MENU_THEMES:
    return 10 + 26 + THEME_COUNT * ITEM_H + 10;
  case MENU_OPTIONS:
    return 10 + 8 * ITEM_H + 28 + 24 + ITEM_H + 10;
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
  if (current) rrect(r, 7, fade(t->uiAccent, 0.22f));
  else if (h) rrect(r, 7, fade(MIDG, 0.16f));
  text_draw_clip(F(current ? F_INTER_600 : F_INTER_500, 13), s, r.x + 10, r.y + (r.height - 13) / 2 - 1, 13, r.width - 20, t->uiFg);
  return h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static bool menu_icon_item(Rectangle r, IconId ic, const char *s, const char *note) {
  const Theme *t = T();
  bool h = hovered(r);
  if (h) {
    SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    rrect(r, 7, fade(MIDG, 0.16f));
  }
  icon_draw(ic, (Vector2){r.x + 18, r.y + r.height / 2}, 16, t->uiFg);
  label(F_INTER_500, 13, s, r.x + 36, r.y + (r.height - 13) / 2 - 1, t->uiFg);
  if (note) label(F_INTER_400, 11, note, r.x + r.width - 10 - tw(F_INTER_400, 11, note), r.y + (r.height - 11) / 2, t->uiMuted);
  return h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static void boards_menu(float x, float y, float w) {
  const Theme *t = T();
  menu_heading(x, &y, "ESTE TABLERO");
  if (text_field(FLD_BOARD_NAME, (Rectangle){x, y, w, 30}, &g_board.name, "Nombre del tablero", NULL)) app_rename_board(g_board.name);
  y += 36;
  menu_heading(x, &y, "TABLEROS");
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
  menu_heading(x, &y, "CARPETA DE TABLEROS");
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
              {IC_PHOTO, "Foto (polaroid)", NULL}, {IC_TASKS, "Lista de tareas", "- [ ]"}, {IC_CODE, "Código", "</>"},
              {IC_ZONE, "Zona", "agrupa"}, {IC_COPY, "Pegar", "Ctrl+V"}};
  for (int k = 0; k < 8; k++) {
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
      view_add_kind(K_CODE, "snippet.rs", "// Escribe código aquí\nfn main() {\n    println!(\"Hola Mundo\");\n}");
      break;
    case 6:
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
  label(F_INTER_600, 11, "ENLACE WEB (guarda título, texto e imagen)", x + 20, y + 6, t->uiMuted);
  y += 24;
  bool enter;
  text_field(FLD_URL, (Rectangle){x, y, w - 80, 30}, &urlInput, "https://…", &enter);
  bool go = button((Rectangle){x + w - 74, y, 74, 30}, "Añadir", B_PRIMARY);
  if (enter || go) add_web();
}

static void tags_menu(float x, float y, float w) {
  const Theme *t = T();
  menu_heading(x, &y, "FILTRAR POR ETIQUETA");
  if (!ntags) {
    label(F_INTER_400, 12, "Escribe #algo en una tarjeta.", x + 10, y + 8, t->uiMuted);
    return;
  }
  for (int k = 0; k < ntags && k < 14; k++) {
    char s[160], n[16];
    snprintf(s, sizeof s, "#%.150s", tags[k].tag);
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

static void themes_menu(float x, float y, float w) {
  const Theme *t = T();
  menu_heading(x, &y, "TEMA VISUAL");
  const char *subtitles[THEME_COUNT] = {
    "Corcho clásico",
    "Pizarra y tiza",
    "Papel minimalista",
    "Cyberpunk neón",
    "Diseño técnico blueprint",
    "Nórdico escandinavo",
    "Obsidiana ultra-dark",
    "Cuaderno cuadriculado"
  };
  for (int k = 0; k < THEME_COUNT; k++) {
    Rectangle r = {x, y, w, ITEM_H - 2};
    bool cur = g_board.theme == k;
    bool h = hovered(r);
    if (h) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    if (cur) rrect(r, 7, fade(t->uiAccent, 0.22f));
    else if (h) rrect(r, 7, fade(MIDG, 0.16f));

    DrawCircleV((Vector2){r.x + 16, r.y + r.height / 2}, 5.0f, THEMES[k].uiAccent);
    text_draw_clip(F(cur ? F_INTER_600 : F_INTER_500, 13), THEMES[k].name, r.x + 30, r.y + (r.height - 13) / 2 - 1, 13, 80, t->uiFg);
    label(F_INTER_400, 11, subtitles[k], r.x + 115, r.y + (r.height - 11) / 2, cur ? t->uiAccent : t->uiMuted);

    if (h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      app_set_theme(k);
      close_menu();
      return;
    }
    y += ITEM_H;
  }
}

static void options_menu(float x, float y, float w) {
  const Theme *t = T();
  menu_heading(x, &y, "ACCIONES DEL TABLERO");
  if (menu_icon_item((Rectangle){x, y, w, ITEM_H - 2}, IC_FIT, "Ajustar vista a todo", "Shift+1")) {
    close_menu();
    view_fit();
    return;
  }
  y += ITEM_H;
  if (menu_icon_item((Rectangle){x, y, w, ITEM_H - 2}, IC_NOTE, "Modo Boceto / Dibujo libre", "P")) {
    close_menu();
    view_toggle_draw_mode();
    return;
  }
  y += ITEM_H;
  if (menu_icon_item((Rectangle){x, y, w, ITEM_H - 2}, IC_FOCUS, "Modo Zen / Presentación", "F10")) {
    close_menu();
    app_toggle_zen();
    return;
  }
  y += ITEM_H;
  DrawRectangleRec((Rectangle){x, y + 4, w, 1}, t->uiBorder);
  y += 10;
  menu_heading(x, &y, "EXPORTAR TABLERO");
  if (menu_icon_item((Rectangle){x, y, w, ITEM_H - 2}, IC_PHOTO, "Exportar imagen (PNG)", "Captura")) {
    close_menu();
    app_export_png();
    return;
  }
  y += ITEM_H;
  if (menu_icon_item((Rectangle){x, y, w, ITEM_H - 2}, IC_NOTE, "Exportar a Markdown", ".md")) {
    close_menu();
    app_export_markdown();
    return;
  }
  y += ITEM_H;
  if (menu_icon_item((Rectangle){x, y, w, ITEM_H - 2}, IC_BOARD, "Exportar a JSON Canvas", ".canvas")) {
    close_menu();
    app_export_json_canvas();
    return;
  }
  y += ITEM_H;
  DrawRectangleRec((Rectangle){x, y + 4, w, 1}, t->uiBorder);
  y += 10;
  menu_heading(x, &y, "UTILIDADES");
  if (menu_icon_item((Rectangle){x, y, w, ITEM_H - 2}, IC_PLUS, "Añadir +1000 ideas", "Prueba")) {
    close_menu();
    app_stress();
    return;
  }
  y += ITEM_H;
  bool isArmed = GetTime() - clearArmed < 3;
  Rectangle d = {x, y, w, ITEM_H - 2};
  if (isArmed) {
    if (menu_icon_item(d, IC_TRASH, "Confirmar: ¿Vaciar?", "Ctrl+Z deshace")) {
      close_menu();
      app_clear();
      clearArmed = -100;
      return;
    }
  } else {
    if (menu_icon_item(d, IC_TRASH, "Vaciar todo el tablero…", NULL)) {
      clearArmed = GetTime();
      return;
    }
  }
  y += ITEM_H + 4;
  DrawRectangleRec((Rectangle){x, y + 4, w, 1}, t->uiBorder);
  y += 10;
  menu_heading(x, &y, "CARPETA LOCAL");
  text_draw_clip(F(F_INTER_400, 11), plat_vault_dir(), x, y + 4, 11, w, t->uiMuted);
  y += 24;
  if (menu_icon_item((Rectangle){x, y, w, ITEM_H - 2}, IC_FOLDER, "Cambiar carpeta…", NULL)) {
    close_menu();
    app_choose_vault();
    return;
  }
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
  panel(menuR, 12);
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
  case MENU_OPTIONS:
    options_menu(x, y, w);
    break;
  case MENU_THEMES:
    themes_menu(x, y, w);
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
  Rectangle leftPanel, centerPanel, rightPanel;
  Rectangle brand, back, board, undo, redo, add, more, search, tag, focus, drawMode, themeSelector, options;
  float sep[3];
  Rectangle all;
} Toolbar;
static Toolbar tb;
static Rectangle statsR, bottomR, controlsR, minimapR;

static bool text_contains_ic(const char *haystack, const char *needle) {
  if (!needle || !needle[0]) return true;
  if (!haystack || !haystack[0]) return false;
  // misma regla que el buscador del tablero: sin distinguir mayúsculas, también Á/á y Ñ/ñ
  // shortcut: solo mira los primeros 4 KB de cada nota; basta para títulos y notas normales
  char h[4096], n[256];
  lower_copy(h, haystack, sizeof h);
  lower_copy(n, needle, sizeof n);
  return strstr(h, n) != NULL;
}

static bool paletteOpen = false;
static char paletteQuery[128] = "";
static int paletteSel = 0;

static const char *board_label(void) { return g_board.name && g_board.name[0] ? g_board.name : "Sin nombre"; }

static float clip_w(FontId f, int px, const char *s, float max) { return fminf(max, tw(f, px, s)); }

static void layout_toolbar(void) {
  float sw = (float)GetScreenWidth();
  float y = BAR_Y, h = BTN_H;

  // --- 1. Panel Izquierdo ---
  float lx = MARGIN + 14;
  float bw = tw(F_CAVEAT_700, 24, "Corcho") + 20;
  tb.brand = (Rectangle){lx, y, bw, h};
  lx += bw + 8;
  if (g_ntrail) {
    float w = 28 + clip_w(F_INTER_500, 13, g_trail[g_ntrail - 1].name, 120) + 12;
    tb.back = (Rectangle){lx, y, w, h};
    lx += w + 6;
  } else tb.back = (Rectangle){0};
  float w = 28 + clip_w(F_INTER_600, 13, board_label(), 160) + 26;
  tb.board = (Rectangle){lx, y, w, h};
  lx += w + 8;
  tb.sep[0] = lx;
  lx += 9;
  tb.undo = (Rectangle){lx, y, h, h};
  lx += h + 3;
  tb.redo = (Rectangle){lx, y, h, h};
  lx += h + 10;
  tb.leftPanel = (Rectangle){MARGIN, MARGIN, lx - MARGIN, 44};

  // --- 3. Panel Derecho ---
  float addW = tw(F_INTER_600, 13, "+ Idea") + 18;
  float tagW = view_tag() ? (clip_w(F_INTER_600, 13, view_tag(), 100) + 40) : h;
  float themeBtnW = tw(F_INTER_500, 13, THEMES[g_board.theme].name) + 46;
  float rw = 12 + addW + 1 + 22 + 6 + tagW + 4 + h + 4 + h + 8 + 1 + 8 + themeBtnW + 8 + 1 + 8 + h + 12;
  float rx = sw - MARGIN - rw;
  tb.rightPanel = (Rectangle){rx, MARGIN, rw, 44};

  float curRx = rx + 12;
  tb.add = (Rectangle){curRx, y, addW, h};
  curRx += addW + 1;
  tb.more = (Rectangle){curRx, y, 22, h};
  curRx += 22 + 6;
  tb.tag = (Rectangle){curRx, y, tagW, h};
  curRx += tagW + 4;
  tb.focus = (Rectangle){curRx, y, h, h};
  curRx += h + 4;
  tb.drawMode = (Rectangle){curRx, y, h, h};
  curRx += h + 8;
  tb.sep[1] = curRx;
  curRx += 9;
  tb.themeSelector = (Rectangle){curRx, y, themeBtnW, h};
  curRx += themeBtnW + 8;
  tb.sep[2] = curRx;
  curRx += 9;
  tb.options = (Rectangle){curRx, y, h, h};

  // --- 2. Panel Central (Buscador / Omnibox) ---
  float centerAvailLeft = tb.leftPanel.x + tb.leftPanel.width + 16;
  float centerAvailRight = tb.rightPanel.x - 16;
  float maxCenterW = 320.0f;
  float centerW = fminf(maxCenterW, centerAvailRight - centerAvailLeft);
  if (centerW > 150.0f) {
    float cx = roundf((sw - centerW) / 2);
    if (cx < centerAvailLeft) cx = centerAvailLeft;
    tb.centerPanel = (Rectangle){cx, MARGIN, centerW, 44};
    tb.search = (Rectangle){cx + 8, y, centerW - 16, h};
  } else {
    tb.centerPanel = (Rectangle){0};
    tb.search = (Rectangle){0};
  }

  tb.all = (Rectangle){0, 0, sw, 56};
}

static void toolbar(void) {
  const Theme *t = T();

  // 1. Panel Izquierdo
  panel(tb.leftPanel, 14);
  label(F_CAVEAT_700, 24, "Corcho", tb.brand.x, tb.brand.y + 2, t->uiFg);
  DrawCircleV((Vector2){tb.brand.x + tw(F_CAVEAT_700, 24, "Corcho") + 8, tb.brand.y + BTN_H / 2}, 3.5f, (Color){34, 197, 94, 255});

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
    bool h = hovered(tb.board);
    if (h) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    button_bg(tb.board, B_NORMAL, h, false);
    icon_draw(IC_BOARD, (Vector2){tb.board.x + 15, tb.board.y + BTN_H / 2}, 15, t->uiFg);
    text_draw_clip(F(F_INTER_600, 13), board_label(), tb.board.x + 28, tb.board.y + 7, 13, 160, t->uiFg);
    icon_draw(IC_CHEVRON, (Vector2){tb.board.x + tb.board.width - 14, tb.board.y + BTN_H / 2 + 1}, 14, t->uiMuted);
    if (h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      if (menu == MENU_BOARDS) close_menu();
      else open_menu(MENU_BOARDS, (Vector2){tb.board.x, tb.board.y + BTN_H + 12});
    }
  }
  sep(tb.sep[0], BAR_Y);
  if (icon_button(tb.undo, IC_UNDO, B_GHOST, !app_can_undo())) app_undo();
  if (icon_button(tb.redo, IC_REDO, B_GHOST, !app_can_redo())) app_redo();

  // 2. Panel Central (Omnibox / Paleta)
  if (tb.centerPanel.width > 0) {
    panel(tb.centerPanel, 14);
    bool h = hovered(tb.search);
    if (h) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    rrect(tb.search, 9, fade(MIDG, h ? 0.18f : 0.12f));
    rrect_lines(tb.search, 9, h ? t->uiAccent : t->uiBorder);
    icon_draw(IC_SEARCH, (Vector2){tb.search.x + 14, tb.search.y + BTN_H / 2}, 14, h ? t->uiAccent : t->uiMuted);
    const char *ph = "Buscar o presionar Ctrl+K…";
    label(F_INTER_400, 12, ph, tb.search.x + 28, tb.search.y + 8, t->uiMuted);
    const char *chip = "Ctrl K";
    float cw = tw(F_INTER_500, 11, chip) + 10;
    Rectangle cr = {tb.search.x + tb.search.width - cw - 6, tb.search.y + 5, cw, 20};
    rrect(cr, 4, fade(MIDG, 0.2f));
    rrect_lines(cr, 4, fade(t->uiBorder, 0.6f));
    label_center(cr, F_INTER_500, 11, chip, t->uiMuted);

    if (h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      paletteOpen = true;
      paletteQuery[0] = 0;
      paletteSel = 0;
    }
  }

  // 3. Panel Derecho
  panel(tb.rightPanel, 14);
  if (button(tb.add, "+ Idea", B_PRIMARY)) app_add_idea_center();
  if (icon_button(tb.more, IC_CHEVRON, B_PRIMARY, false)) {
    if (menu == MENU_ADD) close_menu();
    else open_menu(MENU_ADD, (Vector2){tb.add.x, tb.add.y + BTN_H + 12});
  }

  if (view_tag()) {
    char s[160];
    snprintf(s, sizeof s, "#%s", view_tag());
    bool h = hovered(tb.tag);
    if (h) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    rrect(tb.tag, 9, t->uiAccent);
    text_draw_clip(F(F_INTER_600, 13), s, tb.tag.x + 10, tb.tag.y + 7, 13, 110, INK);
    label(F_INTER_600, 14, "×", tb.tag.x + tb.tag.width - 18, tb.tag.y + 6, INK);
    if (h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) view_set_tag(NULL);
  } else {
    bool on = menu == MENU_TAGS;
    if (button(tb.tag, "#", on ? B_SEGMENT_ON : B_GHOST)) {
      if (on) close_menu();
      else open_menu(MENU_TAGS, (Vector2){tb.tag.x, tb.tag.y + BTN_H + 12});
    }
  }
  if (icon_button(tb.focus, IC_FOCUS, view_focus() ? B_SEGMENT_ON : B_GHOST, false)) view_toggle_focus();
  if (icon_button(tb.drawMode, IC_NOTE, view_is_drawing() ? B_SEGMENT_ON : B_GHOST, false)) view_toggle_draw_mode();

  sep(tb.sep[1], BAR_Y);
  {
    bool hTheme = hovered(tb.themeSelector);
    if (hTheme) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    button_bg(tb.themeSelector, B_NORMAL, hTheme, false);
    DrawCircleV((Vector2){tb.themeSelector.x + 14, tb.themeSelector.y + BTN_H / 2}, 4.5f, t->uiAccent);
    text_draw_clip(F(F_INTER_500, 13), THEMES[g_board.theme].name, tb.themeSelector.x + 25, tb.themeSelector.y + 7, 13, tb.themeSelector.width - 38, t->uiFg);
    icon_draw(IC_CHEVRON, (Vector2){tb.themeSelector.x + tb.themeSelector.width - 12, tb.themeSelector.y + BTN_H / 2 + 1}, 12, t->uiMuted);
    if (hTheme && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      if (menu == MENU_THEMES) close_menu();
      else open_menu(MENU_THEMES, (Vector2){tb.themeSelector.x - 30, tb.themeSelector.y + BTN_H + 12});
    }
  }

  sep(tb.sep[2], BAR_Y);
  if (icon_button(tb.options, IC_MORE, menu == MENU_OPTIONS ? B_SEGMENT_ON : B_GHOST, false)) {
    if (menu == MENU_OPTIONS) close_menu();
    else open_menu(MENU_OPTIONS, (Vector2){tb.options.x - 180, tb.options.y + BTN_H + 12});
  }

  // Consejos al pasar el ratón
  struct {
    Rectangle r;
    const char *tip;
  } tips[] = {{tb.undo, "Deshacer (Ctrl+Z)"},
              {tb.redo, "Rehacer (Ctrl+Shift+Z)"},
              {tb.more, "Otros tipos: mini, título, foto, tareas, código, zona…"},
              {tb.tag, "Filtrar por etiqueta"},
              {tb.focus, "Enfocar: atenúa lo no conectado (F)"},
              {tb.drawMode, "Modo boceto / lápiz (P)"},
              {tb.themeSelector, "Cambiar tema visual"},
              {tb.options, "Opciones y utilidades del tablero"},
              {tb.board, "Tableros"}};
  for (size_t k = 0; k < sizeof tips / sizeof *tips; k++) {
    if (!hovered(tips[k].r) || menu != MENU_NONE) continue;
    float w = tw(F_INTER_500, 12, tips[k].tip) + 16;
    Rectangle r = {fminf(tips[k].r.x, GetScreenWidth() - w - 8), tb.all.y + tb.all.height + 6, w, 24};
    rrect(r, 6, fade(BLACK, 0.85f));
    label(F_INTER_500, 12, tips[k].tip, r.x + 8, r.y + 5, WHITE);
  }
}

// ---------------------------------------------------------------------------
// Barra de abajo: editor del hilo, de la zona, selección múltiple o consejos
// ---------------------------------------------------------------------------

typedef enum { BOT_HINT, BOT_LINK, BOT_ZONE, BOT_SELECTION, BOT_DRAW } BottomKind;
static BottomKind bottomKind(void) {
  if (view_is_drawing()) return BOT_DRAW;
  Idea **s;
  if (view_selected_link() >= 0 && view_selected_link() < g_board.nl) return BOT_LINK;
  if (view_selected_group()) return BOT_ZONE;
  if (view_selection(&s) > 1) return BOT_SELECTION;
  return BOT_HINT;
}

static const char *HINT[] = {"*Doble clic", ": idea · ", "*Chincheta", ": unir · ", "*Shift+arrastrar", ": seleccionar varias · ",
                             "*Ctrl+C/V/D", ": copiar/pegar/duplicar · ", "*[[idea]]", " enlaza · ", "*#etiqueta", ""};
#define NHINT (sizeof HINT / sizeof *HINT)

static float kind_btn_w(int k) { return tw(F_INTER_500, 12, LINK_NAMES[k]) + 26 + (LINK_ARROW[k] ? 14 : 0); }

static float bottom_width(BottomKind k) {
  switch (k) {
  case BOT_DRAW:
    return 8 + 78 + 4 + 90 + 10 + 3 * 57 + 10 + COLOR_COUNT * 22 + 10 + 54 + 8;
  case BOT_LINK: {
    float w = 8;
    for (int q = 0; q < LINK_KIND_COUNT; q++) w += kind_btn_w(q) + 3;
    return w + 10 + 170 + 6 + 30 + 6 + icon_text_w("Cortar") + 8;
  }
  case BOT_ZONE:
    return 14 + tw(F_INTER_600, 13, "Zona") + 10 + 180 + 10 + COLOR_COUNT * 22 + 10 + icon_text_w("Auto-organizar") + 6 + icon_text_w("Quitar zona") + 8;
  case BOT_SELECTION: {
    char s[40];
    Idea **v;
    snprintf(s, sizeof s, "%d seleccionadas", view_selection(&v));
    return 14 + tw(F_INTER_600, 13, s) + 12 + COLOR_COUNT * 22 + 10 + icon_text_w("Duplicar") + 6 + icon_text_w("Agrupar en zona") + 6 + 64 +
           icon_text_w("Borrar") + 8;
  }
  default: {
    float w = 0;
    for (size_t q = 0; q < NHINT; q++) {
      bool bold = HINT[q][0] == '*';
      w += tw(bold ? F_INTER_600 : F_INTER_400, 12, HINT[q] + bold);
    }
    return w + 24;
  }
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
    if (on) rrect(b, 8, fade(t->kinds[q], 0.9f));
    else if (h) rrect(b, 8, fade(MIDG, 0.18f));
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
  if (icon_text_button((Rectangle){x, y, icon_text_w("Auto-organizar"), 30}, IC_FIT, "Auto-organizar", B_NORMAL)) {
    view_group_auto_layout(g);
  }
  x += icon_text_w("Auto-organizar") + 6;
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
  if (button((Rectangle){x, y, 58, 30}, "Sello", B_NORMAL)) {
    for (int q = 0; q < n; q++) v[q]->badge = (v[q]->badge + 1) % BADGE_COUNT;
    app_changed();
  }
  x += 64;
  if (icon_text_button((Rectangle){x, y, icon_text_w("Agrupar en zona"), 30}, IC_ZONE, "Agrupar en zona", B_NORMAL)) view_group_selection();
  x += icon_text_w("Agrupar en zona") + 6;
  if (icon_text_button((Rectangle){x, y, icon_text_w("Borrar"), 30}, IC_TRASH, "Borrar", B_NORMAL)) view_delete_selected();
}

static void draw_bar(Rectangle r) {
  const Theme *t = T();
  float x = r.x + 8, y = r.y + 7;
  bool isEraser = view_is_eraser();

  // Herramienta Lápiz
  Rectangle bPen = {x, y, 78, 30};
  if (button(bPen, "Lápiz", !isEraser ? B_SEGMENT_ON : B_NORMAL)) {
    if (isEraser) view_toggle_eraser();
  }
  x += 78 + 4;

  // Herramienta Borrador
  Rectangle bEra = {x, y, 90, 30};
  if (button(bEra, "Goma (E)", isEraser ? B_SEGMENT_ON : B_NORMAL)) {
    if (!isEraser) view_toggle_eraser();
  }
  x += 90 + 6;

  sep(x + 2, y);
  x += 10;

  // Grosores: 1.5, 3.0, 6.0
  float curW = view_get_draw_width();
  struct { const char *lbl; float val; } widths[] = {
    {"Fino", 1.5f},
    {"Medio", 3.0f},
    {"Grueso", 6.0f}
  };
  for (int i = 0; i < 3; i++) {
    Rectangle bw = {x, y, 54, 30};
    bool active = fabsf(curW - widths[i].val) < 0.2f;
    if (button(bw, widths[i].lbl, active ? B_SEGMENT_ON : B_NORMAL)) {
      view_set_draw_width(widths[i].val);
    }
    x += 54 + 3;
  }

  sep(x + 2, y);
  x += 10;

  // Paleta de colores
  int curColor = view_get_draw_color();
  for (int k = 0; k < COLOR_COUNT; k++) {
    Vector2 c = {x + 11, y + 15};
    swatch(c, k, 8.5f);
    if (k == curColor) {
      DrawCircleLines((int)c.x, (int)c.y, 11.0f, t->uiAccent);
    }
    if (Vector2Distance(GetMousePosition(), c) < 10) {
      SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
      if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) view_set_draw_color(k);
    }
    x += 22;
  }

  sep(x + 2, y);
  x += 10;

  // Salir del modo dibujo
  Rectangle bExit = {x, y, 54, 30};
  if (button(bExit, "Salir", B_PRIMARY)) {
    view_toggle_draw_mode();
  }
}

static void hint_bar(Rectangle r) {
  const Theme *t = T();
  float x = r.x + 12;
  for (size_t k = 0; k < NHINT; k++) {
    bool bold = HINT[k][0] == '*';
    const char *s = HINT[k] + bold;
    FontId id = bold ? F_INTER_600 : F_INTER_400;
    label(id, 12, s, x, r.y + 9, bold ? t->uiFg : t->uiMuted);
    x += tw(id, 12, s);
  }
}

static void bottom(void) {
  BottomKind k = bottomKind();
  if (k == BOT_HINT) {
    rrect(bottomR, 10, T()->uiBg);
    rrect_lines(bottomR, 10, T()->uiBorder);
    hint_bar(bottomR);
    return;
  }
  panel(bottomR, 14);
  if (k == BOT_DRAW) draw_bar(bottomR);
  else if (k == BOT_LINK) link_bar(bottomR);
  else if (k == BOT_ZONE) zone_bar(bottomR);
  else selection_bar(bottomR);
}

// ---------------------------------------------------------------------------
// Estadísticas, zoom y minimapa
// ---------------------------------------------------------------------------

static void stats(void) {
  const Theme *t = T();
  char l1[128];
  snprintf(l1, sizeof l1, "%d ideas · %d hilos", g_board.n, g_board.nl);
  Font f = F(F_INTER_500, 11);
  float tw_ = text_width(f, 11, l1, (int)strlen(l1));
  statsR = (Rectangle){MARGIN, GetScreenHeight() - MARGIN - 26, tw_ + 22, 26};
  rrect(statsR, 8, t->uiBg);
  rrect_lines(statsR, 8, t->uiBorder);
  text_draw(f, l1, (int)strlen(l1), statsR.x + 11, statsR.y + 7, 11, t->uiMuted);
  if (hovered(statsR)) {
    char tip[256];
    snprintf(tip, sizeof tip, "%s · %d fps", plat_vault_dir(), GetFPS());
    float tw2 = text_width(f, 11, tip, (int)strlen(tip)) + 16;
    Rectangle tr = {statsR.x, statsR.y - 28, tw2, 22};
    rrect(tr, 6, fade(BLACK, 0.88f));
    text_draw(f, tip, (int)strlen(tip), tr.x + 8, tr.y + 5, 11, WHITE);
  }
}

static void controls(void) {
  const Theme *t = T();
  rrect(controlsR, 10, t->uiBg);
  rrect_lines(controlsR, 10, t->uiBorder);
  Vector2 center = {GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f};

  float w = controlsR.width / 4.0f;
  for (int k = 0; k < 4; k++) {
    Rectangle b = {controlsR.x + k * w, controlsR.y, w, controlsR.height};
    bool h = hovered(b);
    if (h) {
      rrect(b, 8, fade(MIDG, 0.15f));
      SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    }
    if (k > 0) DrawRectangleRec((Rectangle){b.x, b.y + 4, 1, b.height - 8}, t->uiBorder);
    Color c = t->uiFg;
    float cx = b.x + w / 2, cy = b.y + controlsR.height / 2;
    if (k == 0) icon_draw(IC_MINUS, (Vector2){cx, cy}, 14, c);
    else if (k == 1) {
      char pct[16];
      snprintf(pct, sizeof pct, "%d%%", (int)roundf(view_zoom() * 100));
      label_center(b, F_INTER_600, 11, pct, c);
    } else if (k == 2) icon_draw(IC_PLUS, (Vector2){cx, cy}, 14, c);
    else icon_draw(IC_FIT, (Vector2){cx, cy}, 14, c);

    if (h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      if (k == 0) view_zoom_at(1 / 1.25f, center);
      else if (k == 1) {
        float factor = 1.0f / view_zoom();
        view_zoom_at(factor, center);
      }
      else if (k == 2) view_zoom_at(1.25f, center);
      else view_fit();
    }
  }
}

static void draw_palette(void) {
  if (!paletteOpen) return;
  float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
  const Theme *t = T();

  DrawRectangle(0, 0, (int)sw, (int)sh, fade(BLACK, 0.65f));

  float pw = fminf(560.0f, sw - 40.0f);
  float ph = fminf(430.0f, sh - 80.0f);
  Rectangle r = {roundf((sw - pw) / 2), roundf(sh * 0.15f), pw, ph};

  for (int k = 6; k >= 1; k--)
    rrect((Rectangle){r.x - k * 1.5f, r.y - k * 1.5f, r.width + k * 3, r.height + k * 3}, 14 + k, fade(BLACK, 0.08f));
  rrect(r, 14, t->uiBg);
  rrect_lines(r, 14, t->uiAccent);

  Rectangle sr = {r.x + 14, r.y + 12, r.width - 28, 38};
  rrect(sr, 9, fade(MIDG, 0.14f));
  icon_draw(IC_SEARCH, (Vector2){sr.x + 18, sr.y + sr.height / 2}, 16, t->uiAccent);

  int key = text_next_char();
  while (key > 0) {
    int nb = 0;
    const char *u = CodepointToUTF8(key, &nb);
    size_t len = strlen(paletteQuery);
    if (key >= 32 && len + (size_t)nb < sizeof(paletteQuery)) {
      memcpy(paletteQuery + len, u, (size_t)nb);
      paletteQuery[len + nb] = 0;
      paletteSel = 0;
    }
    key = text_next_char();
  }
  if (IsKeyPressed(KEY_BACKSPACE)) {
    size_t len = strlen(paletteQuery);
    if (len > 0) {
      paletteQuery[utf8_prev(paletteQuery, (int)len)] = 0;
      paletteSel = 0;
    }
  }
  view_set_query(paletteQuery);

  Font f = F(F_INTER_500, 14);
  if (paletteQuery[0]) {
    text_draw(f, paletteQuery, (int)strlen(paletteQuery), sr.x + 36, sr.y + 11, 14, t->uiFg);
  } else {
    text_draw(f, "Buscar ideas o ejecutar comandos...", (int)strlen("Buscar ideas o ejecutar comandos..."), sr.x + 36, sr.y + 11, 14, t->uiMuted);
  }
  if (fmod(GetTime(), 1.0) < 0.55) {
    float qx = sr.x + 36 + (paletteQuery[0] ? text_width(f, 14, paletteQuery, (int)strlen(paletteQuery)) : 0);
    DrawRectangleRec((Rectangle){qx, sr.y + 10, 1.5f, 18}, t->uiAccent);
  }
  const char *escTip = "ESC";
  float ew = tw(F_INTER_500, 11, escTip) + 12;
  Rectangle er = {sr.x + sr.width - ew - 6, sr.y + 9, ew, 20};
  rrect(er, 5, fade(MIDG, 0.2f));
  label_center(er, F_INTER_500, 11, escTip, t->uiMuted);

  float sepY = r.y + 60;
  DrawRectangleRec((Rectangle){r.x, sepY, r.width, 1}, t->uiBorder);

  typedef struct {
    int type; // 0: idea, 1: board, 2: action
    char title[128];
    char subtitle[128];
    void *target;
    int actionId;
  } PaletteItem;

  PaletteItem items[50];
  int nitems = 0;

  for (int k = 0; k < g_board.n && nitems < 20; k++) {
    Idea *i = g_board.ideas[k];
    const char *t1 = i->title[0] ? i->title : (i->body[0] ? i->body : "Idea sin título");
    if (!paletteQuery[0] || text_contains_ic(i->title, paletteQuery) || text_contains_ic(i->body, paletteQuery)) {
      items[nitems].type = 0;
      snprintf(items[nitems].title, 128, "%s", t1);
      snprintf(items[nitems].subtitle, 128, "Idea · %s", KIND_NAMES[i->kind]);
      items[nitems].target = i;
      nitems++;
    }
  }

  for (int k = 0; k < g_nboards && nitems < 30; k++) {
    BoardMeta *b = &g_boards[k];
    if (strcmp(b->id, g_board.id) != 0) {
      if (!paletteQuery[0] || text_contains_ic(b->name, paletteQuery)) {
        items[nitems].type = 1;
        snprintf(items[nitems].title, 128, "Cambiar a: %s", b->name[0] ? b->name : "Sin nombre");
        snprintf(items[nitems].subtitle, 128, "Tablero");
        items[nitems].target = b;
        nitems++;
      }
    }
  }

  struct { const char *name, *sub; int id; } cmds[] = {
    {"Crear Nota", "Acción", 1},
    {"Crear Tarjeta de Código", "Acción", 2},
    {"Crear Lista de Tareas", "Acción", 3},
    {"Crear Foto (Polaroid)", "Acción", 4},
    {"Crear Zona", "Acción", 5},
    {"Ajustar vista a todo (Fit View)", "Vista", 6},
    {"Modo Boceto / Dibujo libre (P)", "Herramienta", 21},
    {"Modo Zen / Presentación (F10)", "Vista", 22},
    {"Tema: Corcho", "Tema", 7},
    {"Tema: Pizarra", "Tema", 8},
    {"Tema: Papel", "Tema", 9},
    {"Tema: Neón", "Tema", 10},
    {"Tema: Blueprint", "Tema", 14},
    {"Tema: Nórdico", "Tema", 15},
    {"Tema: Obsidiana", "Tema", 16},
    {"Tema: Cuaderno", "Tema", 17},
    {"Exportar imagen PNG", "Exportar", 18},
    {"Exportar a Markdown (.md)", "Exportar", 19},
    {"Exportar a JSON Canvas (.canvas)", "Exportar", 20},
    {"Añadir +1000 ideas", "Prueba", 11},
    {"Vaciar tablero", "Peligro", 12},
    {"Cambiar carpeta local…", "Bóveda", 13},
  };
  for (size_t c = 0; c < sizeof cmds / sizeof *cmds && nitems < 50; c++) {
    if (!paletteQuery[0] || text_contains_ic(cmds[c].name, paletteQuery)) {
      items[nitems].type = 2;
      snprintf(items[nitems].title, 128, "%s", cmds[c].name);
      snprintf(items[nitems].subtitle, 128, "%s", cmds[c].sub);
      items[nitems].actionId = cmds[c].id;
      nitems++;
    }
  }

  if (IsKeyPressed(KEY_DOWN)) {
    paletteSel++;
    if (paletteSel >= nitems) paletteSel = 0;
  }
  if (IsKeyPressed(KEY_UP)) {
    paletteSel--;
    if (paletteSel < 0) paletteSel = nitems > 0 ? nitems - 1 : 0;
  }

  float itemY = sepY + 8;
  int maxVisible = (int)((r.height - 100) / 34);
  int startIdx = 0;
  if (paletteSel >= maxVisible) startIdx = paletteSel - maxVisible + 1;

  for (int k = startIdx; k < nitems && (k - startIdx) < maxVisible; k++) {
    Rectangle ir = {r.x + 8, itemY, r.width - 16, 32};
    bool h = hovered(ir);
    if (h && (GetMouseDelta().x != 0 || GetMouseDelta().y != 0)) paletteSel = k;
    bool isSel = (k == paletteSel);

    if (isSel) {
      rrect(ir, 8, fade(t->uiAccent, 0.22f));
      rrect_lines(ir, 8, fade(t->uiAccent, 0.8f));
      if (h) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    }

    IconId ic = items[k].type == 0 ? IC_NOTE : (items[k].type == 1 ? IC_BOARD : IC_PLUS);
    if (items[k].type == 2 && items[k].actionId == 2) ic = IC_CODE;
    if (items[k].type == 2 && items[k].actionId == 6) ic = IC_FIT;
    if (items[k].type == 2 && items[k].actionId == 12) ic = IC_TRASH;
    if (items[k].type == 2 && items[k].actionId == 13) ic = IC_FOLDER;

    icon_draw(ic, (Vector2){ir.x + 16, ir.y + 16}, 15, isSel ? t->uiAccent : t->uiMuted);
    text_draw_clip(F(isSel ? F_INTER_600 : F_INTER_500, 13), items[k].title, ir.x + 36, ir.y + 8, 13, ir.width - 140, t->uiFg);
    text_draw_clip(F(F_INTER_400, 11), items[k].subtitle, ir.x + ir.width - 100, ir.y + 9, 11, 90, isSel ? t->uiAccent : t->uiMuted);

    if ((isSel && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))) || (h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))) {
      paletteOpen = false;
      view_set_query("");
      if (items[k].type == 0) {
        view_go_to((Idea *)items[k].target);
      } else if (items[k].type == 1) {
        BoardMeta *b = (BoardMeta *)items[k].target;
        app_open_board(b->id, false);
      } else if (items[k].type == 2) {
        switch (items[k].actionId) {
        case 1: view_add_kind(K_NOTA, NULL, ""); break;
        case 2: view_add_kind(K_CODE, "snippet.rs", "// Código\nfn main() {}"); break;
        case 3: view_add_kind(K_NOTA, "Tareas", "- [ ] Primera tarea\n- [ ] Segunda tarea"); break;
        case 4: view_add_kind(K_FOTO, "", ""); break;
        case 5: view_add_zone(); break;
        case 6: view_fit(); break;
        case 7: app_set_theme(0); break;
        case 8: app_set_theme(1); break;
        case 9: app_set_theme(2); break;
        case 10: app_set_theme(3); break;
        case 11: app_stress(); break;
        case 12: app_clear(); break;
        case 13: app_choose_vault(); break;
        case 14: app_set_theme(4); break;
        case 15: app_set_theme(5); break;
        case 16: app_set_theme(6); break;
        case 17: app_set_theme(7); break;
        case 18: app_export_png(); break;
        case 19: app_export_markdown(); break;
        case 20: app_export_json_canvas(); break;
        case 21: view_toggle_draw_mode(); break;
        case 22: app_toggle_zen(); break;
        }
      }
      return;
    }
    itemY += 34;
  }

  float footY = r.y + r.height - 28;
  DrawRectangleRec((Rectangle){r.x, footY - 4, r.width, 1}, t->uiBorder);
  label(F_INTER_400, 11, "Usa ↑ ↓ para navegar · Enter para elegir · ESC para salir", r.x + 14, footY + 4, t->uiMuted);
}

static void minimap(void) {
  const Theme *t = T();
  Rectangle r = minimapR;
  rrect(r, 12, t->uiBg);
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
    DrawRectangleRec((Rectangle){ox + (i->x - x0) * s, oy + (i->y - y0) * s, fmaxf(1, idea_width(i) * s), fmaxf(1, i->h * s)}, t->uiAccent);
  }
  Rectangle v = {ox + (vis.x - x0) * s, oy + (vis.y - y0) * s, vis.width * s, vis.height * s};
  Color mask = fade(BLACK, dark_ui() ? 0.35f : 0.07f);
  DrawRectangleRec((Rectangle){r.x, r.y, r.width, v.y - r.y}, mask);
  DrawRectangleRec((Rectangle){r.x, v.y + v.height, r.width, r.y + r.height - v.y - v.height}, mask);
  DrawRectangleRec((Rectangle){r.x, v.y, v.x - r.x, v.height}, mask);
  DrawRectangleRec((Rectangle){v.x + v.width, v.y, r.x + r.width - v.x - v.width, v.height}, mask);
  EndScissorMode();
  rrect_lines(r, 12, t->uiBorder);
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
  float bw = bottom_width(k), bh = k == BOT_HINT ? 31 : 44;
  bottomR = (Rectangle){roundf(sw / 2 - bw / 2), sh - MARGIN - bh, bw, bh};
  minimapR = (Rectangle){sw - MARGIN - 180, sh - MARGIN - 32 - 10 - 130, 180, 130};
  controlsR = (Rectangle){sw - MARGIN - 180, sh - MARGIN - 32, 180, 32};
  layout_menu();
  // si el campo con el cursor ya no está (se deseleccionó el hilo o la zona), se suelta
  if ((focus == FLD_LINK_LABEL && k != BOT_LINK) || (focus == FLD_ZONE_TITLE && k != BOT_ZONE)) focus = FLD_NONE;
  if ((focus == FLD_BOARD_NAME && menu != MENU_BOARDS) || (focus == FLD_URL && menu != MENU_ADD)) focus = FLD_NONE;
}

bool ui_mouse_over(void) {
  if (g_zenMode) return false;
  if (paletteOpen) return true;
  if (menu != MENU_NONE) return true;
  Vector2 m = GetMousePosition();
  return CheckCollisionPointRec(m, tb.leftPanel) ||
         (tb.centerPanel.width > 0 && CheckCollisionPointRec(m, tb.centerPanel)) ||
         CheckCollisionPointRec(m, tb.rightPanel) || CheckCollisionPointRec(m, statsR) ||
         CheckCollisionPointRec(m, bottomR) || CheckCollisionPointRec(m, controlsR) ||
         CheckCollisionPointRec(m, minimapR);
}

bool ui_keyboard_taken(void) { return paletteOpen || focus != FLD_NONE || menu != MENU_NONE; }

void ui_frame(void) {
  if (g_zenMode) {
    float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
    const char *zenTxt = "Modo Zen  ·  Espacio / Flechas: Navegar  ·  Esc / F10: Salir";
    float zw = tw(F_INTER_500, 12, zenTxt) + 30;
    Rectangle zr = {roundf((sw - zw) / 2), sh - MARGIN - 30, zw, 28};
    rrect(zr, 8, fade(BLACK, 0.82f));
    rrect_lines(zr, 8, fade(WHITE, 0.25f));
    label_center(zr, F_INTER_500, 12, zenTxt, WHITE);
    if (hovered(zr)) {
      SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
      if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) app_toggle_zen();
    }
    return;
  }

  SetMouseCursor(view_cursor());
  // Paleta de comandos con Ctrl+K
  if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) && (IsKeyPressed(KEY_K) || IsKeyPressed(KEY_P))) {
    paletteOpen = !paletteOpen;
    paletteQuery[0] = 0;
    paletteSel = 0;
    if (!paletteOpen) view_set_query("");
  }
  if (paletteOpen && IsKeyPressed(KEY_ESCAPE)) {
    paletteOpen = false;
    view_set_query("");
  }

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
  stats();
  bottom();
  controls();
  minimap();
  if (menu == MENU_SWALLOW) menu = MENU_NONE;
  if (menuOpenedNow) {
    menuOpenedNow = false;
    return; // el menú se dibuja desde el fotograma siguiente
  }
  draw_menu();
  draw_palette();
}
