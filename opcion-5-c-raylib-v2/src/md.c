#include "md.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "model.h"

// ---------------------------------------------------------------------------
// Memoria del texto colocado
// ---------------------------------------------------------------------------

static int buf_add(MdLayout *m, const char *s, int n, bool nul) {
  int need = m->nbuf + n + 1;
  if (need > m->cbuf) {
    m->cbuf = need * 2 + 64;
    m->buf = realloc(m->buf, (size_t)m->cbuf);
  }
  int at = m->nbuf;
  memcpy(m->buf + at, s, (size_t)n);
  m->nbuf += n;
  if (nul) m->buf[m->nbuf++] = 0;
  return at;
}

static MdRun *run_add(MdLayout *m) {
  if (m->n == m->cap) {
    m->cap = m->cap ? m->cap * 2 : 32;
    m->runs = realloc(m->runs, sizeof(MdRun) * (size_t)m->cap);
  }
  MdRun *r = &m->runs[m->n++];
  memset(r, 0, sizeof *r);
  r->payload = -1;
  return r;
}

static void deco_add(MdLayout *m, DecoKind k, Rectangle r, int task) {
  if (m->nd == m->cd) {
    m->cd = m->cd ? m->cd * 2 : 8;
    m->deco = realloc(m->deco, sizeof(MdDeco) * (size_t)m->cd);
  }
  m->deco[m->nd++] = (MdDeco){k, r, task};
}

void md_free(MdLayout *m) {
  free(m->buf);
  free(m->runs);
  free(m->deco);
  memset(m, 0, sizeof *m);
}

// ---------------------------------------------------------------------------
// Dentro de la línea: negrita, cursiva, código, tachado, [[enlace]], #etiqueta, https://
// ---------------------------------------------------------------------------

typedef struct {
  const char *t; // texto a mostrar
  int len;
  int flags;
  const char *payload; // etiqueta / destino / dirección (terminado en '\0'), o NULL
} Span;

typedef struct {
  Span s[200];
  int n;
  char arena[4096]; // textos nuevos (direcciones acortadas, etiquetas en minúsculas)
  int used;
} Spans;

static const char *arena_put(Spans *sp, const char *s, int n) {
  if (sp->used + n + 1 > (int)sizeof sp->arena) return "";
  char *d = sp->arena + sp->used;
  memcpy(d, s, (size_t)n);
  d[n] = 0;
  sp->used += n + 1;
  return d;
}

static void span(Spans *sp, const char *t, int len, int flags, const char *payload) {
  if (len <= 0 || sp->n == 200) return;
  sp->s[sp->n++] = (Span){t, len, flags, payload};
}

static int tag_char(const unsigned char *s) {
  if (isalnum(*s) || *s == '_' || *s == '-' || *s == '/') return 1;
  if (*s < 0xC0) return 0;
  int n = *s >= 0xF0 ? 4 : *s >= 0xE0 ? 3 : 2;
  for (int k = 1; k < n; k++)
    if ((s[k] & 0xC0) != 0x80) return 0;
  if ((n == 3 && *s == 0xE2) || (n == 2 && *s == 0xC2)) return 0;
  return n;
}

static int find_char(const char *s, int from, int n, char c) {
  for (int k = from; k < n; k++)
    if (s[k] == c) return k;
  return -1;
}

