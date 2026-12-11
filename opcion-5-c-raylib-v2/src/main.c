#include <time.h>
// Corcho en C: ventana, bucle principal, tableros, deshacer, guardado, adjuntos y vista previa web.
//
// Todo vive en una "carpeta de tableros" (como la bóveda de Obsidian), la misma estructura
// que las otras versiones:
//   tableros/<id>.json   un archivo por tablero
//   tableros/.borrados/  los tableros borrados (por si acaso)
//   adjuntos/            los archivos adjuntos
// Por defecto es la carpeta de datos de la app (Linux: ~/.local/share/dev.interfaceorg.corcho-c,
// Windows: %APPDATA%\dev.interfaceorg.corcho-c); la elegida se recuerda en config.json.

#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "app.h"
#include "board.h"
#include "platform.h"
#include "raylib.h"
#include "rlgl.h"
#include "text.h"
#include "theme.h"
#include "ui.h"

#define SAVE_DELAY 0.4
#define HISTORY_DELAY 0.35 // cambios seguidos más rápido que esto cuentan como un solo paso de deshacer
#define HISTORY_LIMIT 200

Board g_board;
char g_status[160];
BoardMeta *g_boards;
int g_nboards;
BoardMeta g_trail[32];
int g_ntrail;
bool g_zenMode = false;

static double dirtyAt = -1, historyAt = -1;
/** Segundos que se sigue dibujando tras el último evento antes de esperar al siguiente */
#define ACTIVE_AFTER_EVENT 0.4
static bool no_external(const char *what);

// ---------------------------------------------------------------------------
// Archivos de los tableros
// ---------------------------------------------------------------------------

/** Ids de tablero: solo letras, números y guiones. Así nunca se sale de la carpeta */
static bool valid_id(const char *id) {
  if (!id[0] || strlen(id) > 64) return false;
  for (const char *c = id; *c; c++)
    if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '-' || *c == '_')) return false;
  return true;
}

static void boards_dir(char *out, size_t cap) { snprintf(out, cap, "%s%ctableros", plat_vault_dir(), plat_sep()); }
static void board_file(const char *id, char *out, size_t cap) {
  char dir[1100];
  boards_dir(dir, sizeof dir);
  snprintf(out, cap, "%s%c%s.json", dir, plat_sep(), id);
}

static bool load_board(const char *id, Board *b) {
  if (!valid_id(id)) return false;
  char path[1300];
  board_file(id, path, sizeof path);
  char *json = plat_read_file(path, NULL);
  bool ok = json && board_from_json(b, json, id);
  free(json);
  return ok;
}

static bool save_board(const Board *b) {
  if (!valid_id(b->id)) return false;
  char path[1300];
  board_file(b->id, path, sizeof path);
  char *json = board_to_json(b);
  bool ok = json && plat_write_atomic(path, json, strlen(json));
  free(json);
  return ok;
}

static int meta_cmp(const void *a, const void *b) {
  char la[256], lb[256];
  lower_copy(la, ((const BoardMeta *)a)->name, sizeof la);
  lower_copy(lb, ((const BoardMeta *)b)->name, sizeof lb);
  return strcmp(la, lb);
}

static void list_boards(void) {
  for (int k = 0; k < g_nboards; k++) free(g_boards[k].name);
  free(g_boards);
  g_boards = NULL;
  g_nboards = 0;
  char dir[1100];
  boards_dir(dir, sizeof dir);
  char **names;
  int n = plat_list_dir(dir, &names);
  for (int k = 0; k < n; k++) {
    size_t len = strlen(names[k]);
    if (len < 6 || strcmp(names[k] + len - 5, ".json") != 0) continue;
    char id[72];
    snprintf(id, sizeof id, "%.*s", (int)(len - 5), names[k]);
    if (!valid_id(id)) continue;
    char path[1300];
    board_file(id, path, sizeof path);
    char *json = plat_read_file(path, NULL);
    if (!json) continue;
    g_boards = realloc(g_boards, sizeof(BoardMeta) * (size_t)(g_nboards + 1));
    snprintf(g_boards[g_nboards].id, sizeof g_boards[g_nboards].id, "%s", id);
    g_boards[g_nboards].name = board_json_name(json);
    g_nboards++;
    free(json);
  }
  plat_free_list(names, n);
  qsort(g_boards, (size_t)g_nboards, sizeof *g_boards, meta_cmp);
}

const char *app_board_name(const char *id) {
  for (int k = 0; k < g_nboards; k++)
    if (!strcmp(g_boards[k].id, id)) return g_boards[k].name;
  return NULL;
}

// el último tablero abierto (para abrirlo otra vez al empezar)
static void last_path(char *out, size_t cap) { snprintf(out, cap, "%s%cultimo-tablero.txt", plat_data_dir(), plat_sep()); }
static void remember_last(void) {
  char p[1100];
  last_path(p, sizeof p);
  plat_write_atomic(p, g_board.id, strlen(g_board.id));
}

// ---------------------------------------------------------------------------
// Deshacer: instantáneas del contenido de cada tablero
// ---------------------------------------------------------------------------

typedef struct {
  char id[72];
  char **stack;
  int n, i;
} History;
static History hist[16];
static int nhist;

static void hist_free(History *h) {
  for (int k = 0; k < h->n; k++) free(h->stack[k]);
  free(h->stack);
  memset(h, 0, sizeof *h);
}

static History *history(void) {
  for (int k = 0; k < nhist; k++)
    if (!strcmp(hist[k].id, g_board.id)) return &hist[k];
  if (nhist == 16) { // se olvida el más antiguo
    hist_free(&hist[0]);
    memmove(&hist[0], &hist[1], sizeof(History) * 15);
    nhist--;
  }
  History *h = &hist[nhist++];
  memset(h, 0, sizeof *h);
  snprintf(h->id, sizeof h->id, "%s", g_board.id);
  h->stack = malloc(sizeof(char *) * HISTORY_LIMIT);
  h->stack[0] = board_content_json(&g_board);
  h->n = 1;
  return h;
}

