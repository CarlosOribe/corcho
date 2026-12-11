#include "model.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "platform.h"

const char *THEME_IDS[THEME_COUNT] = {"corcho", "pizarra", "papel", "neon", "blueprint", "nordico", "obsidiana", "cuaderno"};
const char *KIND_IDS[KIND_COUNT] = {"nota", "mini", "titulo", "foto", "web", "codigo"};
const char *KIND_NAMES[KIND_COUNT] = {"Nota", "Nota mini", "Cartulina de título", "Foto (polaroid)", "Enlace web", "Código"};
const float KIND_W[KIND_COUNT] = {230, 150, 360, 250, 270, 320};
const char *LINK_IDS[LINK_KIND_COUNT] = {"rel", "causa", "depende", "apoya", "contradice", "ortogonal"};
const char *LINK_NAMES[LINK_KIND_COUNT] = {"Relación", "Causa", "Depende de", "Apoya", "Contradice", "Ortogonal 90°"};
const bool LINK_ARROW[LINK_KIND_COUNT] = {false, true, true, true, false, true};

const char *BADGE_NAMES[BADGE_COUNT] = {"Sin sello", "Prioridad", "Bloqueante", "Listo", "Idea", "Destacado"};
const char *BADGE_EMOJIS[BADGE_COUNT] = {"", "🔥", "⚠️", "✅", "💡", "⭐"};

static void no_cache(Idea *i) { (void)i; }
void (*idea_cache_free)(Idea *i) = no_cache;

char *dupstr(const char *s) {
  size_t n = strlen(s ? s : "");
  char *d = malloc(n + 1);
  memcpy(d, s ? s : "", n + 1);
  return d;
}

static unsigned rnd(void) {
  static unsigned long long s = 0;
  if (!s) s = (unsigned long long)plat_now_ms() * 6364136223846793005ULL + 1442695040888963407ULL;
  s = s * 6364136223846793005ULL + 1442695040888963407ULL;
  return (unsigned)(s >> 33);
}

static float random_tilt(void) { return roundf(((float)(rnd() % 6001) / 1000.0f - 3.0f) * 10.0f) / 10.0f; }

float idea_width(const Idea *i) { return i->w > 0 ? i->w : KIND_W[i->kind]; }

// ---------- Ideas ----------

Idea *idea_new(float x, float y, const char *title, const char *body, int color) {
  Idea *i = calloc(1, sizeof *i);
  plat_uuid(i->id);
  i->x = x;
  i->y = y;
  i->title = dupstr(title ? title : "Nueva idea");
  i->body = dupstr(body);
  i->color = color >= 0 ? color : (int)(rnd() % COLOR_COUNT);
  i->tilt = random_tilt();
  i->layoutGen = -1;
  return i;
}

static void lines_free(Lines *l) {
  free(l->start);
  free(l->len);
  memset(l, 0, sizeof *l);
}

static void att_free(Attachment *a) {
  free(a->name);
  free(a->stored);
}

static Attachment att_copy(const Attachment *a) {
  return (Attachment){.name = dupstr(a->name), .stored = dupstr(a->stored), .size = a->size};
}

Idea *idea_clone(const Idea *s) {
  Idea *i = idea_new(s->x, s->y, s->title, s->body, s->color);
  i->tilt = s->tilt;
  i->kind = s->kind;
  i->badge = s->badge;
  i->w = s->w;
  snprintf(i->board, sizeof i->board, "%s", s->board);
  for (int k = 0; k < s->natt; k++) idea_add_attachment(i, s->att[k].name, s->att[k].stored, s->att[k].size);
  if (s->webUrl) idea_set_web(i, s->webUrl, s->webSite);
  if (s->hasWebImg) {
    i->hasWebImg = true;
    i->webImg = att_copy(&s->webImg);
  }
  return i;
}

void idea_free(Idea *i) {
  if (!i) return;
  idea_cache_free(i);
  free(i->title);
  free(i->body);
  for (int k = 0; k < i->natt; k++) att_free(&i->att[k]);
  free(i->att);
  free(i->webUrl);
  free(i->webSite);
  if (i->hasWebImg) att_free(&i->webImg);
  lines_free(&i->titleLines);
  lines_free(&i->bodyLines);
  free(i);
}

void idea_set_title(Idea *i, const char *s) {
  free(i->title);
  i->title = dupstr(s);
  idea_touch(i);
}

void idea_set_body(Idea *i, const char *s) {
  free(i->body);
  i->body = dupstr(s);
  idea_touch(i);
}

void idea_set_web(Idea *i, const char *url, const char *site) {
  free(i->webUrl);
  free(i->webSite);
  i->webUrl = url ? dupstr(url) : NULL;
  i->webSite = url ? dupstr(site) : NULL;
  idea_touch(i);
}

