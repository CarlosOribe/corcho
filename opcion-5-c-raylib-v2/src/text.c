#include "text.h"

#include <stdlib.h>
#include <string.h>

#include "assets_data.h"
#include "rlgl.h"

#define WORLD_PX 72 // tamaño al que se rasterizan las fuentes del lienzo

static const unsigned char *FONT_DATA[F_COUNT] = {asset_caveat_600_ttf, asset_caveat_700_ttf, asset_inter_400_ttf, asset_inter_500_ttf,
                                                  asset_inter_600_ttf,  asset_inter_700_ttf,  asset_inter_800_ttf};
static const int FONT_SIZE[F_COUNT] = {sizeof asset_caveat_600_ttf, sizeof asset_caveat_700_ttf, sizeof asset_inter_400_ttf,
                                       sizeof asset_inter_500_ttf,  sizeof asset_inter_600_ttf,  sizeof asset_inter_700_ttf,
                                       sizeof asset_inter_800_ttf};

static Font world[F_COUNT];
static bool worldLoaded[F_COUNT];

typedef struct {
  FontId id;
  int px;
  Font font;
} UiFont;
static UiFont uiFonts[32];
static int nUi;

static int codepoints[400];
static int nCodepoints;

void text_init(void) {
  // Latín básico + Latín-1 (tildes, ñ, ¿¡) + algunos signos tipográficos
  for (int c = 32; c < 127; c++) codepoints[nCodepoints++] = c;
  for (int c = 160; c < 256; c++) codepoints[nCodepoints++] = c;
  static const int extra[] = {0x152, 0x153, 0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D,
                              0x2022, 0x2026, 0x20AC, 0x2191, 0x2193, 0x2212};
  for (size_t k = 0; k < sizeof extra / sizeof *extra; k++) codepoints[nCodepoints++] = extra[k];
}

static Font load(FontId id, int px) {
  return LoadFontFromMemory(".ttf", FONT_DATA[id], FONT_SIZE[id], px, codepoints, nCodepoints);
}

Font text_world(FontId id) {
  if (!worldLoaded[id]) {
    world[id] = load(id, WORLD_PX);
    // mipmaps: el texto se ve limpio también al alejar el zoom
    GenTextureMipmaps(&world[id].texture);
    SetTextureFilter(world[id].texture, TEXTURE_FILTER_TRILINEAR);
    worldLoaded[id] = true;
  }
  return world[id];
}

Font text_ui(FontId id, int px) {
  for (int k = 0; k < nUi; k++)
    if (uiFonts[k].id == id && uiFonts[k].px == px) return uiFonts[k].font;
  if (nUi == 32) return text_world(id);
  Font f = load(id, px);
  SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
  uiFonts[nUi++] = (UiFont){id, px, f};
  return f;
}

// ---------- UTF-8 ----------

int utf8_next(const char *s, int i) {
  if (!s[i]) return i;
  i++;
  while ((s[i] & 0xC0) == 0x80) i++;
  return i;
}

int utf8_prev(const char *s, int i) {
  if (i <= 0) return 0;
  i--;
  while (i > 0 && (s[i] & 0xC0) == 0x80) i--;
  return i;
}

static float glyph_advance(Font f, int cp) {
  int g = GetGlyphIndex(f, cp);
  return f.glyphs[g].advanceX ? (float)f.glyphs[g].advanceX : f.recs[g].width + (float)f.glyphs[g].offsetX;
}

// ---------- Medir y dibujar ----------

float text_width(Font f, float size, const char *s, int len) {
  float w = 0;
  for (int i = 0; i < len;) {
    int n = 0;
    int cp = GetCodepointNext(s + i, &n);
    w += glyph_advance(f, cp);
    i += n > 0 ? n : 1;
  }
  return w * size / (float)f.baseSize;
}