/** Apunta el estado actual si es distinto del último */
static bool hist_record(void) {
  History *h = history();
  char *key = board_content_json(&g_board);
  if (!strcmp(key, h->stack[h->i])) {
    free(key);
    return false;
  }
  for (int k = h->i + 1; k < h->n; k++) free(h->stack[k]);
  h->n = h->i + 1;
  if (h->n == HISTORY_LIMIT) {
    free(h->stack[0]);
    memmove(h->stack, h->stack + 1, sizeof(char *) * (HISTORY_LIMIT - 1));
    h->n--;
  }
  h->stack[h->n++] = key;
  h->i = h->n - 1;
  return true;
}

static void hist_commit(void) {
  if (historyAt >= 0) hist_record();
  historyAt = -1;
}

static bool hist_apply(int step) {
  hist_commit();
  History *h = history();
  int to = h->i + step;
  if (to < 0 || to >= h->n) return false;
  h->i = to;
  view_stop_editing();
  board_set_content(&g_board, h->stack[to]);
  view_reset();
  dirtyAt = GetTime();
  // si cambió el nombre, también en la lista
  for (int k = 0; k < g_nboards; k++)
    if (!strcmp(g_boards[k].id, g_board.id)) {
      free(g_boards[k].name);
      g_boards[k].name = dupstr(g_board.name);
    }
  return true;
}

bool app_undo(void) {
  bool ok = hist_apply(-1);
  snprintf(g_status, sizeof g_status, "%s", ok ? "Deshecho" : "Nada que deshacer");
  return ok;
}
bool app_redo(void) {
  bool ok = hist_apply(1);
  snprintf(g_status, sizeof g_status, "%s", ok ? "Rehecho" : "Nada que rehacer");
  return ok;
}
bool app_can_undo(void) { return history()->i > 0 || historyAt >= 0; }
bool app_can_redo(void) { return historyAt < 0 && history()->i < history()->n - 1; }

// ---------------------------------------------------------------------------
// Guardado
// ---------------------------------------------------------------------------

void app_changed(void) {
  dirtyAt = GetTime();
  historyAt = GetTime();
}

static void save(void) {
  bool ok = save_board(&g_board);
  snprintf(g_status, sizeof g_status, "%s", ok ? "Guardado" : "Error al guardar");
  dirtyAt = -1;
}

/** Guarda ya lo pendiente (antes de cambiar de tablero) */
static void flush(void) {
  hist_commit();
  if (dirtyAt >= 0) save();
}

// ---------------------------------------------------------------------------
// Tableros
// ---------------------------------------------------------------------------

static void set_current(Board *b) {
  board_free(&g_board); // idea_free avisa a la vista de cada tarjeta
  g_board = *b;
  view_reset();
  view_relayout();
  ui_reset();
  view_fit();
  history();
  remember_last();
}

/** Abre el último tablero usado, o el primero, o crea uno de ejemplo */
static void init_library(void) {
  list_boards();
  char p[1100], last[80] = "";
  last_path(p, sizeof p);
  char *t = plat_read_file(p, NULL);
  if (t) {
    snprintf(last, sizeof last, "%s", t);
    last[strcspn(last, "\r\n ")] = 0;
    free(t);
  }
  const char *id = app_board_name(last) ? last : g_nboards ? g_boards[0].id : NULL;
  Board b;
  board_init(&b);
  if (id && load_board(id, &b)) {
    set_current(&b);
    return;
  }
  board_sample(&b);
  plat_uuid(b.id);
  save_board(&b);
  list_boards();
  set_current(&b);
}

bool app_open_board(const char *id, bool follow) {
  if (!strcmp(id, g_board.id)) return false;
  flush();
  Board b;
  board_init(&b);
  if (!load_board(id, &b)) {
    board_free(&b);
    snprintf(g_status, sizeof g_status, "Ese tablero ya no existe");
    return false;
  }
  if (follow) {
    if (g_ntrail == 32) {
      free(g_trail[0].name);
      memmove(&g_trail[0], &g_trail[1], sizeof(BoardMeta) * 31);
      g_ntrail--;
    }
    snprintf(g_trail[g_ntrail].id, sizeof g_trail[g_ntrail].id, "%s", g_board.id);
    g_trail[g_ntrail++].name = dupstr(g_board.name);
  } else {
    for (int k = 0; k < g_ntrail; k++) free(g_trail[k].name);
    g_ntrail = 0;
  }
  set_current(&b);
  return true;
}

void app_back(void) {
  if (!g_ntrail) return;
  BoardMeta prev = g_trail[--g_ntrail];
  flush();
  Board b;
  board_init(&b);
  if (load_board(prev.id, &b)) set_current(&b);
  else board_free(&b);
  free(prev.name);
}

const char *app_create_board(const char *name, const Idea *from) {
  static char id[72];
  Board b;
  board_init(&b);
  plat_uuid(b.id);
  free(b.name);
  b.name = dupstr(name);
  b.theme = g_board.theme;
  if (from) board_add(&b, idea_new(0, 0, from->title, from->body, from->color));
  bool ok = save_board(&b);
  snprintf(id, sizeof id, "%s", b.id);
  board_free(&b);
  list_boards();
  if (!ok) {
    snprintf(g_status, sizeof g_status, "No se pudo crear el tablero");
    return NULL;
  }
  return id;
}

/** No se borra de verdad: se mueve a tableros/.borrados/ */
void app_delete_board(const char *idIn) {
  char id[72];
  snprintf(id, sizeof id, "%s", idIn);
  if (!strcmp(id, g_board.id) || !valid_id(id)) return;
  char dir[1100], trash[1200], from[1300], to[1400];
  boards_dir(dir, sizeof dir);
  snprintf(trash, sizeof trash, "%s%c.borrados", dir, plat_sep());
  plat_mkdirs(trash);
  board_file(id, from, sizeof from);
  snprintf(to, sizeof to, "%s%c%s-%lld.json", trash, plat_sep(), id, plat_now_ms() / 1000);
  if (!plat_rename(from, to)) snprintf(g_status, sizeof g_status, "No se pudo borrar");
  int w = 0;
  for (int k = 0; k < g_ntrail; k++) {
    if (strcmp(g_trail[k].id, id)) g_trail[w++] = g_trail[k];
    else free(g_trail[k].name);
  }
  g_ntrail = w;
  for (int k = 0; k < nhist; k++)
    if (!strcmp(hist[k].id, id)) {
      hist_free(&hist[k]);
      memmove(&hist[k], &hist[k + 1], sizeof(History) * (size_t)(nhist - k - 1));
      nhist--;
      break;
    }
  list_boards();
}

