// Interfaz sobre el lienzo: barra, menús, búsqueda, barras de abajo, zoom y minimapa.
#pragma once
#include <stdbool.h>

#include "model.h"
#include "raylib.h"

void ui_init(void);
/** Calcula dónde va cada panel (antes de procesar el ratón) */
void ui_layout(void);
/** ¿El ratón está sobre algún panel o hay un menú abierto? Entonces el lienzo no lo recibe */
bool ui_mouse_over(void);
/** ¿El teclado lo usa algún campo de texto de la interfaz? */
bool ui_keyboard_taken(void);
/** Dibuja la interfaz y atiende sus clics */
void ui_frame(void);

/** Menú para enlazar una idea con otro tablero (botón de la tarjeta) */
void ui_open_link_menu(Idea *i, Vector2 screen);
/** Pone el cursor en el nombre de la zona seleccionada (doble clic en la zona) */
void ui_edit_zone_title(void);
/** Cierra menús y campos (al cambiar de tablero) */
void ui_reset(void);