void text_draw(Font f, const char *s, int len, float x, float y, float size, Color c) {
  float scale = size / (float)f.baseSize;
  for (int i = 0; i < len;) {
    int n = 0;
    int cp = GetCodepointNext(s + i, &n);
    if (cp != ' ' && cp != '\t') DrawTextCodepoint(f, cp, (Vector2){x, y}, size, c);
    x += glyph_advance(f, cp) * scale;
    i += n > 0 ? n : 1;
  }
}

void text_draw_italic(Font f, const char *s, int len, float x, float y, float size, Color c) {
  float scale = size / (float)f.baseSize, pad = (float)f.glyphPadding;
  float base = y + size * 0.8f, skew = 0.21f;
  float tw = (float)f.texture.width, th = (float)f.texture.height;
  rlSetTexture(f.texture.id);
  for (int i = 0; i < len;) {
    int n = 0;
    int cp = GetCodepointNext(s + i, &n);
    int g = GetGlyphIndex(f, cp);
    if (cp != ' ' && cp != '\t') {
      rlCheckRenderBatchLimit(4);
      rlSetTexture(f.texture.id);
      Rectangle r = f.recs[g];
      float gx = x + (f.glyphs[g].offsetX - pad) * scale, gy = y + (f.glyphs[g].offsetY - pad) * scale;
      float gw = (r.width + 2 * pad) * scale, gh = (r.height + 2 * pad) * scale;
      float u0 = (r.x - pad) / tw, v0 = (r.y - pad) / th, u1 = (r.x + r.width + pad) / tw, v1 = (r.y + r.height + pad) / th;
      float st = (base - gy) * skew, sb = (base - gy - gh) * skew; // arriba se desplaza a la derecha
      rlBegin(RL_QUADS);
      rlColor4ub(c.r, c.g, c.b, c.a);
      rlNormal3f(0, 0, 1);
      rlTexCoord2f(u0, v0);
      rlVertex2f(gx + st, gy);
      rlTexCoord2f(u0, v1);
      rlVertex2f(gx + sb, gy + gh);
      rlTexCoord2f(u1, v1);
      rlVertex2f(gx + gw + sb, gy + gh);
      rlTexCoord2f(u1, v0);
      rlVertex2f(gx + gw + st, gy);
      rlEnd();
    }
    x += glyph_advance(f, cp) * scale;
    i += n > 0 ? n : 1;
  }
  rlSetTexture(0);
}

void text_draw_clip(Font f, const char *s, float x, float y, float size, float maxw, Color c) {
  int len = (int)strlen(s);
  if (text_width(f, size, s, len) <= maxw) {
    text_draw(f, s, len, x, y, size, c);
    return;
  }
  float ell = text_width(f, size, "…", 3);
  int i = 0;
  while (s[i]) {
    int nx = utf8_next(s, i);
    if (text_width(f, size, s, nx) + ell > maxw) break;
    i = nx;
  }
  text_draw(f, s, i, x, y, size, c);
  text_draw(f, "…", 3, x + text_width(f, size, s, i), y, size, c);
}

// ---------- Partir en líneas ----------

static void lines_push(Lines *l, int start, int len) {
  if (l->n == l->cap) {
    l->cap = l->cap ? l->cap * 2 : 8;
    l->start = realloc(l->start, sizeof(int) * l->cap);
    l->len = realloc(l->len, sizeof(int) * l->cap);
  }
  l->start[l->n] = start;
  l->len[l->n] = len;
  l->n++;
}

void text_wrap(Font f, float size, const char *s, float maxw, Lines *out) {
  out->n = 0;
  float scale = size / (float)f.baseSize;
  int lineStart = 0;
  int lastSpace = -1; // posición del último espacio en la línea actual
  float w = 0;
  int i = 0;
  while (1) {
    if (!s[i] || s[i] == '\n') {
      lines_push(out, lineStart, i - lineStart);
      if (!s[i]) break;
      i++;
      lineStart = i;
      lastSpace = -1;
      w = 0;
      continue;
    }
    int n = 0;
    int cp = GetCodepointNext(s + i, &n);
    if (n <= 0) n = 1;
    float adv = glyph_advance(f, cp) * scale;
    if (cp == ' ') {
      lastSpace = i;
      w += adv;
      i += n;
      continue;
    }
    if (w + adv > maxw && i > lineStart) {
      if (lastSpace >= lineStart) {
        // cortar en el último espacio (el espacio no se dibuja)
        lines_push(out, lineStart, lastSpace - lineStart);
        lineStart = lastSpace + 1;
      } else {
        // palabra más larga que la línea: se corta la palabra
        lines_push(out, lineStart, i - lineStart);
        lineStart = i;
      }
      lastSpace = -1;
      w = text_width(f, size, s + lineStart, i - lineStart);
      continue;
    }
    w += adv;
    i += n;
  }
}

