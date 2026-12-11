// Implementación para Linux y Windows. Este archivo NO incluye raylib.h,
// porque windows.h y raylib.h usan los mismos nombres (Rectangle, DrawText...).

#define _POSIX_C_SOURCE 200809L
#include "platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <urlmon.h>
#include <direct.h>
#else
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif

#define APP_ID "dev.interfaceorg.corcho-c2"
#define OLD_APP_ID "dev.interfaceorg.corcho-c"

static char g_data[1024];
static char g_vault[1024];
static char g_attach[1100];

char plat_sep(void) {
#ifdef _WIN32
  return '\\';
#else
  return '/';
#endif
}

// ---------------------------------------------------------------------------
// Windows: convertir UTF-8 <-> UTF-16 para usar las funciones "W" (rutas con tildes)
#ifdef _WIN32
static wchar_t *wide(const char *s) {
  int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
  wchar_t *w = malloc(n * sizeof(wchar_t));
  MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
  return w;
}
static char *narrow(const wchar_t *w) {
  int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
  char *s = malloc(n);
  WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL);
  return s;
}
static FILE *open_file(const char *path, const char *mode) {
  wchar_t *wp = wide(path), *wm = wide(mode);
  FILE *f = _wfopen(wp, wm);
  free(wp);
  free(wm);
  return f;
}
#else
static FILE *open_file(const char *path, const char *mode) { return fopen(path, mode); }
#endif

// ---------------------------------------------------------------------------

bool plat_mkdirs(const char *path) {
  char tmp[1400];
  snprintf(tmp, sizeof tmp, "%s", path);
  for (char *p = tmp + 1; *p; p++) {
    if (*p != '/' && *p != '\\') continue;
    char c = *p;
    *p = 0;
#ifdef _WIN32
    if (!(p == tmp + 2 && tmp[1] == ':')) { // no intentar crear "C:"
      wchar_t *w = wide(tmp);
      CreateDirectoryW(w, NULL);
      free(w);
    }
#else
    mkdir(tmp, 0755);
#endif
    *p = c;
  }
#ifdef _WIN32
  wchar_t *w = wide(tmp);
  CreateDirectoryW(w, NULL);
  DWORD attr = GetFileAttributesW(w);
  free(w);
  return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY);
#else
  if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return false;
  return true;
#endif
}

/** Copia los archivos sueltos de una carpeta (no entra en subcarpetas) */
static void copy_flat(const char *from, const char *to) {
  char **names;
  int n = plat_list_dir(from, &names);
  if (n) plat_mkdirs(to);
  for (int k = 0; k < n; k++) {
    char src[1400], dst[1400];
    snprintf(src, sizeof src, "%s%c%s", from, plat_sep(), names[k]);
    snprintf(dst, sizeof dst, "%s%c%s", to, plat_sep(), names[k]);
    if (plat_is_file(src)) plat_copy_file(src, dst);
  }
  plat_free_list(names, n);
}

const char *plat_data_dir(void) {
  if (g_data[0]) return g_data;
  char base[900];
#ifdef _WIN32
  wchar_t *appdata = _wgetenv(L"APPDATA");
  char *b = appdata ? narrow(appdata) : _strdup(".");
  snprintf(base, sizeof base, "%s", b);
  free(b);
#else
  const char *xdg = getenv("XDG_DATA_HOME");
  if (xdg && *xdg) snprintf(base, sizeof base, "%s", xdg);
  else snprintf(base, sizeof base, "%s/.local/share", getenv("HOME") ? getenv("HOME") : ".");
#endif
  snprintf(g_data, sizeof g_data, "%s%c%s", base, plat_sep(), APP_ID);
  // La opción 4 lee la misma carpeta y al guardar borraría dibujos, tarjetas de código y temas nuevos:
  // la primera vez se copian sus datos aquí y desde entonces cada versión tiene los suyos.
  // shortcut: si config.json apunta a una bóveda elegida a mano, las dos versiones la siguen compartiendo.
  if (!plat_is_dir(g_data)) {
    char old[1000], a[1100], b2[1100];
    snprintf(old, sizeof old, "%s%c%s", base, plat_sep(), OLD_APP_ID);
    if (plat_is_dir(old)) {
      copy_flat(old, g_data);
      const char *subs[] = {"tableros", "adjuntos"};
      for (int k = 0; k < 2; k++) {
        snprintf(a, sizeof a, "%s%c%s", old, plat_sep(), subs[k]);
        snprintf(b2, sizeof b2, "%s%c%s", g_data, plat_sep(), subs[k]);
        copy_flat(a, b2);
      }
    }
  }
  plat_mkdirs(g_data);
  return g_data;
}