void idea_add_attachment(Idea *i, const char *name, const char *stored, long long size) {
  i->att = realloc(i->att, sizeof(Attachment) * (i->natt + 1));
  Attachment *a = &i->att[i->natt++];
  memset(a, 0, sizeof *a);
  a->name = dupstr(name);
  a->stored = dupstr(stored);
  a->size = size;
  idea_touch(i);
}

void idea_remove_attachment(Idea *i, int k) {
  if (k < 0 || k >= i->natt) return;
  att_free(&i->att[k]);
  // la textura de la miniatura la libera la vista antes de llamar aquí
  memmove(&i->att[k], &i->att[k + 1], sizeof(Attachment) * (i->natt - k - 1));
  i->natt--;
  idea_touch(i);
}

// ---------- Zonas ----------

Group *group_new(float x, float y, float w, float h, const char *title, int color) {
  Group *g = calloc(1, sizeof *g);
  plat_uuid(g->id);
  g->x = x;
  g->y = y;
  g->w = w;
  g->h = h;
  g->title = dupstr(title ? title : "Zona");
  g->color = color >= 0 ? color : (int)(rnd() % COLOR_COUNT);
  return g;
}

void group_free(Group *g) {
  if (!g) return;
  free(g->title);
  free(g);
}

bool group_contains(const Group *g, const Idea *i) {
  float cx = i->x + idea_width(i) / 2, cy = i->y + 30;
  return cx >= g->x && cx <= g->x + g->w && cy >= g->y && cy <= g->y + g->h;
}

// ---------- Tablero ----------

void board_init(Board *b) {
  memset(b, 0, sizeof *b);
  b->name = dupstr("Principal");
}

void stroke_free(Stroke *s) {
  if (!s) return;
  free(s->pts);
  s->pts = NULL;
  s->npts = s->cap = 0;
}

void board_clear_strokes(Board *b) {
  for (int k = 0; k < b->nstrokes; k++) stroke_free(&b->strokes[k]);
  b->nstrokes = 0;
}

void board_add_stroke(Board *b, Stroke *s) {
  if (b->nstrokes == b->capstrokes) {
    b->capstrokes = b->capstrokes ? b->capstrokes * 2 : 16;
    b->strokes = realloc(b->strokes, sizeof(Stroke) * b->capstrokes);
  }
  b->strokes[b->nstrokes++] = *s;
}

void stroke_add_pt(Stroke *s, Vector2 pt) {
  if (s->npts == s->cap) {
    s->cap = s->cap ? s->cap * 2 : 32;
    s->pts = realloc(s->pts, sizeof(Vector2) * s->cap);
  }
  s->pts[s->npts++] = pt;
}

void board_clear(Board *b) {
  for (int k = 0; k < b->n; k++) idea_free(b->ideas[k]);
  for (int l = 0; l < b->nl; l++) free(b->links[l].label);
  for (int g = 0; g < b->ng; g++) group_free(b->groups[g]);
  board_clear_strokes(b);
  b->n = b->nl = b->ng = 0;
}

void board_free(Board *b) {
  board_clear(b);
  free(b->ideas);
  free(b->links);
  free(b->groups);
  free(b->strokes);
  free(b->name);
  memset(b, 0, sizeof *b);
}

void board_add(Board *b, Idea *i) {
  if (b->n == b->cap) {
    b->cap = b->cap ? b->cap * 2 : 64;
    b->ideas = realloc(b->ideas, sizeof(Idea *) * b->cap);
  }
  b->ideas[b->n++] = i;
}

int board_index_of(const Board *b, const Idea *i) {
  for (int k = b->n - 1; k >= 0; k--)
    if (b->ideas[k] == i) return k;
  return -1;
}

void board_remove(Board *b, Idea *i) {
  int k = board_index_of(b, i);
  if (k < 0) return;
  memmove(&b->ideas[k], &b->ideas[k + 1], sizeof(Idea *) * (b->n - k - 1));
  b->n--;
  int w = 0;
  for (int l = 0; l < b->nl; l++) {
    if (b->links[l].a != i && b->links[l].b != i) b->links[w++] = b->links[l];
    else free(b->links[l].label);
  }
  b->nl = w;
  idea_free(i);
}

void board_bring_front(Board *b, Idea *i) {
  int k = board_index_of(b, i);
  if (k < 0 || k == b->n - 1) return;
  memmove(&b->ideas[k], &b->ideas[k + 1], sizeof(Idea *) * (b->n - k - 1));
  b->ideas[b->n - 1] = i;
}

Idea *board_find(const Board *b, const char *id) {
  for (int k = 0; k < b->n; k++)
    if (strcmp(b->ideas[k]->id, id) == 0) return b->ideas[k];
  return NULL;
}