void text_caret_pos(Font f, float size, const char *s, const Lines *ls, int caret, int *line, float *x) {
  int l = 0;
  // la última línea que empieza antes o en el cursor
  for (int k = 0; k < ls->n; k++)
    if (ls->start[k] <= caret) l = k;
  int end = ls->start[l] + ls->len[l];
  int upto = caret < end ? caret : end;
  *line = l;
  *x = text_width(f, size, s + ls->start[l], upto - ls->start[l]);
}

int text_caret_at(Font f, float size, const char *s, const Lines *ls, int line, float x) {
  if (line < 0) return 0;
  if (line >= ls->n) line = ls->n - 1;
  int i = ls->start[line], end = i + ls->len[line];
  float w = 0;
  while (i < end) {
    int nx = utf8_next(s, i);
    float cw = text_width(f, size, s + i, nx - i);
    if (x < w + cw / 2) break;
    w += cw;
    i = nx;
  }
  return i;
}

// ---------- Edición ----------

static void insert(char **s, int *caret, const char *txt, int len) {
  int n = (int)strlen(*s);
  *s = realloc(*s, (size_t)n + len + 1);
  memmove(*s + *caret + len, *s + *caret, (size_t)(n - *caret + 1));
  memcpy(*s + *caret, txt, (size_t)len);
  *caret += len;
}

static void erase(char **s, int from, int to) {
  int n = (int)strlen(*s);
  memmove(*s + from, *s + to, (size_t)(n - to + 1));
}

static bool pressed(int key) { return IsKeyPressed(key) || IsKeyPressedRepeat(key); }

// Caracteres inyectados por el modo de prueba (las teclas reproducidas no generan texto)
static int injected[64], nInjected;
void text_inject(int cp) {
  if (nInjected < 64) injected[nInjected++] = cp;
}
int text_next_char(void) {
  if (nInjected) {
    int cp = injected[0];
    memmove(injected, injected + 1, sizeof(int) * (size_t)--nInjected);
    return cp;
  }
  return GetCharPressed();
}

// Copia propia de lo último copiado: si el sistema no tiene portapapeles (p. ej. un Wayland sin
// gestor de portapapeles), pegar sigue funcionando dentro de la app
static char *localText;
static void copy_text(const char *s, int n) {
  free(localText);
  localText = malloc((size_t)n + 1);
  memcpy(localText, s, (size_t)n);
  localText[n] = 0;
  SetClipboardText(localText);
}

static bool shift_held(void) { return IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT); }

void text_move_caret(int *caret, int *anchor, int to) {
  *caret = to;
  if (!shift_held()) *anchor = to;
}

bool text_delete_selection(char **s, int *caret, int *anchor) {
  if (*caret == *anchor) return false;
  int a = *caret < *anchor ? *caret : *anchor, b = *caret < *anchor ? *anchor : *caret;
  erase(s, a, b);
  *caret = *anchor = a;
  return true;
}

int text_index_at(Font f, float size, const char *s, float x) {
  int i = 0;
  float w = 0;
  while (s[i]) {
    int nx = utf8_next(s, i);
    float cw = text_width(f, size, s + i, nx - i);
    if (x < w + cw / 2) break;
    w += cw;
    i = nx;
  }
  return i;
}

static bool is_word(char c) { return c != ' ' && c != '\n' && c != '\t'; }