void app_rename_board(const char *name) {
  for (int k = 0; k < g_nboards; k++)
    if (!strcmp(g_boards[k].id, g_board.id)) {
      free(g_boards[k].name);
      g_boards[k].name = dupstr(name);
    }
  app_changed();
}

void app_choose_vault(void) {
  flush();
  if (no_external("selector de carpeta")) return;
  char *dir = plat_pick_folder("Carpeta de tableros");
  if (!dir) return;
  if (!plat_set_vault(dir)) {
    snprintf(g_status, sizeof g_status, "No es una carpeta válida");
    free(dir);
    return;
  }
  free(dir);
  for (int k = 0; k < nhist; k++) hist_free(&hist[k]);
  nhist = 0;
  for (int k = 0; k < g_ntrail; k++) free(g_trail[k].name);
  g_ntrail = 0;
  init_library();
  snprintf(g_status, sizeof g_status, "Carpeta cambiada");
}

// ---------------------------------------------------------------------------
// Acciones de la barra
// ---------------------------------------------------------------------------

void app_set_theme(int theme) {
  if (theme == g_board.theme) return;
  g_board.theme = theme;
  view_relayout(); // otras fuentes y tamaños: hay que volver a medir las tarjetas
  dirtyAt = GetTime();
}

void app_add_idea_center(void) { view_add_idea_at_screen((Vector2){GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f}, NULL); }

void app_stress(void) {
  float maxX = 0;
  for (int k = 0; k < g_board.n; k++)
    if (g_board.ideas[k]->x > maxX) maxX = g_board.ideas[k]->x;
  double t0 = GetTime();
  board_stress(&g_board, 1000, maxX + 600);
  Rectangle b;
  view_content_bounds(&b); // mide todas las tarjetas nuevas
  snprintf(g_status, sizeof g_status, "+1000 ideas en %.0f ms", (GetTime() - t0) * 1000);
  view_fit();
  app_changed();
}

void app_clear(void) {
  view_stop_editing();
  board_clear(&g_board);
  view_reset();
  app_changed();
}

static int zenIdx = 0;
void app_toggle_zen(void) {
  g_zenMode = !g_zenMode;
  if (g_zenMode) snprintf(g_status, sizeof g_status, "Modo Zen activo (F10 o Esc para salir · Espacio para avanzar)");
  else snprintf(g_status, sizeof g_status, "Modo Zen desactivado");
}

void app_zen_next(void) {
  if (g_board.n <= 0) return;
  zenIdx = (zenIdx + 1) % g_board.n;
  view_go_to(g_board.ideas[zenIdx]);
}

void app_zen_prev(void) {
  if (g_board.n <= 0) return;
  zenIdx = (zenIdx - 1 + g_board.n) % g_board.n;
  view_go_to(g_board.ideas[zenIdx]);
}

// ---------------------------------------------------------------------------
// Adjuntos
// ---------------------------------------------------------------------------

static const char *basename_of(const char *p) {
  const char *a = strrchr(p, '/'), *b = strrchr(p, '\\');
  const char *s = a > b ? a : b;
  return s ? s + 1 : p;
}

/** Nombre de archivo seguro: sin rutas ni caracteres raros */
static void safe_name(const char *name, char *out, size_t cap) {
  size_t w = 0;
  for (const char *c = name; *c && w + 1 < cap && w < 120; c++) out[w++] = strchr("/\\:*?\"<>|", *c) || (unsigned char)*c < 32 ? '_' : *c;
  out[w] = 0;
  char *s = out;
  while (*s == '.' || *s == ' ') s++;
  if (s != out) memmove(out, s, strlen(s) + 1);
  if (!out[0]) snprintf(out, cap, "archivo");
}

// Se captura en el fotograma siguiente, tras dibujar el tablero y antes de la interfaz (sin barra ni menús).
// TakeScreenshot no sirve: descarta la carpeta y guarda en el directorio de trabajo.
static bool pngPending;
void app_export_png(void) { pngPending = true; }

static void export_png_now(void) {
  pngPending = false;
  char bname[128];
  safe_name(g_board.name[0] ? g_board.name : "tablero", bname, sizeof bname);
  char path[1200];
  snprintf(path, sizeof path, "%s%cexport-%s.png", plat_vault_dir(), plat_sep(), bname);
  rlDrawRenderBatchActive();
  Image s = LoadImageFromScreen();
  bool ok = ExportImage(s, path);
  UnloadImage(s);
  snprintf(g_status, sizeof g_status, ok ? "PNG guardado: export-%s.png" : "No se pudo guardar export-%s.png", bname);
}

