// Modelo de datos: el mismo formato de archivo que las otras versiones (tableros/<id>.json,
// versión 3: ideas con tipo y ancho, hilos con tipo y etiqueta, zonas, enlaces a tableros).
// No sabe nada de cómo se dibuja.
#pragma once
#include <stdbool.h>
#include "raylib.h"

#define COLOR_COUNT 5
#define THEME_COUNT 8
#define MIN_W 130.0f
#define MAX_W 640.0f

// ---------- Tipos de tarjeta ----------
typedef enum { K_NOTA, K_MINI, K_TITULO, K_FOTO, K_WEB, K_CODE, KIND_COUNT } CardKind;
extern const char *KIND_IDS[KIND_COUNT];
extern const char *KIND_NAMES[KIND_COUNT];
extern const float KIND_W[KIND_COUNT];

// ---------- Tipos de hilo ----------
typedef enum { L_REL, L_CAUSA, L_DEPENDE, L_APOYA, L_CONTRADICE, L_ORTO, LINK_KIND_COUNT } LinkKind;
extern const char *LINK_IDS[LINK_KIND_COUNT];
extern const char *LINK_NAMES[LINK_KIND_COUNT];
extern const bool LINK_ARROW[LINK_KIND_COUNT];

// ---------- Sellos / Badges de estado ----------
typedef enum {
  BADGE_NONE,
  BADGE_PRIO,  // 🔥 Prioridad
  BADGE_BLOCK, // ⚠️ Bloqueante
  BADGE_DONE,  // ✅ Listo
  BADGE_IDEA,  // 💡 Idea
  BADGE_STAR,  // ⭐ Favorito
  BADGE_COUNT
} CardBadge;
extern const char *BADGE_NAMES[BADGE_COUNT];
extern const char *BADGE_EMOJIS[BADGE_COUNT];

extern const char *THEME_IDS[THEME_COUNT];

typedef struct {
  char *name;   // nombre original
  char *stored; // nombre dentro de adjuntos/
  long long size;
  // vista previa (la rellena la vista; 0 = sin cargar)
  unsigned int thumbId;
  int thumbW, thumbH;
  int thumbState; // 0 sin intentar, 1 cargada, -1 no es imagen o falló
} Attachment;

/** Texto partido en líneas (inicio y longitud en bytes) para dibujar y editar */
typedef struct {
  int n, cap;
  int *start, *len;
} Lines;

struct CardView; // medidas y texto colocado de la tarjeta (lo crea la vista)

typedef struct Idea {
  char id[40];
  float x, y; // esquina superior izquierda
  char *title;
  char *body; // Markdown
  int color;  // 0..4 dentro de la paleta del tema
  float tilt; // grados
  Attachment *att;
  int natt;
  char board[72]; // tablero al que lleva ("" = ninguno)
  CardKind kind;
  CardBadge badge;
  float w; // ancho elegido; 0 = el de su tipo
  // enlace web (solo tipo K_WEB)
  char *webUrl, *webSite; // NULL si no tiene
  bool hasWebImg;
  Attachment webImg;

  // --- caché de la vista (no se guarda) ---
  int layoutGen; // se recalcula si no coincide con la generación global
  Lines titleLines, bodyLines;
  struct CardView *cv;
  float h;
  int mark; // marca temporal de la vista (enfoque)
} Idea;

typedef struct {
  char id[40];
  Idea *a, *b; // desde, hasta
  LinkKind kind;
  char *label;
  float cx, cy; // punto de control / waypoint (0, 0 = curvatura automática)
} Link;

/** Trazo de dibujo libre a mano alzada */
typedef struct {
  Vector2 *pts;
  int npts, cap;
  Color color;
  float width;
} Stroke;

/** Zona: rectángulo con título para agrupar tarjetas */
typedef struct {
  char id[40];
  float x, y, w, h;
  char *title;
  int color;
} Group;

typedef struct {
  char id[72];
  char *name;
  int theme;
  Idea **ideas; // el orden es el de dibujo (la última, encima)
  int n, cap;
  Link *links;
  int nl, cl;
  Group **groups;
  int ng, cg;
  Stroke *strokes;
  int nstrokes, capstrokes;
} Board;

/** La vista libera aquí lo que guardó en la idea (texturas, texto colocado) */
extern void (*idea_cache_free)(Idea *i);

char *dupstr(const char *s);
float idea_width(const Idea *i);