const char *plat_attach_dir(void) {
  if (!g_attach[0]) {
    snprintf(g_attach, sizeof g_attach, "%s%cadjuntos", plat_vault_dir(), plat_sep());
    plat_mkdirs(g_attach);
  }
  return g_attach;
}

bool plat_is_dir(const char *path) {
#ifdef _WIN32
  wchar_t *w = wide(path);
  DWORD attr = GetFileAttributesW(w);
  free(w);
  return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY);
#else
  struct stat st;
  return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
#endif
}

/** Crea tableros/ y adjuntos/, y convierte el antiguo tablero.json en el primer tablero */
static void prepare_vault(const char *dir) {
  char p[1200], legacy[1200];
  snprintf(p, sizeof p, "%s%ctableros", dir, plat_sep());
  plat_mkdirs(p);
  snprintf(p, sizeof p, "%s%cadjuntos", dir, plat_sep());
  plat_mkdirs(p);
  snprintf(legacy, sizeof legacy, "%s%ctablero.json", dir, plat_sep());
  snprintf(p, sizeof p, "%s%ctableros%cprincipal.json", dir, plat_sep(), plat_sep());
  if (plat_is_file(legacy) && !plat_is_file(p)) plat_rename(legacy, p);
}

/** "vault" de config.json, leído a mano (no hace falta cJSON aquí) */
static bool read_config_vault(char *out, size_t cap) {
  char cfg[1100];
  snprintf(cfg, sizeof cfg, "%s%cconfig.json", plat_data_dir(), plat_sep());
  char *t = plat_read_file(cfg, NULL);
  if (!t) return false;
  bool ok = false;
  char *k = strstr(t, "\"vault\"");
  if (k && (k = strchr(k + 7, '"'))) {
    size_t w = 0;
    for (char *c = k + 1; *c && *c != '"' && w + 1 < cap; c++) {
      if (*c == '\\' && c[1]) c++; // \\ -> \ y \" -> "
      out[w++] = *c;
    }
    out[w] = 0;
    ok = w > 0;
  }
  free(t);
  return ok;
}

const char *plat_vault_dir(void) {
  if (g_vault[0]) return g_vault;
  char chosen[1024];
  if (read_config_vault(chosen, sizeof chosen) && plat_is_dir(chosen)) snprintf(g_vault, sizeof g_vault, "%s", chosen);
  else snprintf(g_vault, sizeof g_vault, "%s", plat_data_dir());
  prepare_vault(g_vault);
  return g_vault;
}

bool plat_set_vault(const char *dir) {
  if (!plat_is_dir(dir)) return false;
  prepare_vault(dir);
  // JSON con las barras y comillas escapadas
  char esc[2200], json[2400], cfg[1100];
  size_t w = 0;
  for (const char *c = dir; *c && w + 3 < sizeof esc; c++) {
    if (*c == '\\' || *c == '"') esc[w++] = '\\';
    esc[w++] = *c;
  }
  esc[w] = 0;
  snprintf(json, sizeof json, "{\n  \"vault\": \"%s\"\n}", esc);
  snprintf(cfg, sizeof cfg, "%s%cconfig.json", plat_data_dir(), plat_sep());
  if (!plat_write_atomic(cfg, json, strlen(json))) return false;
  snprintf(g_vault, sizeof g_vault, "%s", dir);
  g_attach[0] = 0;
  return true;
}

int plat_list_dir(const char *dir, char ***out) {
  *out = NULL;
  int n = 0;
#ifdef _WIN32
  char pat[1200];
  snprintf(pat, sizeof pat, "%s\\*", dir);
  wchar_t *w = wide(pat);
  WIN32_FIND_DATAW fd;
  HANDLE h = FindFirstFileW(w, &fd);
  free(w);
  if (h == INVALID_HANDLE_VALUE) return 0;
  do {
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
    *out = realloc(*out, sizeof(char *) * (n + 1));
    (*out)[n++] = narrow(fd.cFileName);
  } while (FindNextFileW(h, &fd));
  FindClose(h);
#else
  DIR *d = opendir(dir);
  if (!d) return 0;
  struct dirent *e;
  while ((e = readdir(d))) {
    if (e->d_name[0] == '.') continue;
    *out = realloc(*out, sizeof(char *) * (n + 1));
    (*out)[n++] = strdup(e->d_name);
  }
  closedir(d);
#endif
  return n;
}