static Link *push_link(Board *b) {
  if (b->nl == b->cl) {
    b->cl = b->cl ? b->cl * 2 : 64;
    b->links = realloc(b->links, sizeof(Link) * b->cl);
  }
  Link *l = &b->links[b->nl++];
  memset(l, 0, sizeof *l);
  return l;
}

bool board_linked(const Board *b, const Idea *a, const Idea *c) {
  for (int l = 0; l < b->nl; l++) {
    const Link *k = &b->links[l];
    if ((k->a == a && k->b == c) || (k->a == c && k->b == a)) return true;
  }
  return false;
}

Link *board_link(Board *b, Idea *a, Idea *c) {
  if (!a || !c || a == c || board_linked(b, a, c)) return NULL;
  Link *k = push_link(b);
  plat_uuid(k->id);
  k->a = a;
  k->b = c;
  k->kind = L_REL;
  k->label = dupstr("");
  return k;
}

void board_unlink(Board *b, int l) {
  if (l < 0 || l >= b->nl) return;
  free(b->links[l].label);
  memmove(&b->links[l], &b->links[l + 1], sizeof(Link) * (b->nl - l - 1));
  b->nl--;
}

void board_add_group(Board *b, Group *g) {
  if (b->ng == b->cg) {
    b->cg = b->cg ? b->cg * 2 : 16;
    b->groups = realloc(b->groups, sizeof(Group *) * b->cg);
  }
  b->groups[b->ng++] = g;
}

void board_remove_group(Board *b, Group *g) {
  for (int k = 0; k < b->ng; k++) {
    if (b->groups[k] != g) continue;
    memmove(&b->groups[k], &b->groups[k + 1], sizeof(Group *) * (b->ng - k - 1));
    b->ng--;
    group_free(g);
    return;
  }
}

// ---------- Ejemplo y prueba ----------

void board_sample(Board *b) {
  board_clear(b);
  free(b->name);
  b->name = dupstr("Principal");
  b->theme = 0;
  Idea *a = idea_new(0, 0, "Proyecto: tablero de ideas", "Organizar ideas como en un corcho, **sin depender de internet**. #proyecto", 0);
  Idea *c1 = idea_new(340, -60, "Temas visuales", "Corcho, pizarra, papel, neón… cambia arriba a la izquierda.", 1);
  Idea *c2 = idea_new(320, 220, "Conexiones",
                      "Arrastra desde la chincheta de una tarjeta hasta otra, o escribe [[Adjuntos]] en el texto. Haz clic en un "
                      "hilo para darle tipo y etiqueta.",
                      2);
  Idea *c3 = idea_new(-320, 200, "Adjuntos", "Usa «Adjuntar» o suelta archivos encima de una tarjeta.", 3);
  Idea *c4 = idea_new(-300, -140, "Local primero", "Todo se guarda en archivos JSON en la carpeta que elijas. #proyecto", 4);
  Idea *c5 = idea_new(700, 120, "Por hacer", "- [x] Elegir un tema\n- [ ] Probar las zonas\n- [ ] Pegar una imagen con Ctrl+V", 0);
  c5->kind = K_MINI;
  Idea *all[] = {a, c1, c2, c3, c4, c5};
  for (int k = 0; k < 6; k++) board_add(b, all[k]);
  board_link(b, a, c1);
  Link *l = board_link(b, a, c2);
  l->kind = L_CAUSA;
  free(l->label);
  l->label = dupstr("se ve en");
  board_link(b, a, c3);
  board_link(b, c2, c3);
  board_link(b, c4, a)->kind = L_APOYA;
  board_add_group(b, group_new(660, 40, 320, 300, "Pendiente", 1));
}

void board_stress(Board *b, int n, float offsetX) {
  int cols = (int)ceilf(sqrtf((float)n));
  int first = b->n;
  char title[32];
  for (int k = 0; k < n; k++) {
    snprintf(title, sizeof title, "Idea #%d", k + 1);
    board_add(b, idea_new(offsetX + (float)(k % cols) * 260, (float)(k / cols) * 200, title,
                          "Tarjeta generada para la prueba de rendimiento.", -1));
  }
  for (int k = 1; k < n; k++) {
    if (rnd() % 100 < 60) {
      int j = k - 1 - (int)(rnd() % (unsigned)cols);
      if (j < 0) j = 0;
      board_link(b, b->ideas[first + j], b->ideas[first + k]);
    }
  }
}

// ---------- JSON ----------

static const char *jstr(const cJSON *o, const char *key) {
  const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
  return cJSON_IsString(v) ? v->valuestring : "";
}

static double jnum(const cJSON *o, const char *key, double def) {
  const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
  return cJSON_IsNumber(v) ? v->valuedouble : def;
}

static int find_id(const char *const *ids, int n, const char *s, int def) {
  for (int k = 0; k < n; k++)
    if (strcmp(ids[k], s) == 0) return k;
  return def;
}

