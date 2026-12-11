// Fuentes (incluidas en el ejecutable), medir y partir texto en líneas, y edición de texto.
#pragma once
#include "model.h"
#include "raylib.h"

typedef enum { F_CAVEAT_600, F_CAVEAT_700, F_INTER_400, F_INTER_500, F_INTER_600, F_INTER_700, F_INTER_800, F_COUNT } FontId;

void text_init(void);
/** Fuente grande (con mipmaps) para el lienzo: se ve bien a cualquier zoom */
Font text_world(FontId id);
/** Fuente al tamaño exacto en píxeles, para la interfaz (más nítida) */
Font text_ui(FontId id, int px);

float text_width(Font f, float size, const char *s, int len);
void text_draw(Font f, const char *s, int len, float x, float y, float size, Color c);
/** Igual, pero inclinado (cursiva falsa: las fuentes incluidas no tienen cursiva) */
void text_draw_italic(Font f, const char *s, int len, float x, float y, float size, Color c);
/** Dibuja recortando con "…" si no cabe en maxw */
void text_draw_clip(Font f, const char *s, float x, float y, float size, float maxw, Color c);

/** Parte el texto en líneas de como mucho maxw (respeta los saltos de línea; corta palabras largas) */
void text_wrap(Font f, float size, const char *s, float maxw, Lines *out);
/** Posición del cursor (índice en bytes) -> línea y x */
void text_caret_pos(Font f, float size, const char *s, const Lines *ls, int caret, int *line, float *x);
/** Línea y x -> índice del cursor más cercano */
int text_caret_at(Font f, float size, const char *s, const Lines *ls, int line, float x);

// ---------- Edición ----------
int utf8_next(const char *s, int i);
int utf8_prev(const char *s, int i);
/** Teclas comunes de edición: escribir, borrar, flechas (Shift amplía la selección, Ctrl salta
 *  palabras), Ctrl+A, Ctrl+C/X/V. `*anchor` es el otro extremo de la selección (== *caret si no hay).
 *  Devuelve true si cambió el texto. *s se reasigna con realloc. */
bool text_edit_keys(char **s, int *caret, int *anchor, bool multiline);
/** Mueve el cursor a `to`; con Shift pulsado amplía la selección, si no la quita */
void text_move_caret(int *caret, int *anchor, int to);
/** Borra el texto seleccionado (si hay). Devuelve true si borró algo. */
bool text_delete_selection(char **s, int *caret, int *anchor);
/** Índice (en bytes) más cercano a la x dada, en un texto de una línea */
int text_index_at(Font f, float size, const char *s, float x);

/** El icono de la ventana (PNG incluido en el ejecutable) */
const unsigned char *app_icon_png(int *size);

/** Modo de prueba: escribe un carácter como si viniera del teclado */
void text_inject(int cp);
/** Siguiente carácter escrito (o inyectado por el modo de prueba); 0 si no hay */
int text_next_char(void);