static void parse_inline(const char *s, int n, Spans *sp) {
  sp->n = 0;
  sp->used = 0;
  int last = 0, i = 0;
  while (i < n) {
    int end = -1, flags = 0;
    const char *t = NULL, *payload = NULL;
    int tlen = 0;
    char c = s[i];
    if (c == '*' && i + 1 < n && s[i + 1] == '*') {
      int j = find_char(s, i + 2, n, '*');
      if (j > i + 2 && j + 1 < n && s[j + 1] == '*') t = s + i + 2, tlen = j - i - 2, end = j + 2, flags = MD_BOLD;
    }
    if (end < 0 && c == '*' && i + 1 < n && s[i + 1] != '*' && s[i + 1] != ' ') {
      int j = find_char(s, i + 1, n, '*');
      if (j > i + 1) t = s + i + 1, tlen = j - i - 1, end = j + 1, flags = MD_ITALIC;
    }
    if (end < 0 && c == '`') {
      int j = find_char(s, i + 1, n, '`');
      if (j > i + 1) t = s + i + 1, tlen = j - i - 1, end = j + 1, flags = MD_CODE;
    }
    if (end < 0 && c == '~' && i + 1 < n && s[i + 1] == '~') {
      int j = find_char(s, i + 2, n, '~');
      if (j > i + 2 && j + 1 < n && s[j + 1] == '~') t = s + i + 2, tlen = j - i - 2, end = j + 2, flags = MD_STRIKE;
    }
    if (end < 0 && c == '[' && i + 1 < n && s[i + 1] == '[') {
      int j = i + 2;
      while (j < n && s[j] != '[' && s[j] != ']' && s[j] != '\n') j++;
      if (j + 1 < n && s[j] == ']' && s[j + 1] == ']' && j - i - 2 >= 1 && j - i - 2 <= 120) {
        int a = i + 2, b = j;
        while (a < b && s[a] == ' ') a++;
        while (b > a && s[b - 1] == ' ') b--;
        if (b > a) {
          t = s + a, tlen = b - a, end = j + 2, flags = MD_WIKI;
          payload = arena_put(sp, t, tlen);
        }
      }
    }
    if (end < 0 && c == '#' && (i == 0 || strchr(" \t(,;", s[i - 1]))) {
      int j = i + 1, k;
      while (j < n && (k = tag_char((const unsigned char *)s + j)) > 0) j += k;
      if (j > i + 1) {
        t = s + i, tlen = j - i, end = j, flags = MD_TAG;
        char low[128];
        int len = j - i - 1 < 127 ? j - i - 1 : 127;
        char raw[128];
        memcpy(raw, s + i + 1, (size_t)len);
        raw[len] = 0;
        lower_copy(low, raw, sizeof low);
        payload = arena_put(sp, low, (int)strlen(low));
      }
    }
    if (end < 0 && (c == 'h' || c == 'H') && (strncmp(s + i, "http://", 7) == 0 || strncmp(s + i, "https://", 8) == 0)) {
      int scheme = s[i + 4] == 's' ? 8 : 7;
      int j = i + scheme;
      while (j < n && !strchr(" \t\n<>()", s[j])) j++;
      while (j > i + scheme + 1 && strchr(".,;:!?'\"", s[j - 1])) j--;
      if (j >= i + scheme + 2) {
        end = j, flags = MD_URL;
        payload = arena_put(sp, s + i, j - i);
        // como shortUrl(): sin "https://www." y como mucho 38 caracteres
        const char *u = s + i + scheme;
        int ul = j - i - scheme;
        if (ul > 4 && strncmp(u, "www.", 4) == 0) u += 4, ul -= 4;
        char shortu[64];
        if (ul > 38) {
          int cut = 36;
          while (cut > 0 && ((unsigned char)u[cut] & 0xC0) == 0x80) cut--;
          memcpy(shortu, u, (size_t)cut);
          memcpy(shortu + cut, "…", 3);
          ul = cut + 3;
        } else memcpy(shortu, u, (size_t)ul);
        t = arena_put(sp, shortu, ul);
        tlen = ul;
      }
    }
    if (end < 0) {
      i++;
      while (i < n && ((unsigned char)s[i] & 0xC0) == 0x80) i++;
      continue;
    }
    span(sp, s + last, i - last, 0, NULL);
    span(sp, t, tlen, flags, payload);
    i = last = end;
  }
  span(sp, s + last, n - last, 0, NULL);
}

// ---------------------------------------------------------------------------
// Colocar en líneas
// ---------------------------------------------------------------------------

typedef struct {
  MdLayout *m;
  const MdStyle *st;
  float y, x, x0, lh;
  float right; // fin del último trozo con tinta
  int lineRun, lineDeco, lines;
  int lastSpan; // para unir palabras del mismo trozo en un solo "run"
  bool full;
} Ctx;

static void center_line(Ctx *c) {
  if (!c->st->center) return;
  float left = INFINITY;
  for (int k = c->lineRun; k < c->m->n; k++) left = fminf(left, c->m->runs[k].x);
  for (int k = c->lineDeco; k < c->m->nd; k++) left = fminf(left, c->m->deco[k].r.x);
  if (!isfinite(left)) return;
  float dx = (c->st->width - (c->right - left)) / 2 - left;
  for (int k = c->lineRun; k < c->m->n; k++) c->m->runs[k].x += dx;
  for (int k = c->lineDeco; k < c->m->nd; k++) c->m->deco[k].r.x += dx;
}

static void end_line(Ctx *c) {
  center_line(c);
  c->y += c->lh;
  c->x = c->x0;
  c->right = c->x0;
  c->lineRun = c->m->n;
  c->lineDeco = c->m->nd;
  c->lastSpan = -1;
  c->lines++;
  if (c->st->maxLines && c->lines >= c->st->maxLines) c->full = true;
}