void app_export_markdown(void) {
  char bname[128];
  safe_name(g_board.name[0] ? g_board.name : "tablero", bname, sizeof bname);
  char path[1200];
  snprintf(path, sizeof path, "%s%cexport-%s.md", plat_vault_dir(), plat_sep(), bname);

  size_t cap = 16384;
  size_t len = 0;
  char *buf = malloc(cap);
  if (!buf) return;
  buf[0] = 0;

  // Se mide primero y se escribe directo en buf: una nota puede tener cualquier longitud
  #define EXPORT_MD_APPEND(...) do { \
    int n = snprintf(NULL, 0, __VA_ARGS__); \
    if (n < 0) break; \
    if (len + (size_t)n + 1 > cap) { \
      size_t ncap = (len + (size_t)n + 1) * 2; \
      char *nb = realloc(buf, ncap); \
      if (!nb) { free(buf); snprintf(g_status, sizeof g_status, "Sin memoria al exportar"); return; } \
      buf = nb; \
      cap = ncap; \
    } \
    snprintf(buf + len, cap - len, __VA_ARGS__); \
    len += (size_t)n; \
  } while (0)

  EXPORT_MD_APPEND("# %s\n\n", g_board.name[0] ? g_board.name : "Tablero sin título");
  EXPORT_MD_APPEND("> Exportado desde Corcho · %d ideas, %d hilos\n\n", g_board.n, g_board.nl);

  if (g_board.ng > 0) {
    EXPORT_MD_APPEND("## Zonas\n\n");
    for (int g = 0; g < g_board.ng; g++) {
      Group *gr = g_board.groups[g];
      EXPORT_MD_APPEND("### Zona: %s\n\n", gr->title[0] ? gr->title : "Sin título");
      int count = 0;
      for (int k = 0; k < g_board.n; k++) {
        Idea *i = g_board.ideas[k];
        if (group_contains(gr, i)) {
          count++;
          EXPORT_MD_APPEND("- **%s**", i->title[0] ? i->title : "Idea");
          if (i->body[0]) EXPORT_MD_APPEND(": %s", i->body);
          EXPORT_MD_APPEND("\n");
        }
      }
      if (!count) EXPORT_MD_APPEND("*Zona vacía*\n");
      EXPORT_MD_APPEND("\n");
    }
  }

  bool anyUngrouped = false;
  for (int k = 0; k < g_board.n; k++) {
    Idea *i = g_board.ideas[k];
    bool inGroup = false;
    for (int g = 0; g < g_board.ng; g++) {
      if (group_contains(g_board.groups[g], i)) { inGroup = true; break; }
    }
    if (!inGroup) {
      if (!anyUngrouped) {
        EXPORT_MD_APPEND("## %s\n\n", g_board.ng > 0 ? "Otras ideas (sin agrupar)" : "Ideas");
        anyUngrouped = true;
      }
      EXPORT_MD_APPEND("- **%s**", i->title[0] ? i->title : "Idea");
      if (i->body[0]) EXPORT_MD_APPEND(": %s", i->body);
      EXPORT_MD_APPEND("\n");
    }
  }
  if (anyUngrouped) EXPORT_MD_APPEND("\n");

  if (g_board.nl > 0) {
    EXPORT_MD_APPEND("## Relaciones y Conexiones\n\n");
    for (int l = 0; l < g_board.nl; l++) {
      Link *k = &g_board.links[l];
      const char *label = k->label && k->label[0] ? k->label : LINK_NAMES[k->kind];
      EXPORT_MD_APPEND("- [[%s]] --(%s)--> [[%s]]\n",
             k->a->title[0] ? k->a->title : "Idea",
             label,
             k->b->title[0] ? k->b->title : "Idea");
    }
    EXPORT_MD_APPEND("\n");
  }

  bool ok = plat_write_atomic(path, buf, len);
  free(buf);
  #undef EXPORT_MD_APPEND

  snprintf(g_status, sizeof g_status, ok ? "Markdown exportado: export-%s.md" : "No se pudo guardar export-%s.md", bname);
}

void app_export_json_canvas(void) {
  char bname[128];
  safe_name(g_board.name[0] ? g_board.name : "tablero", bname, sizeof bname);
  char path[1200];
  snprintf(path, sizeof path, "%s%c%s.canvas", plat_vault_dir(), plat_sep(), bname);

  cJSON *root = cJSON_CreateObject();
  cJSON *nodes = cJSON_AddArrayToObject(root, "nodes");
  cJSON *edges = cJSON_AddArrayToObject(root, "edges");

  for (int g = 0; g < g_board.ng; g++) {
    Group *gr = g_board.groups[g];
    cJSON *n = cJSON_CreateObject();
    cJSON_AddStringToObject(n, "id", gr->id);
    cJSON_AddStringToObject(n, "type", "group");
    cJSON_AddStringToObject(n, "label", gr->title[0] ? gr->title : "Zona");
    cJSON_AddNumberToObject(n, "x", (int)roundf(gr->x));
    cJSON_AddNumberToObject(n, "y", (int)roundf(gr->y));
    cJSON_AddNumberToObject(n, "width", (int)roundf(gr->w));
    cJSON_AddNumberToObject(n, "height", (int)roundf(gr->h));
    cJSON_AddItemToArray(nodes, n);
  }

  for (int k = 0; k < g_board.n; k++) {
    Idea *i = g_board.ideas[k];
    cJSON *n = cJSON_CreateObject();
    cJSON_AddStringToObject(n, "id", i->id);
    if (i->kind == K_WEB && i->webUrl) {
      cJSON_AddStringToObject(n, "type", "link");
      cJSON_AddStringToObject(n, "url", i->webUrl);
    } else {
      cJSON_AddStringToObject(n, "type", "text");
      size_t cap = strlen(i->title) + strlen(i->body) + 8; // sin límite fijo: no se corta ninguna nota
      char *text = malloc(cap);
      if (text && i->title[0] && i->body[0]) snprintf(text, cap, "## %s\n\n%s", i->title, i->body);
      else if (text && i->title[0]) snprintf(text, cap, "## %s", i->title);
      else if (text) snprintf(text, cap, "%s", i->body);
      cJSON_AddStringToObject(n, "text", text ? text : i->body);
      free(text);
    }
    cJSON_AddNumberToObject(n, "x", (int)roundf(i->x));
    cJSON_AddNumberToObject(n, "y", (int)roundf(i->y));
    cJSON_AddNumberToObject(n, "width", (int)roundf(idea_width(i)));
    cJSON_AddNumberToObject(n, "height", (int)roundf(i->h > 50 ? i->h : 180));
    char colStr[8];
    snprintf(colStr, sizeof colStr, "%d", (i->color % 6) + 1);
    cJSON_AddStringToObject(n, "color", colStr);
    cJSON_AddItemToArray(nodes, n);
  }

  for (int l = 0; l < g_board.nl; l++) {
    Link *k = &g_board.links[l];
    cJSON *e = cJSON_CreateObject();
    cJSON_AddStringToObject(e, "id", k->id);
    cJSON_AddStringToObject(e, "fromNode", k->a->id);
    cJSON_AddStringToObject(e, "toNode", k->b->id);
    if (LINK_ARROW[k->kind]) cJSON_AddStringToObject(e, "toEnd", "arrow");
    const char *label = k->label && k->label[0] ? k->label : LINK_NAMES[k->kind];
    if (label && label[0]) cJSON_AddStringToObject(e, "label", label);
    cJSON_AddItemToArray(edges, e);
  }

  char *json = cJSON_Print(root);
  bool ok = json && plat_write_atomic(path, json, strlen(json));
  free(json);
  cJSON_Delete(root);

  snprintf(g_status, sizeof g_status, ok ? "JSON Canvas exportado: %s.canvas" : "No se pudo guardar %s.canvas", bname);
}