static void parse_att(const cJSON *a, Attachment *out) {
  memset(out, 0, sizeof *out);
  out->name = dupstr(jstr(a, "name"));
  out->stored = dupstr(jstr(a, "stored"));
  out->size = (long long)jnum(a, "size", 0);
}

static Idea *parse_idea(const cJSON *it) {
  Idea *i = idea_new((float)jnum(it, "x", 0), (float)jnum(it, "y", 0), jstr(it, "title"), jstr(it, "body"), (int)jnum(it, "color", 0));
  if (*jstr(it, "id")) snprintf(i->id, sizeof i->id, "%s", jstr(it, "id"));
  i->color = ((i->color % COLOR_COUNT) + COLOR_COUNT) % COLOR_COUNT;
  i->tilt = (float)jnum(it, "tilt", 0);
  const cJSON *atts = cJSON_GetObjectItemCaseSensitive(it, "attachments");
  const cJSON *a;
  cJSON_ArrayForEach(a, atts) idea_add_attachment(i, jstr(a, "name"), jstr(a, "stored"), (long long)jnum(a, "size", 0));
  snprintf(i->board, sizeof i->board, "%s", jstr(it, "board"));
  i->kind = (CardKind)find_id(KIND_IDS, KIND_COUNT, jstr(it, "kind"), K_NOTA);
  i->badge = (CardBadge)(int)jnum(it, "badge", 0);
  if (i->badge < 0 || i->badge >= BADGE_COUNT) i->badge = BADGE_NONE;
  double w = jnum(it, "w", 0);
  i->w = w > 0 ? fminf(MAX_W, fmaxf(MIN_W, (float)w)) : 0;
  const cJSON *web = cJSON_GetObjectItemCaseSensitive(it, "web");
  if (cJSON_IsObject(web) && cJSON_IsString(cJSON_GetObjectItemCaseSensitive(web, "url"))) {
    idea_set_web(i, jstr(web, "url"), jstr(web, "site"));
    const cJSON *img = cJSON_GetObjectItemCaseSensitive(web, "image");
    if (cJSON_IsObject(img)) {
      parse_att(img, &i->webImg);
      i->hasWebImg = true;
    }
  }
  return i;
}

static Group *parse_group(const cJSON *it) {
  Group *g = group_new((float)jnum(it, "x", 0), (float)jnum(it, "y", 0), fmaxf(120, (float)jnum(it, "w", 400)),
                       fmaxf(80, (float)jnum(it, "h", 300)), jstr(it, "title"), (int)jnum(it, "color", 0));
  if (*jstr(it, "id")) snprintf(g->id, sizeof g->id, "%s", jstr(it, "id"));
  g->color = ((g->color % COLOR_COUNT) + COLOR_COUNT) % COLOR_COUNT;
  return g;
}

/** Hilo leído del JSON: busca las ideas por id en `b` */
static void parse_link(Board *b, const cJSON *it) {
  Idea *a = board_find(b, jstr(it, "from"));
  Idea *c = board_find(b, jstr(it, "to"));
  if (!a || !c || a == c) return;
  Link *k = push_link(b);
  if (*jstr(it, "id")) snprintf(k->id, sizeof k->id, "%s", jstr(it, "id"));
  else plat_uuid(k->id);
  k->a = a;
  k->b = c;
  k->kind = (LinkKind)find_id(LINK_IDS, LINK_KIND_COUNT, jstr(it, "kind"), L_REL);
  k->label = dupstr(jstr(it, "label"));
  const cJSON *cx = cJSON_GetObjectItemCaseSensitive(it, "cx");
  const cJSON *cy = cJSON_GetObjectItemCaseSensitive(it, "cy");
  if (cx && cy && cJSON_IsNumber(cx) && cJSON_IsNumber(cy)) {
    k->cx = (float)cx->valuedouble;
    k->cy = (float)cy->valuedouble;
  }
}

static void parse_stroke(Board *b, const cJSON *it) {
  Color col = WHITE;
  const char *cs = jstr(it, "color");
  if (cs && cs[0] == '#' && strlen(cs) >= 7) {
    unsigned int r = 255, g = 255, b_ = 255, a = 255;
    if (strlen(cs) >= 9) sscanf(cs + 1, "%02x%02x%02x%02x", &r, &g, &b_, &a);
    else sscanf(cs + 1, "%02x%02x%02x", &r, &g, &b_);
    col = (Color){(unsigned char)r, (unsigned char)g, (unsigned char)b_, (unsigned char)a};
  }
  float w = (float)jnum(it, "w", 2.5);
  Stroke s;
  memset(&s, 0, sizeof s);
  s.color = col;
  s.width = w;
  const cJSON *pts = cJSON_GetObjectItemCaseSensitive(it, "pts");
  const cJSON *pt;
  cJSON_ArrayForEach(pt, pts) {
    if (cJSON_GetArraySize(pt) >= 2) {
      Vector2 p = {(float)cJSON_GetArrayItem(pt, 0)->valuedouble, (float)cJSON_GetArrayItem(pt, 1)->valuedouble};
      stroke_add_pt(&s, p);
    }
  }
  if (s.npts > 0) board_add_stroke(b, &s);
}