/** Salto de palabra (Ctrl+flechas): hasta el principio de la palabra anterior o el final de la siguiente */
static int word_left(const char *s, int i) {
  while (i > 0 && !is_word(s[i - 1])) i--;
  while (i > 0 && is_word(s[i - 1])) i = utf8_prev(s, i);
  return i;
}
static int word_right(const char *s, int i) {
  while (s[i] && !is_word(s[i])) i++;
  while (s[i] && is_word(s[i])) i = utf8_next(s, i);
  return i;
}

bool text_edit_keys(char **s, int *caret, int *anchor, bool multiline) {
  bool changed = false;
  bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
  int len = (int)strlen(*s);
  if (*caret > len) *caret = len;
  if (*anchor > len || *anchor < 0) *anchor = *caret;
  int cp;
  while ((cp = text_next_char()) > 0) {
    if (ctrl) continue;
    int n = 0;
    const char *u = CodepointToUTF8(cp, &n);
    text_delete_selection(s, caret, anchor); // escribir sustituye lo seleccionado
    insert(s, caret, u, n);
    *anchor = *caret;
    changed = true;
  }
  if (pressed(KEY_BACKSPACE)) {
    if (text_delete_selection(s, caret, anchor)) changed = true;
    else if (*caret > 0) {
      int p = ctrl ? word_left(*s, *caret) : utf8_prev(*s, *caret); // Ctrl+Retroceso: palabra anterior
      erase(s, p, *caret);
      *caret = *anchor = p;
      changed = true;
    }
  }
  if (pressed(KEY_DELETE)) {
    if (text_delete_selection(s, caret, anchor)) changed = true;
    else if ((*s)[*caret]) {
      int to = ctrl ? word_right(*s, *caret) : utf8_next(*s, *caret);
      erase(s, *caret, to);
      changed = true;
    }
  }
  bool sel = *caret != *anchor;
  int lo = *caret < *anchor ? *caret : *anchor, hi = *caret < *anchor ? *anchor : *caret;
  if (pressed(KEY_LEFT)) {
    // sin Shift y con selección: el cursor va al principio de lo seleccionado
    if (sel && !shift_held() && !ctrl) text_move_caret(caret, anchor, lo);
    else text_move_caret(caret, anchor, ctrl ? word_left(*s, *caret) : utf8_prev(*s, *caret));
  }
  if (pressed(KEY_RIGHT)) {
    if (sel && !shift_held() && !ctrl) text_move_caret(caret, anchor, hi);
    else text_move_caret(caret, anchor, ctrl ? word_right(*s, *caret) : utf8_next(*s, *caret));
  }
  if (ctrl && IsKeyPressed(KEY_A)) {
    *anchor = 0;
    *caret = (int)strlen(*s);
  }
  if (ctrl && (IsKeyPressed(KEY_C) || IsKeyPressed(KEY_X))) {
    // copia lo seleccionado; sin selección, el campo entero
    if (sel) {
      copy_text(*s + lo, hi - lo);
      if (IsKeyPressed(KEY_X)) {
        text_delete_selection(s, caret, anchor);
        changed = true;
      }
    } else if (IsKeyPressed(KEY_C)) copy_text(*s, (int)strlen(*s));
  }
  if (ctrl && IsKeyPressed(KEY_V)) {
    const char *clip = GetClipboardText();
    if (!clip || !*clip) clip = localText;
    if (clip && *clip) {
      // en campos de una línea, los saltos de línea se cambian por espacios
      int n = (int)strlen(clip);
      char *tmp = malloc((size_t)n + 1);
      int w = 0;
      for (int k = 0; k < n; k++) {
        char c = clip[k];
        if (c == '\r') continue;
        if (c == '\n' && !multiline) c = ' ';
        if (c == '\t') c = ' ';
        tmp[w++] = c;
      }
      text_delete_selection(s, caret, anchor);
      insert(s, caret, tmp, w);
      *anchor = *caret;
      free(tmp);
      changed = true;
    }
  }
  return changed;
}

const unsigned char *app_icon_png(int *size) {
  *size = (int)sizeof asset_icon_png;
  return asset_icon_png;
}