bool plat_rename(const char *from, const char *to) {
#ifdef _WIN32
  wchar_t *a = wide(from), *b = wide(to);
  BOOL ok = MoveFileExW(a, b, MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED);
  free(a);
  free(b);
  return ok;
#else
  return rename(from, to) == 0;
#endif
}

char *plat_read_file(const char *path, size_t *len) {
  FILE *f = open_file(path, "rb");
  if (!f) return NULL;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (n < 0) {
    fclose(f);
    return NULL;
  }
  char *buf = malloc((size_t)n + 1);
  size_t got = fread(buf, 1, (size_t)n, f);
  fclose(f);
  buf[got] = 0;
  if (len) *len = got;
  return buf;
}

bool plat_write_atomic(const char *path, const char *data, size_t len) {
  char tmp[1200];
  snprintf(tmp, sizeof tmp, "%s.tmp", path);
  FILE *f = open_file(tmp, "wb");
  if (!f) return false;
  bool ok = fwrite(data, 1, len, f) == len;
  ok = fclose(f) == 0 && ok;
  if (!ok) return false;
#ifdef _WIN32
  wchar_t *wt = wide(tmp), *wp = wide(path);
  ok = MoveFileExW(wt, wp, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
  free(wt);
  free(wp);
  return ok;
#else
  return rename(tmp, path) == 0;
#endif
}

bool plat_is_file(const char *path) {
#ifdef _WIN32
  wchar_t *w = wide(path);
  DWORD attr = GetFileAttributesW(w);
  free(w);
  return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
#else
  struct stat st;
  return stat(path, &st) == 0 && S_ISREG(st.st_mode);
#endif
}

long long plat_copy_file(const char *src, const char *dst) {
  if (!plat_is_file(src)) return -1;
  FILE *in = open_file(src, "rb");
  if (!in) return -1;
  FILE *out = open_file(dst, "wb");
  if (!out) {
    fclose(in);
    return -1;
  }
  char buf[65536];
  long long total = 0;
  size_t n;
  while ((n = fread(buf, 1, sizeof buf, in)) > 0) {
    if (fwrite(buf, 1, n, out) != n) {
      total = -1;
      break;
    }
    total += (long long)n;
  }
  fclose(in);
  if (fclose(out) != 0) total = -1;
  return total;
}

void plat_open_path(const char *path) {
#ifdef _WIN32
  wchar_t *w = wide(path);
  ShellExecuteW(NULL, L"open", w, NULL, NULL, SW_SHOWNORMAL);
  free(w);
#else
  // Sin pasar por la shell: el nombre del archivo nunca se interpreta como comando
  pid_t pid;
  char *argv[] = {"xdg-open", (char *)path, NULL};
  if (posix_spawnp(&pid, "xdg-open", NULL, NULL, argv, environ) == 0) {
    // xdg-open termina enseguida; se recoge para no dejar procesos zombis
    waitpid(pid, NULL, 0);
  }
#endif
}

void plat_free_list(char **list, int n) {
  for (int i = 0; i < n; i++) free(list[i]);
  free(list);
}

#ifndef _WIN32
/** Ejecuta un programa (sin shell) y devuelve su salida estándar */
static char *run_capture(char *const argv[]) {
  int fd[2];
  if (pipe(fd) != 0) return NULL;
  posix_spawn_file_actions_t fa;
  posix_spawn_file_actions_init(&fa);
  posix_spawn_file_actions_adddup2(&fa, fd[1], 1);
  posix_spawn_file_actions_addclose(&fa, fd[0]);
  int devnull = open("/dev/null", O_WRONLY);
  if (devnull >= 0) posix_spawn_file_actions_adddup2(&fa, devnull, 2);
  pid_t pid;
  int rc = posix_spawnp(&pid, argv[0], &fa, NULL, argv, environ);
  posix_spawn_file_actions_destroy(&fa);
  close(fd[1]);
  if (devnull >= 0) close(devnull);
  if (rc != 0) {
    close(fd[0]);
    return NULL;
  }
  size_t cap = 4096, len = 0;
  char *out = malloc(cap);
  ssize_t n;
  while ((n = read(fd[0], out + len, cap - len - 1)) > 0) {
    len += (size_t)n;
    if (cap - len < 2) out = realloc(out, cap *= 2);
  }
  close(fd[0]);
  int status = 0;
  waitpid(pid, &status, 0);
  out[len] = 0;
  if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
    free(out);
    return NULL;
  }
  return out;
}
#endif