void app_attach_paths(Idea *i, const char **paths, int n) {
  int added = 0;
  for (int k = 0; k < n; k++) {
    char name[200], stored[300], dst[1800];
    safe_name(basename_of(paths[k]), name, sizeof name);
    snprintf(stored, sizeof stored, "%lld-%s", plat_now_ms(), name);
    snprintf(dst, sizeof dst, "%s%c%s", plat_attach_dir(), plat_sep(), stored);
    long long size = plat_copy_file(paths[k], dst);
    if (size >= 0) {
      idea_add_attachment(i, basename_of(paths[k]), stored, size);
      added++;
    }
  }
  if (added) app_changed();
  else if (n) snprintf(g_status, sizeof g_status, "No se pudo adjuntar");
}

/** Modo de prueba: no se abre ningún programa externo (selectores, navegador…) */
static bool no_external(const char *what) {
  if (!getenv("CORCHO_NO_EXTERNAL")) return false;
  snprintf(g_status, sizeof g_status, "(prueba) %s", what);
  return true;
}

void app_attach_pick(Idea *i) {
  if (no_external("selector de archivos")) return;
  char id[40];
  snprintf(id, sizeof id, "%s", i->id);
  char **list;
  int n = plat_pick_files("Adjuntar archivos", &list);
  Idea *still = board_find(&g_board, id); // por si acaso
  if (still) app_attach_paths(still, (const char **)list, n);
  plat_free_list(list, n);
}

void app_open_attachment(const Attachment *a) {
  if (no_external("abrir adjunto")) return;
  char path[1800];
  snprintf(path, sizeof path, "%s%c%s", plat_attach_dir(), plat_sep(), a->stored);
  plat_open_path(path);
}

void app_open_url(const char *url) {
  if (strncmp(url, "http://", 7) && strncmp(url, "https://", 8)) return;
  if (no_external("abrir enlace")) return;
  plat_open_path(url);
}

bool app_paste_image(Vector2 at) {
  char stored[100], dst[1800];
  snprintf(stored, sizeof stored, "%lld-imagen-pegada.png", plat_now_ms());
  snprintf(dst, sizeof dst, "%s%c%s", plat_attach_dir(), plat_sep(), stored);
#ifdef _WIN32
  Image img = GetClipboardImage();
  if (!img.data) return false;
  bool ok = ExportImage(img, dst);
  UnloadImage(img);
  if (!ok) return false;
#else
  if (!plat_clipboard_png(dst)) return false;
#endif
  size_t size = 0;
  char *data = plat_read_file(dst, &size);
  free(data);
  Idea *i = idea_new(at.x, at.y, "", "", -1);
  i->kind = K_FOTO;
  idea_add_attachment(i, "imagen-pegada.png", stored, (long long)size);
  board_add(&g_board, i);
  view_go_to(i);
  app_changed();
  snprintf(g_status, sizeof g_status, "Imagen pegada");
  return true;
}

static bool all_images(const char **paths, int n) {
  for (int k = 0; k < n; k++) {
    const char *dot = strrchr(paths[k], '.');
    char ext[8] = "";
    if (dot) lower_copy(ext, dot + 1, sizeof ext);
    if (strcmp(ext, "png") && strcmp(ext, "jpg") && strcmp(ext, "jpeg") && strcmp(ext, "gif") && strcmp(ext, "bmp")) return false;
  }
  return n > 0;
}

/** Archivos soltados: sobre una tarjeta se adjuntan; en el fondo, idea nueva (foto si son imágenes) */
static void drop_at(Vector2 m, const char **paths, int n) {
  Idea *i = view_card_at_screen(m);
  if (!i && n) {
    bool img = all_images(paths, n);
    i = view_add_idea_at_screen(m, img ? "" : basename_of(paths[0]));
    if (img) i->kind = K_FOTO;
  }
  if (i) app_attach_paths(i, paths, n);
}

static void handle_drop(void) {
  FilePathList files = LoadDroppedFiles();
  drop_at(GetMousePosition(), (const char **)files.paths, (int)files.count);
  UnloadDroppedFiles(files);
}

// ---------------------------------------------------------------------------
// Vista previa web (en otro hilo, para no congelar la ventana)
// ---------------------------------------------------------------------------

/** De GLFW (va dentro de raylib): despierta a quien espera eventos. Se puede llamar desde otro hilo. */
void glfwPostEmptyEvent(void);

typedef struct WebJob {
  char boardId[72], ideaId[40];
  char url[2048], attachDir[1100];
  atomic_int done;
  bool ok, hasImg;
  char title[400], desc[800], site[200];
  char imgName[300], imgStored[400];
  long long imgSize;
  struct WebJob *next;
} WebJob;
static WebJob *jobs;

static bool ieq(const char *a, const char *b, size_t n) {
  for (size_t k = 0; k < n; k++) {
    char x = a[k] >= 'A' && a[k] <= 'Z' ? a[k] + 32 : a[k], y = b[k] >= 'A' && b[k] <= 'Z' ? b[k] + 32 : b[k];
    if (x != y || !x) return false;
  }
  return true;
}

static const char *ifind(const char *s, const char *end, const char *needle) {
  size_t n = strlen(needle);
  for (; s + n <= end; s++)
    if (ieq(s, needle, n)) return s;
  return NULL;
}

