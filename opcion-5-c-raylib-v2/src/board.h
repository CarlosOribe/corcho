// Vista del tablero: cámara, zonas, hilos, tarjetas, selección, arrastre y edición en la tarjeta.
#pragma once
#include "model.h"
#include "raylib.h"

void view_init(void);
/** Se llama cuando cambia el tema: hay que volver a medir todas las tarjetas */
void view_relayout(void);
/** El contenido se sustituyó (deshacer, otro tablero): se olvida la selección */
void view_reset(void);
/** Entrada del lienzo. `mouseFree` = el ratón no está sobre la interfaz */
void view_update(bool mouseFree, bool keyboardFree);
void view_draw(void);

void view_fit(void);
void view_zoom_at(float factor, Vector2 screen);
float view_zoom(void);
Rectangle view_visible_world(void);
void view_center_on(Vector2 world);
Vector2 view_screen_to_world(Vector2 s);
/** Punto del mundo donde poner algo nuevo: el ratón si está en la ventana, si no el centro */
Vector2 view_drop_point(void);

Idea *view_card_at_screen(Vector2 s);
Idea *view_add_idea_at_screen(Vector2 s, const char *title);
/** Nueva tarjeta de un tipo en el centro (menú "+ ▾") */
Idea *view_add_kind(CardKind k, const char *title, const char *body);
void view_add_zone(void);
/** Selecciona la idea y la trae al centro */
void view_go_to(Idea *i);

// ---- filtros ----
void view_set_query(const char *q);
void view_set_tag(const char *tag); // NULL o "" = sin filtro
const char *view_tag(void);
void view_toggle_focus(void);
bool view_focus(void);

// ---- edición ----
bool view_editing(void);
void view_stop_editing(void);

// ---- herramientas ----
void view_toggle_draw_mode(void);
bool view_is_drawing(void);
void view_toggle_eraser(void);
bool view_is_eraser(void);
void view_set_draw_width(float w);
float view_get_draw_width(void);
void view_set_draw_color(int colorIdx);
int view_get_draw_color(void);
void view_delete_stroke_near(Vector2 worldPos, float radius);

// ---- selección ----
int view_selection(Idea ***out);
Group *view_selected_group(void);
int view_selected_link(void);
void view_select_all(void);
void view_clear_selection(void);
void view_delete_selected(void);
void view_color_selection(int color);
void view_duplicate(void);
void view_copy(bool cut);
void view_paste(void);
void view_group_selection(void);
void view_group_auto_layout(Group *g);

/** Cursor que pide el lienzo (MOUSE_CURSOR_…) */
int view_cursor(void);

/** Antes de borrar ideas: libera texturas y olvida referencias (lo llama idea_free) */
void view_forget(Idea *i);
/** Rectángulo (mundo) que ocupan todas las tarjetas; false si no hay */
bool view_content_bounds(Rectangle *r);
/** Medidas al día (alto, ancho) */
void view_measure(Idea *i);