static FontId span_font(const MdStyle *st, int flags, bool heading) {
  if (flags & MD_CODE) return st->code;
  if (flags & (MD_TAG | MD_WIKI)) return st->semibold;
  if (heading || (flags & MD_BOLD)) return st->bold;
  return st->regular;
}

static float span_pad(int flags) { return flags & (MD_CODE | MD_TAG) ? 4 : 0; }

/** Pone un trozo de texto (sin espacios) en la línea; corta palabras demasiado largas */
static void place_word(Ctx *c, const Span *s, int spanId, int from, int to, FontId fid, float size, int flags, int payload) {
  Font f = text_world(fid);
  float pad = span_pad(flags);
  while (from < to && !c->full) {
    float w = text_width(f, size, s->t + from, to - from) + 2 * pad;
    if (c->x + w > c->st->width + 0.5f && c->x > c->x0 + 0.5f) {
      end_line(c);
      continue;
    }
    int cut = to;
    if (c->x + w > c->st->width + 0.5f) {
      // no cabe ni en una línea vacía: se corta por caracteres
      cut = from;
      while (cut < to) {
        int nx = utf8_next(s->t, cut);
        if (nx > to || c->x + text_width(f, size, s->t + from, nx - from) + 2 * pad > c->st->width) break;
        cut = nx;
      }
      if (cut == from) cut = utf8_next(s->t, from);
      w = text_width(f, size, s->t + from, cut - from) + 2 * pad;
    }
    MdRun *r = run_add(c->m);
    r->x = c->x + pad;
    r->y = c->y;
    r->w = w - 2 * pad;
    r->size = size;
    r->lh = c->lh;
    r->flags = flags;
    r->font = fid;
    r->payload = payload;
    r->start = buf_add(c->m, s->t + from, cut - from, false);
    r->len = cut - from;
    c->x += w;
    c->right = c->x;
    c->lastSpan = spanId;
    from = cut;
  }
}

static void place_spans(Ctx *c, Spans *sp, float size, int baseFlags, bool heading) {
  for (int k = 0; k < sp->n && !c->full; k++) {
    Span *s = &sp->s[k];
    int flags = s->flags | baseFlags;
    FontId fid = span_font(c->st, flags, heading);
    Font f = text_world(fid);
    float fsize = flags & (MD_CODE | MD_TAG) ? size * 0.92f : size;
    int payload = s->payload ? buf_add(c->m, s->payload, (int)strlen(s->payload), true) : -1;
    // etiquetas y código van enteros (con su "pastilla"), si caben
    if ((flags & (MD_CODE | MD_TAG)) && text_width(f, fsize, s->t, s->len) + 8 <= c->st->width - c->x0) {
      place_word(c, s, k, 0, s->len, fid, fsize, flags, payload);
      continue;
    }
    int i = 0;
    while (i < s->len && !c->full) {
      if (s->t[i] == ' ' || s->t[i] == '\t') {
        if (c->x > c->x0) c->x += text_width(f, fsize, " ", 1);
        i++;
        continue;
      }
      int j = i;
      while (j < s->len && s->t[j] != ' ' && s->t[j] != '\t') j++;
      place_word(c, s, k, i, j, fid, fsize, flags, payload);
      i = j;
    }
  }
}