int plat_pick_files(const char *title, char ***out) {
  *out = NULL;
  int count = 0;
#ifdef _WIN32
  wchar_t buf[32768] = {0};
  wchar_t *wtitle = wide(title);
  OPENFILENAMEW ofn = {0};
  ofn.lStructSize = sizeof ofn;
  ofn.lpstrFile = buf;
  ofn.nMaxFile = 32768;
  ofn.lpstrTitle = wtitle;
  ofn.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
  BOOL ok = GetOpenFileNameW(&ofn);
  free(wtitle);
  if (!ok) return 0;
  // Un archivo: "ruta\0\0". Varios: "carpeta\0nombre1\0nombre2\0\0"
  wchar_t *dir = buf;
  wchar_t *p = buf + wcslen(buf) + 1;
  if (!*p) {
    *out = malloc(sizeof(char *));
    (*out)[0] = narrow(buf);
    return 1;
  }
  for (wchar_t *q = p; *q; q += wcslen(q) + 1) count++;
  *out = malloc(sizeof(char *) * count);
  int i = 0;
  for (; *p; p += wcslen(p) + 1) {
    wchar_t full[MAX_PATH * 2];
    _snwprintf(full, MAX_PATH * 2, L"%ls\\%ls", dir, p);
    (*out)[i++] = narrow(full);
  }
  return count;
#else
  // zenity (GNOME, la mayoría de escritorios) y, si no está, kdialog (KDE)
  char *zen[] = {"zenity", "--file-selection", "--multiple", "--separator=\n", "--title", (char *)title, NULL};
  char *res = run_capture(zen);
  if (!res) {
    char *kde[] = {"kdialog", "--getopenfilename", ".", "--multiple", "--separate-output", "--title", (char *)title, NULL};
    res = run_capture(kde);
  }
  if (!res) return 0;
  for (char *line = strtok(res, "\n"); line; line = strtok(NULL, "\n")) {
    if (!*line) continue;
    *out = realloc(*out, sizeof(char *) * (count + 1));
    size_t n = strlen(line) + 1;
    (*out)[count] = malloc(n);
    memcpy((*out)[count++], line, n);
  }
  free(res);
  return count;
#endif
}

char *plat_pick_folder(const char *title) {
#ifdef _WIN32
  wchar_t *wt = wide(title);
  BROWSEINFOW bi = {0};
  bi.lpszTitle = wt;
  bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
  CoInitialize(NULL);
  PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
  free(wt);
  if (!pidl) return NULL;
  wchar_t path[MAX_PATH * 2];
  BOOL ok = SHGetPathFromIDListW(pidl, path);
  CoTaskMemFree(pidl);
  return ok ? narrow(path) : NULL;
#else
  char *zen[] = {"zenity", "--file-selection", "--directory", "--title", (char *)title, NULL};
  char *res = run_capture(zen);
  if (!res) {
    char *kde[] = {"kdialog", "--getexistingdirectory", ".", "--title", (char *)title, NULL};
    res = run_capture(kde);
  }
  if (!res) return NULL;
  res[strcspn(res, "\r\n")] = 0;
  if (!*res) {
    free(res);
    return NULL;
  }
  return res;
#endif
}

bool plat_download(const char *url, const char *dst, long long maxBytes) {
  if (strncmp(url, "http://", 7) != 0 && strncmp(url, "https://", 8) != 0) return false;
#ifdef _WIN32
  (void)maxBytes;
  wchar_t *wu = wide(url), *wd = wide(dst);
  HRESULT hr = URLDownloadToFileW(NULL, wu, wd, 0, NULL);
  free(wu);
  free(wd);
  return hr == S_OK;
#else
  // curl sin shell: la dirección nunca se interpreta como comando
  char max[32];
  snprintf(max, sizeof max, "%lld", maxBytes);
  char *argv[] = {"curl", "-sfL", "--max-time", "10", "--max-filesize", max, "--proto", "=http,https",
                  "-A", "Mozilla/5.0 (X11; Linux x86_64) Corcho", "-o", (char *)dst, "--", (char *)url, NULL};
  char *res = run_capture(argv);
  if (!res) return false;
  free(res);
  return plat_is_file(dst);
#endif
}