/** Rellena ideas, hilos y zonas de un objeto JSON */
static void parse_content(Board *b, const cJSON *root) {
  const cJSON *it;
  cJSON_ArrayForEach(it, cJSON_GetObjectItemCaseSensitive(root, "ideas")) board_add(b, parse_idea(it));
  cJSON_ArrayForEach(it, cJSON_GetObjectItemCaseSensitive(root, "links")) parse_link(b, it);
  cJSON_ArrayForEach(it, cJSON_GetObjectItemCaseSensitive(root, "groups")) board_add_group(b, parse_group(it));
  cJSON_ArrayForEach(it, cJSON_GetObjectItemCaseSensitive(root, "strokes")) parse_stroke(b, it);
}

bool board_from_json(Board *b, const char *json, const char *id) {
  cJSON *root = cJSON_Parse(json);
  if (!root) return false;
  int version = (int)jnum(root, "version", 0);
  if (version < 1 || version > 3 || !cJSON_IsArray(cJSON_GetObjectItemCaseSensitive(root, "ideas")) ||
      !cJSON_IsArray(cJSON_GetObjectItemCaseSensitive(root, "links"))) {
    cJSON_Delete(root);
    return false;
  }
  board_clear(b);
  snprintf(b->id, sizeof b->id, "%s", id);
  free(b->name);
  b->name = dupstr(*jstr(root, "name") ? jstr(root, "name") : "Principal");
  b->theme = find_id(THEME_IDS, THEME_COUNT, jstr(root, "theme"), 0);
  parse_content(b, root);
  cJSON_Delete(root);
  return true;
}

char *board_json_name(const char *json) {
  cJSON *root = cJSON_Parse(json);
  char *name = dupstr(root && *jstr(root, "name") ? jstr(root, "name") : "Principal");
  cJSON_Delete(root);
  return name;
}

static double round2(float v) { return round((double)v * 100) / 100; }

static cJSON *att_json(const Attachment *a) {
  cJSON *o = cJSON_CreateObject();
  cJSON_AddStringToObject(o, "name", a->name);
  cJSON_AddStringToObject(o, "stored", a->stored);
  cJSON_AddNumberToObject(o, "size", (double)a->size);
  return o;
}

/** Mismo orden de campos que normalizeIdea() en model.ts */
static cJSON *idea_json(const Idea *i) {
  cJSON *o = cJSON_CreateObject();
  cJSON_AddStringToObject(o, "id", i->id);
  cJSON_AddNumberToObject(o, "x", round2(i->x));
  cJSON_AddNumberToObject(o, "y", round2(i->y));
  cJSON_AddStringToObject(o, "title", i->title);
  cJSON_AddStringToObject(o, "body", i->body);
  cJSON_AddNumberToObject(o, "color", i->color);
  cJSON_AddNumberToObject(o, "tilt", i->tilt);
  cJSON *atts = cJSON_AddArrayToObject(o, "attachments");
  for (int a = 0; a < i->natt; a++) cJSON_AddItemToArray(atts, att_json(&i->att[a]));
  if (i->board[0]) cJSON_AddStringToObject(o, "board", i->board);
  else cJSON_AddNullToObject(o, "board");
  cJSON_AddStringToObject(o, "kind", KIND_IDS[i->kind]);
  if (i->badge != BADGE_NONE) cJSON_AddNumberToObject(o, "badge", i->badge);
  if (i->w > 0) cJSON_AddNumberToObject(o, "w", round2(i->w));
  else cJSON_AddNullToObject(o, "w");
  if (i->webUrl) {
    cJSON *web = cJSON_AddObjectToObject(o, "web");
    cJSON_AddStringToObject(web, "url", i->webUrl);
    cJSON_AddStringToObject(web, "site", i->webSite ? i->webSite : "");
    if (i->hasWebImg) cJSON_AddItemToObject(web, "image", att_json(&i->webImg));
    else cJSON_AddNullToObject(web, "image");
  } else cJSON_AddNullToObject(o, "web");
  return o;
}

static cJSON *link_json(const Link *l) {
  cJSON *o = cJSON_CreateObject();
  cJSON_AddStringToObject(o, "id", l->id);
  cJSON_AddStringToObject(o, "from", l->a->id);
  cJSON_AddStringToObject(o, "to", l->b->id);
  cJSON_AddStringToObject(o, "kind", LINK_IDS[l->kind]);
  cJSON_AddStringToObject(o, "label", l->label ? l->label : "");
  if (l->cx != 0.0f || l->cy != 0.0f) {
    cJSON_AddNumberToObject(o, "cx", round2(l->cx));
    cJSON_AddNumberToObject(o, "cy", round2(l->cy));
  }
  return o;
}

