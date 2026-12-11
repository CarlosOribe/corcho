// Estado global de la aplicación que comparten la vista del tablero y la interfaz:
// el tablero abierto, la lista de tableros, el camino para "volver", deshacer y guardado.
#pragma once
#include "model.h"
#include "raylib.h"

typedef struct {
  char id[72];
  char *name;
} BoardMeta;

extern Board g_board;
extern char g_status[160];
/** Tableros de la carpeta, ordenados por nombre */
extern BoardMeta *g_boards;
extern int g_nboards;
/** Tableros desde los que se llegó aquí siguiendo enlaces (el último es al que vuelve "←") */
extern BoardMeta g_trail[32];
extern int g_ntrail;
extern bool g_zenMode;

/** Algo cambió: se guardará en disco en un momento y se apunta para deshacer */
void app_changed(void);
void app_set_theme(int theme);
void app_add_idea_center(void);
void app_stress(void);
void app_clear(void);
void app_toggle_zen(void);
void app_zen_next(void);
void app_zen_prev(void);

// ---- deshacer ----
bool app_undo(void);
bool app_redo(void);
bool app_can_undo(void);
bool app_can_redo(void);

// ---- tableros ----
/** follow = se llegó siguiendo el enlace de una idea (se apunta para poder volver) */
bool app_open_board(const char *id, bool follow);
void app_back(void);
/** Crea un tablero nuevo (con una tarjeta como `from`, si se da). Devuelve su id (copia estática) */
const char *app_create_board(const char *name, const Idea *from);
void app_delete_board(const char *id);
void app_rename_board(const char *name);
void app_choose_vault(void);
/** Nombre de un tablero de la lista, o NULL si ya no existe */
const char *app_board_name(const char *id);

// ---- adjuntos ----
/** Abre el selector de archivos y los adjunta a la idea */
void app_attach_pick(Idea *i);
/** Copia archivos a adjuntos/ y los añade a la idea */
void app_attach_paths(Idea *i, const char **paths, int n);
void app_open_attachment(const Attachment *a);
/** Imagen del portapapeles → tarjeta de foto. false si no había imagen */
bool app_paste_image(Vector2 world);

// ---- web (lo único que usa la red, y solo al crear o actualizar una tarjeta de enlace) ----
/** Rellena la tarjeta con el título, la descripción y la imagen de la página (en segundo plano) */
void app_fetch_web(Idea *i);
void app_open_url(const char *url);
/** ¿Se está descargando la vista previa de esta idea? */
bool app_web_busy(const Idea *i);

// ---- exportación e interoperabilidad ----
void app_export_png(void);
void app_export_markdown(void);
void app_export_json_canvas(void);