static int utf8_encode(unsigned cp, char *o) {
  if (cp < 0x80) return o[0] = (char)cp, 1;
  if (cp < 0x800) return o[0] = (char)(0xC0 | cp >> 6), o[1] = (char)(0x80 | (cp & 63)), 2;
  if (cp < 0x10000) return o[0] = (char)(0xE0 | cp >> 12), o[1] = (char)(0x80 | ((cp >> 6) & 63)), o[2] = (char)(0x80 | (cp & 63)), 3;
  o[0] = (char)(0xF0 | cp >> 18), o[1] = (char)(0x80 | ((cp >> 12) & 63)), o[2] = (char)(0x80 | ((cp >> 6) & 63)), o[3] = (char)(0x80 | (cp & 63));
  return 4;
}

/** Copia texto de HTML: entidades decodificadas y espacios juntados */
static void html_text(const char *s, const char *e, char *out, size_t cap) {
  size_t w = 0;
  bool space = true;
  while (s < e && w + 5 < cap) {
    if (*s == '&') {
      const char *semi = memchr(s, ';', (size_t)(e - s < 10 ? e - s : 10));
      if (semi) {
        unsigned cp = 0;
        if (s[1] == '#') cp = (unsigned)(s[2] == 'x' || s[2] == 'X' ? strtoul(s + 3, NULL, 16) : strtoul(s + 2, NULL, 10));
        else if (ieq(s, "&amp;", 5)) cp = '&';
        else if (ieq(s, "&lt;", 4)) cp = '<';
        else if (ieq(s, "&gt;", 4)) cp = '>';
        else if (ieq(s, "&quot;", 6)) cp = '"';
        else if (ieq(s, "&apos;", 6)) cp = '\'';
        else if (ieq(s, "&nbsp;", 6)) cp = ' ';
        if (cp) {
          if (cp == ' ' && space) {
            s = semi + 1;
            continue;
          }
          w += (size_t)utf8_encode(cp, out + w);
          space = cp == ' ';
          s = semi + 1;
          continue;
        }
      }
    }
    char c = *s++;
    if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    if (c == ' ' && space) continue;
    space = c == ' ';
    out[w++] = c;
  }
  while (w && out[w - 1] == ' ') w--;
  out[w] = 0;
}

/** Valor de un atributo dentro de una etiqueta HTML */
static bool attr(const char *tag, const char *end, const char *name, const char **vs, const char **ve) {
  size_t n = strlen(name);
  for (const char *p = tag; p + n < end; p++) {
    if (!ieq(p, name, n) || (p > tag && p[-1] != ' ' && p[-1] != '\t' && p[-1] != '\n')) continue;
    const char *q = p + n;
    while (q < end && *q == ' ') q++;
    if (*q != '=') continue;
    q++;
    while (q < end && *q == ' ') q++;
    char quote = *q == '"' || *q == '\'' ? *q++ : 0;
    const char *v = q;
    while (q < end && (quote ? *q != quote : *q != ' ' && *q != '>')) q++;
    *vs = v;
    *ve = q;
    return true;
  }
  return false;
}

/** <meta property|name="key" content="…"> */
static bool meta(const char *html, const char *end, const char *const *keys, char *out, size_t cap) {
  for (int k = 0; keys[k]; k++) {
    for (const char *p = ifind(html, end, "<meta"); p; p = ifind(p + 5, end, "<meta")) {
      const char *te = memchr(p, '>', (size_t)(end - p));
      if (!te) break;
      const char *vs, *ve;
      bool match = false;
      if (attr(p, te, "property", &vs, &ve) && (size_t)(ve - vs) == strlen(keys[k]) && ieq(vs, keys[k], strlen(keys[k]))) match = true;
      if (!match && attr(p, te, "name", &vs, &ve) && (size_t)(ve - vs) == strlen(keys[k]) && ieq(vs, keys[k], strlen(keys[k]))) match = true;
      if (match && attr(p, te, "content", &vs, &ve)) {
        html_text(vs, ve, out, cap);
        if (out[0]) return true;
      }
    }
  }
  out[0] = 0;
  return false;
}

static void host_of(const char *url, char *out, size_t cap) {
  const char *h = strstr(url, "://");
  h = h ? h + 3 : url;
  if (!strncmp(h, "www.", 4)) h += 4;
  snprintf(out, cap, "%.*s", (int)strcspn(h, "/?#:"), h);
}

static void resolve_url(const char *base, const char *rel, char *out, size_t cap) {
  if (!strncmp(rel, "http://", 7) || !strncmp(rel, "https://", 8)) snprintf(out, cap, "%s", rel);
  else if (!strncmp(rel, "//", 2)) snprintf(out, cap, "https:%s", rel);
  else {
    const char *h = strstr(base, "://") + 3;
    size_t origin = (size_t)(h - base) + strcspn(h, "/?#");
    if (rel[0] == '/') snprintf(out, cap, "%.*s%s", (int)origin, base, rel);
    else {
      // carpeta de la página
      const char *q = base + origin;
      const char *last = q;
      for (const char *c = q; *c && *c != '?' && *c != '#'; c++)
        if (*c == '/') last = c;
      size_t keep = last > q ? (size_t)(last - base) : origin;
      snprintf(out, cap, "%.*s/%s", (int)keep, base, rel);
    }
  }
}

