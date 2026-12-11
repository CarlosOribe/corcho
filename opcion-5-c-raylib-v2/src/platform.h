// Todo lo que depende del sistema operativo (Linux o Windows) está aquí.
// Las rutas siempre van en UTF-8.
#pragma once
#include <stdbool.h>
#include <stddef.h>

/** Carpeta de datos de la app (se crea si no existe):
 *  Linux:   ~/.local/share/dev.interfaceorg.corcho-c
 *  Windows: %APPDATA%\dev.interfaceorg.corcho-c */
const char *plat_data_dir(void);
/** Carpeta de tableros elegida (como la bóveda de Obsidian). Por defecto, la de datos.
 *  Dentro: tableros/<id>.json, tableros/.borrados/, adjuntos/ */
const char *plat_vault_dir(void);
/** Cambia la carpeta de tableros y la recuerda en config.json */
bool plat_set_vault(const char *dir);
const char *plat_attach_dir(void);
/** Nombres de los archivos de una carpeta (sin rutas). Liberar con plat_free_list */
int plat_list_dir(const char *dir, char ***out);
bool plat_rename(const char *from, const char *to);
bool plat_is_dir(const char *path);
/** Selector de carpeta del sistema. Devuelve la ruta (malloc) o NULL */
char *plat_pick_folder(const char *title);
/** Descarga una dirección http(s) a un archivo (como mucho maxBytes). Es lo único que usa la red */
bool plat_download(const char *url, const char *dst, long long maxBytes);

bool plat_mkdirs(const char *path);
/** Lee un archivo entero. Devuelve memoria con malloc (terminada en '\0') o NULL. */
char *plat_read_file(const char *path, size_t *len);
/** Escritura atómica: primero a .tmp y luego se renombra */
bool plat_write_atomic(const char *path, const char *data, size_t len);
/** Copia un archivo. Devuelve el tamaño copiado o -1 */
long long plat_copy_file(const char *src, const char *dst);
bool plat_is_file(const char *path);
/** Abre un archivo con el programa predeterminado del sistema */
void plat_open_path(const char *path);
/** Selector de archivos del sistema (varios). Devuelve cuántos; *out es un array de rutas (liberar con plat_free_list). */
int plat_pick_files(const char *title, char ***out);
void plat_free_list(char **list, int n);
long long plat_now_ms(void);
/** Rellena buf con un UUID v4 (37 bytes) */
void plat_uuid(char buf[37]);
/** Ejecuta fn(arg) en otro hilo (sin esperar a que termine) */
bool plat_thread(void (*fn)(void *), void *arg);
/** Imagen del portapapeles guardada como PNG en dst (Linux: wl-paste o xclip). false si no hay */
bool plat_clipboard_png(const char *dst);
/** Separador de rutas del sistema */
char plat_sep(void);