void md_layout(MdLayout *m, const char *src, const MdStyle *st) {
  m->nbuf = m->n = m->nd = 0;
  m->h = 0;
  static Spans sp; // grande: fuera de la pila
  Ctx c = {.m = m, .st = st, .lastSpan = -1};
  float size = st->size;
  int task = 0;

  // las líneas vacías del final no ocupan sitio
  int total = (int)strlen(src);
  while (total > 0 && (src[total - 1] == '\n' || src[total - 1] == ' ' || src[total - 1] == '\r' || src[total - 1] == '\t')) total--;

  for (int p = 0; p < total && !c.full;) {
    int e = p;
    while (e < total && src[e] != '\n') e++;
    // sangría (para anidar listas) y línea sin espacios a los lados
    int indent = 0, a = p;
    while (a < e && (src[a] == ' ' || src[a] == '\t')) indent += src[a++] == '\t' ? 2 : 1;
    int b = e;
    while (b > a && (src[b - 1] == ' ' || src[b - 1] == '\r' || src[b - 1] == '\t')) b--;
    const char *line = src + a;
    int n = b - a;
    int depth = indent / 2 > 4 ? 4 : indent / 2;
    p = e + 1;

    c.lh = size * 1.45f;
    c.x0 = c.x = c.right = 0;
    c.lineRun = m->n;
    c.lineDeco = m->nd;
    c.lastSpan = -1;

    if (n == 0) {
      c.y += size * 0.55f;
      continue;
    }
    bool hr = n >= 3;
    for (int k = 0; k < n && hr; k++) hr = line[k] == line[0] && (line[0] == '-' || line[0] == '*');
    if (hr) {
      deco_add(m, DECO_HR, (Rectangle){0, c.y + 6, st->width, 1}, 0);
      c.y += 13;
      continue;
    }
    int hashes = 0;
    while (hashes < n && hashes < 4 && line[hashes] == '#') hashes++;
    if (hashes >= 1 && hashes <= 3 && hashes < n && line[hashes] == ' ') {
      static const float K[] = {1.35f, 1.18f, 1.05f};
      float hs = size * K[hashes - 1];
      c.y += 2;
      c.lh = hs * 1.25f;
      parse_inline(line + hashes + 1, n - hashes - 1, &sp);
      place_spans(&c, &sp, hs, 0, true);
      end_line(&c);
      c.y += 2;
      continue;
    }
    float ind = depth * 14.0f;
    Font reg = text_world(st->regular);
    if (n >= 5 && strchr("-*+", line[0]) && line[1] == ' ' && line[2] == '[' && strchr(" xX", line[3]) && line[4] == ']' &&
        (n == 5 || line[5] == ' ')) {
      bool done = line[3] != ' ';
      deco_add(m, done ? DECO_CHECK_DONE : DECO_CHECK, (Rectangle){ind, c.y + size * 0.22f + (c.lh - size * 1.2f) / 2, 13, 13}, task++);
      c.x0 = c.x = c.right = ind + 13 + 6;
      int skip = n > 5 ? 6 : 5;
      parse_inline(line + skip, n - skip, &sp);
      place_spans(&c, &sp, size, done ? MD_DONE : 0, false);
      end_line(&c);
      continue;
    }
    bool li = n >= 2 && strchr("-*+", line[0]) && line[1] == ' ';
    int digits = 0;
    while (digits < n && digits < 4 && isdigit((unsigned char)line[digits])) digits++;
    bool ol = !li && digits >= 1 && digits <= 3 && digits + 1 < n && (line[digits] == '.' || line[digits] == ')') && line[digits + 1] == ' ';
    if (li || ol) {
      // viñeta: "•" o "3."
      char bullet[8];
      int bl = li ? 3 : digits + 1;
      if (li) memcpy(bullet, "•", 3);
      else {
        memcpy(bullet, line, (size_t)digits);
        bullet[digits] = '.';
      }
      float bw = fmaxf(text_width(reg, size, bullet, bl), size * 0.7f);
      MdRun *r = run_add(m);
      r->x = ind;
      r->y = c.y;
      r->w = text_width(reg, size, bullet, bl);
      r->size = size;
      r->lh = c.lh;
      r->flags = MD_DIM;
      r->font = st->regular;
      r->start = buf_add(m, bullet, bl, false);
      r->len = bl;
      c.x0 = c.x = c.right = ind + bw + 6;
      int skip = li ? 2 : digits + 2;
      parse_inline(line + skip, n - skip, &sp);
      place_spans(&c, &sp, size, 0, false);
      end_line(&c);
      continue;
    }
    if (line[0] == '>') {
      int skip = n > 1 && line[1] == ' ' ? 2 : 1;
      float y0 = c.y;
      c.x0 = c.x = c.right = 11;
      parse_inline(line + skip, n - skip, &sp);
      place_spans(&c, &sp, size, MD_QUOTE | MD_ITALIC, false);
      end_line(&c);
      deco_add(m, DECO_QUOTE, (Rectangle){0, y0 + 2, 3, c.y - y0 - 4}, 0);
      continue;
    }
    parse_inline(line, n, &sp);
    place_spans(&c, &sp, size, 0, false);
    end_line(&c);
  }
  m->h = c.y;
}

// ---------------------------------------------------------------------------
// Dibujo y clics
// ---------------------------------------------------------------------------

static Color fade(Color c, float a) { return (Color){c.r, c.g, c.b, (unsigned char)(c.a * a)}; }

static void pill(Rectangle r, float radius, Color c) {
  float m = fminf(r.width, r.height);
  DrawRectangleRounded(r, fminf(1, 2 * radius / m), 6, c);
}

static Rectangle run_box(const MdRun *r) {
  float pad = span_pad(r->flags);
  float ty = r->y + (r->lh - r->size) / 2;
  return (Rectangle){r->x - pad, ty - 1, r->w + 2 * pad, r->size * 1.28f};
}