static void web_job(void *arg) {
  WebJob *j = arg;
  char tmp[1400];
  snprintf(tmp, sizeof tmp, "%s%c.pagina-%lld.html", j->attachDir, plat_sep(), plat_now_ms());
  host_of(j->url, j->site, sizeof j->site);
  snprintf(j->title, sizeof j->title, "%s", j->site);
  if (plat_download(j->url, tmp, 2000000)) {
    size_t len = 0;
    char *html = plat_read_file(tmp, &len);
    remove(tmp);
    if (html) {
      const char *end = html + len;
      j->ok = true;
      static const char *const T_KEYS[] = {"og:title", "twitter:title", NULL};
      static const char *const D_KEYS[] = {"og:description", "twitter:description", "description", NULL};
      static const char *const S_KEYS[] = {"og:site_name", NULL};
      static const char *const I_KEYS[] = {"og:image", "og:image:url", "twitter:image", "twitter:image:src", NULL};
      if (!meta(html, end, T_KEYS, j->title, sizeof j->title)) {
        const char *t = ifind(html, end, "<title");
        const char *ts = t ? memchr(t, '>', (size_t)(end - t)) : NULL;
        const char *te = ts ? ifind(ts, end, "</title") : NULL;
        if (te) html_text(ts + 1, te, j->title, sizeof j->title);
        if (!j->title[0]) snprintf(j->title, sizeof j->title, "%s", j->site);
      }
      meta(html, end, D_KEYS, j->desc, sizeof j->desc);
      char site[200];
      if (meta(html, end, S_KEYS, site, sizeof site)) snprintf(j->site, sizeof j->site, "%s", site);
      char img[2048], abs[2600];
      if (meta(html, end, I_KEYS, img, sizeof img)) {
        resolve_url(j->url, img, abs, sizeof abs);
        const char *ext = "jpg";
        static const char *EXTS[] = {"png", "jpeg", "jpg", "gif", "webp", "avif"};
        char low[2600];
        lower_copy(low, abs, sizeof low);
        for (int k = 0; k < 6; k++) {
          char pat[12];
          snprintf(pat, sizeof pat, ".%s", EXTS[k]);
          const char *at = strstr(low, pat);
          if (at && (at[strlen(pat)] == 0 || at[strlen(pat)] == '?')) {
            ext = EXTS[k];
            break;
          }
        }
        char host[200];
        host_of(j->url, host, sizeof host);
        snprintf(j->imgName, sizeof j->imgName, "vista-previa-%s.%s", host, ext);
        snprintf(j->imgStored, sizeof j->imgStored, "%lld-%s", plat_now_ms(), j->imgName);
        char dst[1600];
        snprintf(dst, sizeof dst, "%s%c%s", j->attachDir, plat_sep(), j->imgStored);
        if (plat_download(abs, dst, 8000000)) {
          size_t isz = 0;
          char *data = plat_read_file(dst, &isz);
          free(data);
          j->imgSize = (long long)isz;
          j->hasImg = isz > 0;
        }
      }
      free(html);
    }
  }
  atomic_store(&j->done, 1);
  glfwPostEmptyEvent(); // despierta el bucle principal si estaba esperando eventos
}

void app_fetch_web(Idea *i) {
  if (!i->webUrl) return;
  WebJob *j = calloc(1, sizeof *j);
  snprintf(j->boardId, sizeof j->boardId, "%s", g_board.id);
  snprintf(j->ideaId, sizeof j->ideaId, "%s", i->id);
  snprintf(j->url, sizeof j->url, "%s", i->webUrl);
  snprintf(j->attachDir, sizeof j->attachDir, "%s", plat_attach_dir());
  atomic_init(&j->done, 0);
  j->next = jobs;
  jobs = j;
  if (!plat_thread(web_job, j)) atomic_store(&j->done, 1);
  snprintf(g_status, sizeof g_status, "Buscando la vista previa…");
}

bool app_web_busy(const Idea *i) {
  for (WebJob *j = jobs; j; j = j->next)
    if (!atomic_load(&j->done) && !strcmp(j->ideaId, i->id)) return true;
  return false;
}

/** ¿Alguna descarga terminó y espera a aplicarse? */
static bool jobs_finished(void) {
  for (WebJob *j = jobs; j; j = j->next)
    if (atomic_load(&j->done)) return true;
  return false;
}

/** ¿El último PollInputEvents trajo algo del usuario o de la ventana? (para salir del reposo) */
static bool input_happened(void) {
  Vector2 d = GetMouseDelta();
  if (d.x != 0 || d.y != 0 || GetMouseWheelMove() != 0 || IsWindowResized() || IsFileDropped()) return true;
  for (int b = 0; b <= MOUSE_BUTTON_MIDDLE; b++)
    if (IsMouseButtonPressed(b) || IsMouseButtonReleased(b)) return true;
  for (int k = KEY_SPACE; k <= KEY_KB_MENU; k++)
    if (IsKeyPressed(k) || IsKeyReleased(k) || IsKeyPressedRepeat(k)) return true;
  return false;
}

/** Aplica las vistas previas que ya terminaron */
static void poll_jobs(void) {
  for (WebJob **pj = &jobs; *pj;) {
    WebJob *j = *pj;
    if (!atomic_load(&j->done)) {
      pj = &j->next;
      continue;
    }
    *pj = j->next;
    Idea *i = !strcmp(j->boardId, g_board.id) ? board_find(&g_board, j->ideaId) : NULL;
    if (i && j->ok) {
      i->kind = K_WEB;
      idea_set_title(i, j->title);
      if (j->desc[0]) idea_set_body(i, j->desc);
      idea_set_web(i, j->url, j->site);
      if (j->hasImg) {
        if (i->hasWebImg) {
          if (i->webImg.thumbState == 1) rlUnloadTexture(i->webImg.thumbId); // la imagen anterior
          free(i->webImg.name);
          free(i->webImg.stored);
        }
        memset(&i->webImg, 0, sizeof i->webImg);
        i->webImg.name = dupstr(j->imgName);
        i->webImg.stored = dupstr(j->imgStored);
        i->webImg.size = j->imgSize;
        i->hasWebImg = true;
      }
      idea_touch(i);
      app_changed();
      snprintf(g_status, sizeof g_status, "Vista previa guardada");
    } else if (i) snprintf(g_status, sizeof g_status, "Sin conexión: se guardó solo el enlace");
    free(j);
  }
}

// ---------------------------------------------------------------------------