static cJSON *stroke_json(const Stroke *s) {
  cJSON *o = cJSON_CreateObject();
  char col[16];
  snprintf(col, sizeof col, "#%02x%02x%02x%02x", s->color.r, s->color.g, s->color.b, s->color.a);
  cJSON_AddStringToObject(o, "color", col);
  cJSON_AddNumberToObject(o, "w", round2(s->width));
  cJSON *pts = cJSON_AddArrayToObject(o, "pts");
  for (int p = 0; p < s->npts; p++) {
    cJSON *pt = cJSON_CreateArray();
    cJSON_AddItemToArray(pt, cJSON_CreateNumber(round2(s->pts[p].x)));
    cJSON_AddItemToArray(pt, cJSON_CreateNumber(round2(s->pts[p].y)));
    cJSON_AddItemToArray(pts, pt);
  }
  return o;
}

static cJSON *group_json(const Group *g) {
  cJSON *o = cJSON_CreateObject();
  cJSON_AddStringToObject(o, "id", g->id);
  cJSON_AddNumberToObject(o, "x", round2(g->x));
  cJSON_AddNumberToObject(o, "y", round2(g->y));
  cJSON_AddNumberToObject(o, "w", round2(g->w));
  cJSON_AddNumberToObject(o, "h", round2(g->h));
  cJSON_AddStringToObject(o, "title", g->title);
  cJSON_AddNumberToObject(o, "color", g->color);
  return o;
}

static void add_content(cJSON *root, const Board *b) {
  cJSON *ideas = cJSON_AddArrayToObject(root, "ideas");
  for (int k = 0; k < b->n; k++) cJSON_AddItemToArray(ideas, idea_json(b->ideas[k]));
  cJSON *links = cJSON_AddArrayToObject(root, "links");
  for (int l = 0; l < b->nl; l++) cJSON_AddItemToArray(links, link_json(&b->links[l]));
  cJSON *groups = cJSON_AddArrayToObject(root, "groups");
  for (int g = 0; g < b->ng; g++) cJSON_AddItemToArray(groups, group_json(b->groups[g]));
  if (b->nstrokes > 0) {
    cJSON *strokes = cJSON_AddArrayToObject(root, "strokes");
    for (int s = 0; s < b->nstrokes; s++) cJSON_AddItemToArray(strokes, stroke_json(&b->strokes[s]));
  }
}

char *board_to_json(const Board *b) {
  cJSON *root = cJSON_CreateObject();
  cJSON_AddNumberToObject(root, "version", 3);
  cJSON_AddStringToObject(root, "id", b->id);
  cJSON_AddStringToObject(root, "name", b->name);
  cJSON_AddStringToObject(root, "theme", THEME_IDS[b->theme]);
  add_content(root, b);
  char *out = cJSON_Print(root);
  cJSON_Delete(root);
  return out;
}

char *board_content_json(const Board *b) {
  cJSON *root = cJSON_CreateObject();
  cJSON_AddStringToObject(root, "name", b->name);
  add_content(root, b);
  char *out = cJSON_PrintUnformatted(root);
  cJSON_Delete(root);
  return out;
}

bool board_set_content(Board *b, const char *json) {
  cJSON *root = cJSON_Parse(json);
  if (!root) return false;
  board_clear(b);
  free(b->name);
  b->name = dupstr(jstr(root, "name"));
  parse_content(b, root);
  cJSON_Delete(root);
  return true;
}

// ---------- Texto: minúsculas, etiquetas, enlaces y tareas ----------

void lower_copy(char *dst, const char *src, unsigned cap) {
  unsigned k = 0;
  for (; src[k] && k + 1 < cap; k++) {
    unsigned char c = (unsigned char)src[k];
    if (c >= 'A' && c <= 'Z') c += 32;
    else if (k > 0 && (unsigned char)src[k - 1] == 0xC3 && c >= 0x80 && c <= 0x9E && c != 0x97) c += 0x20;
    dst[k] = (char)c;
  }
  dst[k] = 0;
}

/** Bytes que ocupa el carácter de etiqueta que empieza en s, o 0 si no vale (letras, números, _ - /) */
static int tag_char(const unsigned char *s) {
  if (isalnum(*s) || *s == '_' || *s == '-' || *s == '/') return 1;
  if (*s < 0xC0) return 0;
  int n = *s >= 0xF0 ? 4 : *s >= 0xE0 ? 3 : 2;
  for (int k = 1; k < n; k++)
    if ((s[k] & 0xC0) != 0x80) return 0;
  // fuera la puntuación general (… — “ ” etc.: U+2000–U+2BFF)
  if (n == 3 && *s == 0xE2) return 0;
  if (n == 2 && *s == 0xC2) return 0; // ¡ ¿ « » · y espacios
  return n;
}