Idea *idea_new(float x, float y, const char *title, const char *body, int color);
/** Copia completa con un id nuevo */
Idea *idea_clone(const Idea *src);
void idea_free(Idea *i);
void idea_set_title(Idea *i, const char *s);
void idea_set_body(Idea *i, const char *s);
void idea_set_web(Idea *i, const char *url, const char *site);
void idea_add_attachment(Idea *i, const char *name, const char *stored, long long size);
void idea_remove_attachment(Idea *i, int k);
/** Se llama cuando cambia el texto: hay que volver a medir la tarjeta */
static inline void idea_touch(Idea *i) { i->layoutGen = -1; }

Group *group_new(float x, float y, float w, float h, const char *title, int color);
void group_free(Group *g);

void board_init(Board *b);
void board_free(Board *b);
/** Vacía ideas, hilos y zonas (conserva id, nombre y tema) */
void board_clear(Board *b);
void board_add(Board *b, Idea *i);
int board_index_of(const Board *b, const Idea *i);
/** Quita la idea y sus hilos, y la libera */
void board_remove(Board *b, Idea *i);
void board_bring_front(Board *b, Idea *i);
Idea *board_find(const Board *b, const char *id);
/** Une dos ideas (si no estaban ya unidas). Devuelve el hilo nuevo o NULL */
Link *board_link(Board *b, Idea *a, Idea *c);
void board_unlink(Board *b, int linkIndex);
bool board_linked(const Board *b, const Idea *a, const Idea *c);
void board_add_group(Board *b, Group *g);
void board_remove_group(Board *b, Group *g);

Stroke *stroke_new(Color color, float width);
void stroke_add_pt(Stroke *s, Vector2 pt);
void stroke_free(Stroke *s);
void board_add_stroke(Board *b, Stroke *s);
void board_clear_strokes(Board *b);

void board_sample(Board *b);
/** Añade n ideas en rejilla (prueba de rendimiento) */
void board_stress(Board *b, int n, float offsetX);

/** Lee un tablero (versiones 1, 2 y 3). `id` es el nombre del archivo */
bool board_from_json(Board *b, const char *json, const char *id);
/** JSON con formato legible (versión 3). Liberar con free() */
char *board_to_json(const Board *b);
/** Solo lo que se puede deshacer (nombre, ideas, hilos, zonas), compacto */
char *board_content_json(const Board *b);
/** Sustituye el contenido por el de board_content_json (deshacer/rehacer) */
bool board_set_content(Board *b, const char *json);
/** Nombre del tablero guardado en un JSON (para la lista de tableros) */
char *board_json_name(const char *json);

// ---------- Utilidades del texto ----------

/** Pasa a minúsculas (ASCII y Latín-1) sin cambiar la longitud en bytes */
void lower_copy(char *dst, const char *src, unsigned cap);
/** ¿La idea lleva esa #etiqueta (en minúsculas)? */
bool idea_has_tag(const Idea *i, const char *tag);
/** Llama a fn con cada #etiqueta del texto (en minúsculas) */
void tags_each(const char *text, void (*fn)(const char *tag, void *ud), void *ud);
/** Llama a fn con cada [[destino]] del texto */
void wiki_each(const char *text, void (*fn)(const char *target, void *ud), void *ud);
bool same_title(const char *a, const char *b);
/** Tareas "- [ ]" / "- [x]" del texto */
void task_progress(const char *body, int *done, int *total);
/** Marca o desmarca la tarea n (desde 0). Devuelve un texto nuevo (malloc) */
char *task_toggle(const char *body, int n);
/** ¿Parece una dirección web? */
bool is_url(const char *s);
/** Crea las ideas e hilos de los [[enlaces]] del texto de una idea. Devuelve cuántos cambios hubo */
int board_resolve_wiki(Board *b, Idea *src);

// ---------- Zonas ----------
/** ¿El centro de arriba de la tarjeta cae dentro de la zona? */
bool group_contains(const Group *g, const Idea *i);

// ---------- Portapapeles ----------
/** Texto para copiar: las ideas, los hilos entre ellas y las zonas. Mismo formato que las otras versiones */
char *clip_make(const Board *b, Idea **ideas, int n, Group **groups, int ng);
/**
 * Pega lo copiado como ideas nuevas. Si `at` no es NULL, la esquina de arriba a la izquierda
 * queda ahí; si no, se desplaza un poco. Las ideas nuevas se devuelven en *out (liberar con free).
 */
int clip_paste(Board *b, const char *text, const float *at, Idea ***out, Group ***outGroups, int *ngOut);