int main(void) {
  struct timespec t0;
  clock_gettime(CLOCK_MONOTONIC, &t0);
  SetTraceLogLevel(LOG_ERROR);
  SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
  InitWindow(1360, 860, "Corcho · C + raylib");
  SetWindowMinSize(720, 480);
  SetExitKey(KEY_NULL); // Escape se usa para salir de la edición, no para cerrar
  int iconSize;
  const unsigned char *icon = app_icon_png(&iconSize);
  Image img = LoadImageFromMemory(".png", icon, iconSize);
  SetWindowIcon(img);
  UnloadImage(img);

  text_init();
  ui_init();
  view_init();
  board_init(&g_board);
  init_library();

  // Modo de prueba: CORCHO_SHOT=captura.png [CORCHO_THEME=0..3] [CORCHO_STRESS=1]
  const char *shot = getenv("CORCHO_SHOT");
  if (getenv("CORCHO_THEME")) app_set_theme(atoi(getenv("CORCHO_THEME")) % THEME_COUNT);
  if (getenv("CORCHO_STRESS")) app_stress();
  int shotFrame = getenv("CORCHO_SHOT_FRAME") ? atoi(getenv("CORCHO_SHOT_FRAME")) : 40;
  // CORCHO_REPLAY=eventos.rae: reproduce ratón y teclado (formato de raylib; tipo 99 = escribir un carácter)
  AutomationEventList replay = {0};
  if (getenv("CORCHO_REPLAY")) replay = LoadAutomationEventList(getenv("CORCHO_REPLAY"));
  // CORCHO_SHOTS=prefijo: además, una captura en cada evento de tipo 98
  const char *shots = getenv("CORCHO_SHOTS");
  int shotN = 0;
  unsigned int frame = 0, next = 0;
  bool waiting = false;
  double activeUntil = 0;
  // CORCHO_BENCH=desde:hasta → tiempos de fotograma en ese tramo (y el tiempo hasta el primer fotograma)
  int benchFrom = -1, benchTo = -1, benchN = 0;
  static double benchT[20000];
  double benchLast = 0;
  if (getenv("CORCHO_BENCH")) sscanf(getenv("CORCHO_BENCH"), "%d:%d", &benchFrom, &benchTo);

  while (!WindowShouldClose()) {
    if (waiting) {
      // En reposo no se dibuja (en Wayland cada fotograma dibujado despierta a la app):
      // se espera aquí hasta que llega algo de verdad, y luego se dibuja un rato.
      do PollInputEvents();
      while (!WindowShouldClose() && !input_happened() && !jobs_finished());
      activeUntil = GetTime() + ACTIVE_AFTER_EVENT;
    }
    bool takeShot = false;
    for (; next < replay.count && replay.events[next].frame <= frame; next++) {
      if (replay.events[next].type == 99) text_inject(replay.events[next].params[0]);
      else if (replay.events[next].type == 98) takeShot = true;
      else PlayAutomationEvent(replay.events[next]);
    }
    if (frame == 20 && getenv("CORCHO_DROP")) {
      const char *p = getenv("CORCHO_DROP");
      drop_at((Vector2){GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f}, &p, 1);
      p = getenv("CORCHO_DROP2");
      if (p) drop_at((Vector2){GetScreenWidth() / 2.0f, GetScreenHeight() - 150.0f}, &p, 1);
    }
    poll_jobs();
    ui_layout();
    bool overUi = ui_mouse_over();
    if (IsFileDropped()) handle_drop();
    view_update(!overUi, !ui_keyboard_taken());
    double now = GetTime();
    // ---- Dibujo a demanda ----
    // En reposo no se redibuja: raylib espera al siguiente evento (ratón, teclado, ventana o el aviso
    // de una descarga terminada). Antes se dibujaba todo 60 veces por segundo aunque nada cambiara.
    bool busy = jobs || dirtyAt >= 0 || historyAt >= 0 || view_editing() || ui_keyboard_taken() || next < replay.count || shot ||
                benchFrom >= 0 || frame < 3;
    if (busy) activeUntil = now + ACTIVE_AFTER_EVENT;
    bool wantWait = now > activeUntil;
    if (wantWait != waiting) {
      if (wantWait) EnableEventWaiting();
      else DisableEventWaiting();
      waiting = wantWait;
    }
    if (historyAt >= 0 && now - historyAt > HISTORY_DELAY) hist_commit();
    if (dirtyAt >= 0 && now - dirtyAt > SAVE_DELAY) save();

    BeginDrawing();
    ClearBackground(THEMES[g_board.theme].board);
    view_draw();
    if (pngPending) export_png_now();
    ui_frame();
    EndDrawing();
    if (frame == 0 && benchFrom >= 0) {
      struct timespec t1;
      clock_gettime(CLOCK_MONOTONIC, &t1);
      fprintf(stderr, "BENCH first_frame_ms %.1f\n", (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6);
    }
    if (benchFrom >= 0 && (int)frame >= benchFrom && (int)frame <= benchTo) {
      double now2 = GetTime();
      static clock_t cpu0;
      static double wall0;
      if ((int)frame == benchFrom) cpu0 = clock(), wall0 = now2;
      if ((int)frame > benchFrom && benchN < 20000) benchT[benchN++] = (now2 - benchLast) * 1000;
      benchLast = now2;
      if ((int)frame == benchTo)
        fprintf(stderr, "BENCH cpu_pct %.1f\n", 100.0 * (double)(clock() - cpu0) / CLOCKS_PER_SEC / (now2 - wall0));
      if ((int)frame == benchTo) {
        fprintf(stderr, "BENCH frames");
        for (int k = 0; k < benchN; k++) fprintf(stderr, " %.2f", benchT[k]);
        fprintf(stderr, "\n");
      }
    }
    frame++;
    if (takeShot && shots) {
      char p[600];
      snprintf(p, sizeof p, "%s-%02d.png", shots, shotN++);
      Image s = LoadImageFromScreen();
      ExportImage(s, p);
      UnloadImage(s);
    }
    if (shot && (int)frame == shotFrame) {
      Image s = LoadImageFromScreen();
      ExportImage(s, shot);
      UnloadImage(s);
      break;
    }
  }
  flush();
  if (replay.count) UnloadAutomationEventList(replay);
  board_free(&g_board);
  CloseWindow();
  return 0;
}