void tags_each(const char *text, void (*fn)(const char *, void *), void *ud) {
  const unsigned char *s = (const unsigned char *)text;
  for (int i = 0; s[i]; i++) {
    if (s[i] != '#') continue;
    if (i > 0 && !strchr(" \t\n(,;", s[i - 1])) continue;
    int j = i + 1, n;
    while ((n = tag_char(s + j)) > 0) j += n;
    if (j == i + 1) continue;
    char raw[128], low[128];
    int len = j - i - 1 < 127 ? j - i - 1 : 127;
    memcpy(raw, s + i + 1, (size_t)len);
    raw[len] = 0;
    lower_copy(low, raw, sizeof low);
    fn(low, ud);
    i = j - 1;
  }
}

typedef struct {
  const char *tag;
  bool found;
} TagFind;
static void tag_find(const char *t, void *ud) {
  TagFind *f = ud;
  if (strcmp(t, f->tag) == 0) f->found = true;
}

bool idea_has_tag(const Idea *i, const char *tag) {
  TagFind f = {tag, false};
  tags_each(i->title, tag_find, &f);
  if (!f.found) tags_each(i->body, tag_find, &f);
  return f.found;
}

void wiki_each(const char *text, void (*fn)(const char *, void *), void *ud) {
  for (const char *p = strstr(text, "[["); p; p = strstr(p + 2, "[[")) {
    const char *e = p + 2;
    while (*e && *e != ']' && *e != '[' && *e != '\n') e++;
    if (e[0] != ']' || e[1] != ']' || e - p - 2 < 1 || e - p - 2 > 120) continue;
    char t[128];
    int len = (int)(e - p - 2);
    memcpy(t, p + 2, (size_t)len);
    t[len] = 0;
    // sin espacios a los lados
    char *s = t;
    while (*s == ' ') s++;
    len = (int)strlen(s);
    while (len && s[len - 1] == ' ') s[--len] = 0;
    if (*s) fn(s, ud);
    p = e;
  }
}

bool same_title(const char *a, const char *b) {
  char la[512], lb[512];
  while (*a == ' ') a++;
  while (*b == ' ') b++;
  lower_copy(la, a, sizeof la);
  lower_copy(lb, b, sizeof lb);
  size_t na = strlen(la), nb = strlen(lb);
  while (na && la[na - 1] == ' ') la[--na] = 0;
  while (nb && lb[nb - 1] == ' ') lb[--nb] = 0;
  return strcmp(la, lb) == 0;
}

/** ¿La línea es una tarea? Devuelve la posición del carácter de la casilla, o -1 */
static int task_mark(const char *line, int len) {
  int k = 0;
  while (k < len && (line[k] == ' ' || line[k] == '\t')) k++;
  if (k + 5 >= len + 1) return -1;
  if (!strchr("-*+", line[k]) || line[k + 1] != ' ' || line[k + 2] != '[') return -1;
  char c = line[k + 3];
  if ((c != ' ' && c != 'x' && c != 'X') || line[k + 4] != ']' || k + 5 >= len || line[k + 5] != ' ') return -1;
  return k + 3;
}

void task_progress(const char *body, int *done, int *total) {
  *done = *total = 0;
  for (const char *p = body; *p;) {
    const char *e = strchr(p, '\n');
    int len = e ? (int)(e - p) : (int)strlen(p);
    int m = task_mark(p, len);
    if (m >= 0) {
      (*total)++;
      if (p[m] != ' ') (*done)++;
    }
    if (!e) break;
    p = e + 1;
  }
}

char *task_toggle(const char *body, int n) {
  char *out = dupstr(body);
  int k = -1;
  for (char *p = out; *p;) {
    char *e = strchr(p, '\n');
    int len = e ? (int)(e - p) : (int)strlen(p);
    int m = task_mark(p, len);
    if (m >= 0 && ++k == n) {
      p[m] = p[m] == ' ' ? 'x' : ' ';
      break;
    }
    if (!e) break;
    p = e + 1;
  }
  return out;
}

bool is_url(const char *s) {
  while (*s == ' ' || *s == '\n' || *s == '\t') s++;
  if (strncmp(s, "http://", 7) != 0 && strncmp(s, "https://", 8) != 0 && strncmp(s, "HTTP://", 7) != 0 &&
      strncmp(s, "HTTPS://", 8) != 0)
    return false;
  const char *e = s + strlen(s);
  while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r' || e[-1] == '\t')) e--;
  for (const char *p = s; p < e; p++)
    if (*p == ' ' || *p == '\n' || *p == '\t') return false;
  return e - s > 8;
}

typedef struct {
  Board *b;
  Idea *src;
  int created, changes;
} WikiCtx;