void md_draw(const MdLayout *m, float x, float y, Color fg, Color accent, float alpha, const char *activeTag, Vector2 mouse) {
  Color gray = {127, 127, 127, 255};
  for (int k = 0; k < m->nd; k++) {
    const MdDeco *d = &m->deco[k];
    Rectangle r = {x + d->r.x, y + d->r.y, d->r.width, d->r.height};
    switch (d->kind) {
    case DECO_HR:
      DrawRectangleRec(r, fade(fg, 0.25f * alpha));
      break;
    case DECO_QUOTE:
      DrawRectangleRec(r, fade(fg, 0.8f * alpha));
      break;
    case DECO_CHECK:
    case DECO_CHECK_DONE: {
      bool hov = CheckCollisionPointRec(mouse, (Rectangle){d->r.x - 3, d->r.y - 3, 19, 19});
      if (d->kind == DECO_CHECK_DONE) {
        pill(r, 3, fade(fg, alpha));
        // la "palomita"
        Vector2 p1 = {r.x + 3, r.y + 6.8f}, p2 = {r.x + 5.5f, r.y + 9.5f}, p3 = {r.x + 10.2f, r.y + 3.6f};
        Color tick = fg.r + fg.g + fg.b > 384 ? (Color){20, 20, 20, 255} : WHITE; // contraste con el relleno
        DrawLineEx(p1, p2, 1.8f, fade(tick, alpha));
        DrawLineEx(p2, p3, 1.8f, fade(tick, alpha));
      } else {
        DrawRectangleRoundedLinesEx(r, 0.45f, 6, 1.5f, fade(fg, (hov ? 1 : 0.7f) * alpha));
      }
      break;
    }
    }
  }
  for (int k = 0; k < m->n; k++) {
    const MdRun *r = &m->runs[k];
    Font f = text_world(r->font);
    float ty = y + r->y + (r->lh - r->size) / 2;
    float tx = x + r->x;
    float a = alpha;
    if (r->flags & MD_DIM) a *= 0.7f;
    if (r->flags & MD_DONE) a *= 0.55f;
    if (r->flags & MD_QUOTE) a *= 0.8f;
    if (r->flags & MD_URL) a *= 0.85f;
    Color c = fade(fg, a);
    Rectangle box = run_box(r);
    bool hov = (r->flags & (MD_TAG | MD_WIKI | MD_URL)) && CheckCollisionPointRec(mouse, box);
    box.x += x;
    box.y += y;
    if (r->flags & MD_CODE) pill(box, 4, fade(gray, 0.18f * alpha));
    if (r->flags & MD_TAG) {
      bool active = activeTag && activeTag[0] && r->payload >= 0 && strcmp(m->buf + r->payload, activeTag) == 0;
      if (active || hov) {
        pill(box, box.height / 2, fade(accent, alpha));
        c = fade((Color){17, 17, 17, 255}, alpha);
      } else pill(box, box.height / 2, fade(gray, 0.18f * alpha));
    } else if (hov) pill(box, 3, fade(gray, 0.18f * alpha));
    if (r->flags & MD_ITALIC) text_draw_italic(f, m->buf + r->start, r->len, tx, ty, r->size, c);
    else text_draw(f, m->buf + r->start, r->len, tx, ty, r->size, c);
    if (r->flags & (MD_STRIKE | MD_DONE)) DrawRectangleRec((Rectangle){tx, ty + r->size * 0.6f, r->w, fmaxf(1, r->size * 0.075f)}, c);
    if (r->flags & MD_WIKI) DrawRectangleRec((Rectangle){tx, ty + r->size * 1.12f, r->w, 1.5f}, c);
    if (r->flags & MD_URL) DrawRectangleRec((Rectangle){tx, ty + r->size * 1.1f, r->w, 1}, c);
  }
}

MdHit md_hit(const MdLayout *m, Vector2 p) {
  for (int k = 0; k < m->nd; k++) {
    const MdDeco *d = &m->deco[k];
    if ((d->kind == DECO_CHECK || d->kind == DECO_CHECK_DONE) &&
        CheckCollisionPointRec(p, (Rectangle){d->r.x - 3, d->r.y - 3, d->r.width + 6, d->r.height + 6}))
      return (MdHit){HIT_TASK, d->task, NULL};
  }
  for (int k = 0; k < m->n; k++) {
    const MdRun *r = &m->runs[k];
    if (r->payload < 0 || !CheckCollisionPointRec(p, run_box(r))) continue;
    HitKind kind = r->flags & MD_TAG ? HIT_TAG : r->flags & MD_WIKI ? HIT_WIKI : HIT_URL;
    return (MdHit){kind, 0, m->buf + r->payload};
  }
  return (MdHit){HIT_NONE, 0, NULL};
}
