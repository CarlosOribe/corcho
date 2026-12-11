// Iconos dibujados con líneas (las fuentes incluidas no traen flechas ni emojis).
#pragma once
#include "raylib.h"

typedef enum {
  IC_UNDO,
  IC_REDO,
  IC_BACK,
  IC_CHEVRON,
  IC_FOCUS,
  IC_OPEN, // ↗
  IC_CLIP,
  IC_REFRESH,
  IC_TRASH,
  IC_FOLDER,
  IC_SWAP,
  IC_PLUS,
  IC_GLOBE,
  IC_BOARD,
  IC_COPY,
  IC_ZONE,
  IC_NOTE,
  IC_MINI,
  IC_TITLE,
  IC_PHOTO,
  IC_TASKS,
  IC_SCISSORS,
  IC_CODE,
  IC_MORE,
  IC_FIT,
  IC_MINUS,
  IC_SEARCH,
} IconId;

/** Dibuja el icono centrado en c, en una caja de s x s */
void icon_draw(IconId id, Vector2 c, float s, Color col);