static void wiki_one(const char *name, void *ud) {
  WikiCtx *c = ud;
  Idea *target = NULL;
  for (int k = 0; k < c->b->n && !target; k++)
    if (c->b->ideas[k] != c->src && same_title(c->b->ideas[k]->title, name)) target = c->b->ideas[k];
  if (!target) {
    target = idea_new(c->src->x + idea_width(c->src) + 90, c->src->y + c->created * 150.0f, name, "", c->src->color);
    board_add(c->b, target);
    c->created++;
    c->changes++;
  }
  if (board_link(c->b, c->src, target)) c->changes++;
}

int board_resolve_wiki(Board *b, Idea *src) {
  WikiCtx c = {b, src, 0, 0};
  char *body = dupstr(src->body); // por si el texto cambia mientras tanto
  wiki_each(body, wiki_one, &c);
  free(body);
  return c.changes;
}

// ---------- Portapapeles ----------

char *clip_make(const Board *b, Idea **ideas, int n, Group **groups, int ng) {
  if (!n && !ng) return NULL;
  cJSON *root = cJSON_CreateObject();
  cJSON_AddNumberToObject(root, "corcho", 1); // las otras versiones reconocen el texto por este comienzo
  cJSON *ia = cJSON_AddArrayToObject(root, "ideas");
  for (int k = 0; k < n; k++) cJSON_AddItemToArray(ia, idea_json(ideas[k]));
  cJSON *la = cJSON_AddArrayToObject(root, "links");
  for (int l = 0; l < b->nl; l++) {
    bool a = false, c = false;
    for (int k = 0; k < n; k++) {
      a |= b->links[l].a == ideas[k];
      c |= b->links[l].b == ideas[k];
    }
    if (a && c) cJSON_AddItemToArray(la, link_json(&b->links[l]));
  }
  cJSON *ga = cJSON_AddArrayToObject(root, "groups");
  for (int g = 0; g < ng; g++) cJSON_AddItemToArray(ga, group_json(groups[g]));
  char *out = cJSON_PrintUnformatted(root);
  cJSON_Delete(root);
  return out;
}

int clip_paste(Board *b, const char *text, const float *at, Idea ***out, Group ***outGroups, int *ngOut) {
  *out = NULL;
  if (outGroups) *outGroups = NULL;
  if (ngOut) *ngOut = 0;
  while (*text == ' ' || *text == '\n') text++;
  if (strncmp(text, "{\"corcho\":1", 11) != 0) return -1;
  cJSON *root = cJSON_Parse(text);
  if (!root) return -1;
  // se lee en un tablero aparte y luego se pasa al de verdad con ids nuevos
  Board tmp;
  board_init(&tmp);
  parse_content(&tmp, root);
  cJSON_Delete(root);
  float x0 = INFINITY, y0 = INFINITY;
  for (int k = 0; k < tmp.n; k++) {
    x0 = fminf(x0, tmp.ideas[k]->x);
    y0 = fminf(y0, tmp.ideas[k]->y);
  }
  for (int g = 0; g < tmp.ng; g++) {
    x0 = fminf(x0, tmp.groups[g]->x);
    y0 = fminf(y0, tmp.groups[g]->y);
  }
  float dx = at ? at[0] - x0 : 30, dy = at ? at[1] - y0 : 30;
  int n = tmp.n;
  *out = malloc(sizeof(Idea *) * (n ? n : 1));
  for (int k = 0; k < n; k++) {
    Idea *i = tmp.ideas[k];
    plat_uuid(i->id);
    i->x += dx;
    i->y += dy;
    board_add(b, i);
    (*out)[k] = i;
  }
  for (int l = 0; l < tmp.nl; l++) {
    Link *s = &tmp.links[l];
    Link *k = board_link(b, s->a, s->b);
    if (k) {
      k->kind = s->kind;
      free(k->label);
      k->label = s->label;
      s->label = NULL;
      if (s->cx != 0.0f || s->cy != 0.0f) {
        k->cx = s->cx + dx;
        k->cy = s->cy + dy;
      }
    }
  }
  if (outGroups && tmp.ng) *outGroups = malloc(sizeof(Group *) * tmp.ng);
  for (int g = 0; g < tmp.ng; g++) {
    Group *gr = tmp.groups[g];
    plat_uuid(gr->id);
    gr->x += dx;
    gr->y += dy;
    board_add_group(b, gr);
    if (outGroups) (*outGroups)[g] = gr;
  }
  if (ngOut) *ngOut = tmp.ng;
  // las ideas y zonas ya pertenecen a `b`: solo se libera lo demás
  for (int l = 0; l < tmp.nl; l++) free(tmp.links[l].label);
  free(tmp.ideas);
  free(tmp.links);
  free(tmp.groups);
  free(tmp.name);
  return n;
}