typedef struct {
  void (*fn)(void *);
  void *arg;
} ThreadStart;

#ifdef _WIN32
static DWORD WINAPI thread_main(LPVOID p) {
#else
static void *thread_main(void *p) {
#endif
  ThreadStart ts = *(ThreadStart *)p;
  free(p);
  ts.fn(ts.arg);
  return 0;
}

bool plat_thread(void (*fn)(void *), void *arg) {
  ThreadStart *ts = malloc(sizeof *ts);
  ts->fn = fn;
  ts->arg = arg;
#ifdef _WIN32
  HANDLE h = CreateThread(NULL, 0, thread_main, ts, 0, NULL);
  if (!h) {
    free(ts);
    return false;
  }
  CloseHandle(h);
  return true;
#else
  pthread_t t;
  if (pthread_create(&t, NULL, thread_main, ts) != 0) {
    free(ts);
    return false;
  }
  pthread_detach(t);
  return true;
#endif
}

bool plat_clipboard_png(const char *dst) {
#ifdef _WIN32
  (void)dst;
  return false; // en Windows lo hace raylib (GetClipboardImage)
#else
  // la salida del programa va directa al archivo
  const char *progs[2][6] = {{"wl-paste", "--no-newline", "--type", "image/png", NULL},
                             {"xclip", "-selection", "clipboard", "-t", "image/png", "-o"}};
  for (int p = 0; p < 2; p++) {
    char *argv[8] = {0};
    for (int k = 0; k < 6 && progs[p][k]; k++) argv[k] = (char *)progs[p][k];
    int out = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out < 0) return false;
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_adddup2(&fa, out, 1);
    int devnull = open("/dev/null", O_WRONLY);
    if (devnull >= 0) posix_spawn_file_actions_adddup2(&fa, devnull, 2);
    pid_t pid;
    int rc = posix_spawnp(&pid, argv[0], &fa, NULL, argv, environ);
    posix_spawn_file_actions_destroy(&fa);
    close(out);
    if (devnull >= 0) close(devnull);
    int status = 1;
    if (rc == 0) waitpid(pid, &status, 0);
    struct stat st;
    if (rc == 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0 && stat(dst, &st) == 0 && st.st_size > 8) {
      // ¿de verdad es un PNG?
      FILE *f = fopen(dst, "rb");
      unsigned char sig[4] = {0};
      if (f) {
        size_t got = fread(sig, 1, 4, f);
        (void)got;
        fclose(f);
      }
      if (sig[0] == 0x89 && sig[1] == 'P' && sig[2] == 'N' && sig[3] == 'G') return true;
    }
    unlink(dst);
  }
  return false;
#endif
}

long long plat_now_ms(void) {
#ifdef _WIN32
  FILETIME ft;
  GetSystemTimeAsFileTime(&ft);
  unsigned long long t = ((unsigned long long)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
  return (long long)(t / 10000ULL - 11644473600000ULL);
#else
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return (long long)tv.tv_sec * 1000 + tv.tv_usec / 1000;
#endif
}

void plat_uuid(char buf[37]) {
  static unsigned long long s = 0;
  if (!s) s = (unsigned long long)plat_now_ms() ^ ((unsigned long long)(size_t)&s << 16) ^ (unsigned long long)clock();
  unsigned char b[16];
  for (int i = 0; i < 16; i++) {
    // xorshift64*: suficiente para identificadores (no es criptográfico)
    s ^= s >> 12;
    s ^= s << 25;
    s ^= s >> 27;
    b[i] = (unsigned char)((s * 2685821657736338717ULL) >> 56);
  }
  b[6] = (b[6] & 0x0f) | 0x40;
  b[8] = (b[8] & 0x3f) | 0x80;
  snprintf(buf, 37, "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x", b[0], b[1], b[2], b[3], b[4],
           b[5], b[6], b[7], b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]);
}
