//! Backend local. Solo usa la red para las tarjetas de enlace web (leer la página y
//! su imagen de vista previa, que se guardan para verlas sin conexión).
//!
//! Todo vive en una "carpeta de tableros" (como la bóveda de Obsidian) que el usuario
//! puede elegir. Dentro:
//!   tableros/<id>.json   un archivo por tablero
//!   tableros/.borrados/  los tableros borrados (por si acaso)
//!   adjuntos/            copias de los archivos adjuntos
//!
//! Si no se elige ninguna, se usa la carpeta de datos de la app:
//!   Linux:   ~/.local/share/<identifier>/
//!   Windows: %APPDATA%\<identifier>\
//! La carpeta elegida se recuerda en config.json, dentro de esa carpeta de datos.
//! (Este archivo es idéntico en las opciones 1 y 3.)

use serde::{Deserialize, Serialize};
use std::fs;
use std::io::Read;
use std::path::{Path, PathBuf};
use std::sync::Mutex;
use std::time::{Duration, SystemTime, UNIX_EPOCH};
use tauri::ipc::{InvokeBody, Request};
use tauri::{AppHandle, Manager, State};
use tauri_plugin_opener::OpenerExt;

const BOARDS_DIR: &str = "tableros";
const TRASH_DIR: &str = ".borrados";
const ATTACH_DIR: &str = "adjuntos";
const LEGACY_BOARD: &str = "tablero.json";
const CONFIG_FILE: &str = "config.json";
/// Tamaño máximo de una página web leída para la vista previa, y de su imagen
const MAX_PAGE: u64 = 3 * 1024 * 1024;
const MAX_IMAGE: u64 = 15 * 1024 * 1024;

type Res<T> = Result<T, String>;

fn err(e: impl std::fmt::Display) -> String {
    e.to_string()
}

struct Vault(Mutex<PathBuf>);

#[derive(Serialize, Deserialize, Default)]
struct Config {
    vault: Option<PathBuf>,
}

#[derive(Serialize)]
struct Attachment {
    name: String,
    stored: String,
    size: u64,
}

#[derive(Serialize)]
struct BoardMeta {
    id: String,
    name: String,
}

fn vault(state: &State<Vault>) -> PathBuf {
    state.0.lock().unwrap().clone()
}

/// Ids de tablero: solo letras, números, guiones. Así nunca se sale de la carpeta.
fn board_file(vault: &Path, id: &str) -> Res<PathBuf> {
    let ok = !id.is_empty() && id.len() <= 64 && id.chars().all(|c| c.is_ascii_alphanumeric() || c == '-' || c == '_');
    if !ok {
        return Err(format!("Id de tablero no válido: {id}"));
    }
    Ok(vault.join(BOARDS_DIR).join(format!("{id}.json")))
}

/// Crea la estructura de la carpeta y convierte el antiguo tablero.json en el primer tablero.
fn prepare_vault(app: &AppHandle, dir: &Path) -> Res<()> {
    fs::create_dir_all(dir.join(BOARDS_DIR)).map_err(err)?;
    fs::create_dir_all(dir.join(ATTACH_DIR)).map_err(err)?;
    let legacy = dir.join(LEGACY_BOARD);
    if legacy.is_file() {
        let target = dir.join(BOARDS_DIR).join("principal.json");
        if !target.exists() {
            fs::rename(&legacy, target).map_err(err)?;
        }
    }
    // permitir previsualizar imágenes de esta carpeta (protocolo asset:)
    app.asset_protocol_scope().allow_directory(dir.join(ATTACH_DIR), true).map_err(err)
}

fn config_path(app: &AppHandle) -> Res<PathBuf> {
    let dir = app.path().app_data_dir().map_err(err)?;
    fs::create_dir_all(&dir).map_err(err)?;
    Ok(dir.join(CONFIG_FILE))
}

fn write_atomic(file: &Path, contents: &str) -> Res<()> {
    let tmp = file.with_extension("json.tmp");
    fs::write(&tmp, contents).map_err(err)?;
    fs::rename(&tmp, file).map_err(err)
}

#[tauri::command]
fn get_vault(state: State<Vault>) -> String {
    vault(&state).to_string_lossy().into_owned()
}

#[tauri::command]
fn set_vault(app: AppHandle, state: State<Vault>, path: String) -> Res<String> {
    let dir = PathBuf::from(&path);
    if !dir.is_dir() {
        return Err(format!("No es una carpeta: {path}"));
    }
    prepare_vault(&app, &dir)?;
    let json = serde_json::to_string_pretty(&Config { vault: Some(dir.clone()) }).map_err(err)?;
    write_atomic(&config_path(&app)?, &json)?;
    *state.0.lock().unwrap() = dir;
    Ok(path)
}

/// Carpeta de adjuntos, terminada en separador, para construir rutas de previsualización.
#[tauri::command]
fn attachments_dir(state: State<Vault>) -> String {
    let mut s = vault(&state).join(ATTACH_DIR).to_string_lossy().into_owned();
    s.push(std::path::MAIN_SEPARATOR);
    s
}

#[tauri::command]
fn list_boards(state: State<Vault>) -> Res<Vec<BoardMeta>> {
    let dir = vault(&state).join(BOARDS_DIR);
    let mut out = Vec::new();
    for entry in fs::read_dir(dir).map_err(err)?.flatten() {
        let path = entry.path();
        if path.extension().and_then(|e| e.to_str()) != Some("json") {
            continue;
        }
        let Some(id) = path.file_stem().map(|s| s.to_string_lossy().into_owned()) else { continue };
        let name = fs::read_to_string(&path)
            .ok()
            .and_then(|t| serde_json::from_str::<serde_json::Value>(&t).ok())
            .and_then(|v| v.get("name").and_then(|n| n.as_str()).map(String::from))
            .unwrap_or_else(|| "Principal".into());
        out.push(BoardMeta { id, name });
    }
    out.sort_by_key(|b| b.name.to_lowercase());
    Ok(out)
}

#[tauri::command]
fn load_board(state: State<Vault>, id: String) -> Res<Option<String>> {
    let file = board_file(&vault(&state), &id)?;
    if !file.exists() {
        return Ok(None);
    }
    fs::read_to_string(file).map(Some).map_err(err)
}

/// Escritura atómica: primero a un .tmp y luego se renombra, así nunca queda un archivo a medias.
#[tauri::command]
fn save_board(state: State<Vault>, id: String, json: String) -> Res<()> {
    write_atomic(&board_file(&vault(&state), &id)?, &json)
}

/// No se borra de verdad: se mueve a tableros/.borrados/
#[tauri::command]
fn delete_board(state: State<Vault>, id: String) -> Res<()> {
    let v = vault(&state);
    let file = board_file(&v, &id)?;
    let trash = v.join(BOARDS_DIR).join(TRASH_DIR);
    fs::create_dir_all(&trash).map_err(err)?;
    let stamp = SystemTime::now().duration_since(UNIX_EPOCH).map_err(err)?.as_secs();
    fs::rename(file, trash.join(format!("{id}-{stamp}.json"))).map_err(err)
}

#[tauri::command]
fn import_attachment(state: State<Vault>, path: String) -> Res<Attachment> {
    let src = Path::new(&path);
    if !src.is_file() {
        return Err(format!("No es un archivo: {path}"));
    }
    let name = src
        .file_name()
        .map(|n| n.to_string_lossy().into_owned())
        .unwrap_or_else(|| "archivo".into());
    let stamp = SystemTime::now().duration_since(UNIX_EPOCH).map_err(err)?.as_millis();
    let stored = format!("{stamp}-{name}");
    let size = fs::copy(src, vault(&state).join(ATTACH_DIR).join(&stored)).map_err(err)?;
    Ok(Attachment { name, stored, size })
}

/// Nombre de archivo seguro: sin rutas ni caracteres raros, y no demasiado largo
fn safe_name(name: &str) -> String {
    let clean: String = name
        .chars()
        .map(|c| if c.is_control() || "/\\:*?\"<>|".contains(c) { '_' } else { c })
        .collect();
    let clean = clean.trim().trim_start_matches('.').to_string();
    let clean: String = clean.chars().rev().take(120).collect::<Vec<_>>().into_iter().rev().collect();
    if clean.is_empty() { "archivo".into() } else { clean }
}

/// Guarda bytes como un adjunto nuevo
fn store_bytes(dir: &Path, name: &str, data: &[u8]) -> Res<Attachment> {
    let name = safe_name(name);
    let stamp = SystemTime::now().duration_since(UNIX_EPOCH).map_err(err)?.as_millis();
    let stored = format!("{stamp}-{name}");
    fs::write(dir.join(ATTACH_DIR).join(&stored), data).map_err(err)?;
    Ok(Attachment { name, stored, size: data.len() as u64 })
}

/// Decodifica %XX (el nombre del archivo pegado llega así en una cabecera)
fn percent_decode(s: &str) -> String {
    let b = s.as_bytes();
    let mut out = Vec::with_capacity(b.len());
    let mut i = 0;
    while i < b.len() {
        if b[i] == b'%' && i + 2 < b.len() {
            let hex = std::str::from_utf8(&b[i + 1..i + 3]).ok();
            if let Some(v) = hex.and_then(|h| u8::from_str_radix(h, 16).ok()) {
                out.push(v);
                i += 3;
                continue;
            }
        }
        out.push(b[i]);
        i += 1;
    }
    String::from_utf8_lossy(&out).into_owned()
}

/// Imagen pegada desde el portapapeles: los bytes llegan sin convertir, el nombre en "x-name"
#[tauri::command]
fn save_attachment(state: State<Vault>, request: Request<'_>) -> Res<Attachment> {
    let InvokeBody::Raw(data) = request.body() else {
        return Err("Se esperaban los bytes del archivo".into());
    };
    let name = request
        .headers()
        .get("x-name")
        .and_then(|v| v.to_str().ok())
        .map(percent_decode)
        .unwrap_or_else(|| "imagen.png".into());
    store_bytes(&vault(&state), &name, data)
}

fn check_url(url: &str) -> Res<()> {
    let lower = url.to_ascii_lowercase();
    if lower.starts_with("http://") || lower.starts_with("https://") {
        Ok(())
    } else {
        Err("Solo se admiten direcciones http:// o https://".into())
    }
}

/// Descarga hasta `max` bytes de una dirección web
fn http_get(url: &str, max: u64) -> Res<Vec<u8>> {
    check_url(url)?;
    let agent = ureq::AgentBuilder::new()
        .timeout(Duration::from_secs(15))
        .redirects(6)
        .build();
    let resp = agent
        .get(url)
        .set("User-Agent", "Mozilla/5.0 (X11; Linux x86_64) Corcho/0.1")
        .set("Accept-Language", "es,en;q=0.8")
        .call()
        .map_err(err)?;
    let mut buf = Vec::new();
    resp.into_reader().take(max).read_to_end(&mut buf).map_err(err)?;
    Ok(buf)
}

/// HTML de una página (para leer su título, descripción e imagen)
#[tauri::command]
async fn fetch_page(url: String) -> Res<String> {
    let bytes = tauri::async_runtime::spawn_blocking(move || http_get(&url, MAX_PAGE))
        .await
        .map_err(err)??;
    Ok(String::from_utf8_lossy(&bytes).into_owned())
}

/// Descarga una imagen (la vista previa de un enlace) a la carpeta de adjuntos
#[tauri::command]
async fn download_attachment(state: State<'_, Vault>, url: String, name: String) -> Res<Attachment> {
    let dir = vault(&state);
    tauri::async_runtime::spawn_blocking(move || {
        let data = http_get(&url, MAX_IMAGE)?;
        store_bytes(&dir, &name, &data)
    })
    .await
    .map_err(err)?
}

/// Abre un enlace en el navegador del sistema
#[tauri::command]
fn open_url(app: AppHandle, url: String) -> Res<()> {
    check_url(&url)?;
    app.opener().open_url(url, None::<&str>).map_err(err)
}

#[tauri::command]
fn open_attachment(app: AppHandle, state: State<Vault>, stored: String) -> Res<()> {
    // Solo nombres simples: impide salir de la carpeta de adjuntos
    if stored.contains(['/', '\\']) || stored.contains("..") {
        return Err("Nombre de adjunto no válido".into());
    }
    let file = vault(&state).join(ATTACH_DIR).join(stored);
    app.opener().open_path(file.to_string_lossy(), None::<&str>).map_err(err)
}

/// Lee la carpeta recordada; si ya no existe, vuelve a la carpeta de datos de la app.
fn initial_vault(app: &AppHandle) -> Res<PathBuf> {
    let default = app.path().app_data_dir().map_err(err)?;
    let chosen = fs::read_to_string(config_path(app)?)
        .ok()
        .and_then(|t| serde_json::from_str::<Config>(&t).ok())
        .and_then(|c| c.vault)
        .filter(|p| p.is_dir());
    let dir = chosen.unwrap_or(default);
    prepare_vault(app, &dir)?;
    Ok(dir)
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    tauri::Builder::default()
        .plugin(tauri_plugin_dialog::init())
        .plugin(tauri_plugin_opener::init())
        .setup(|app| {
            let dir = initial_vault(app.handle())?;
            app.manage(Vault(Mutex::new(dir)));
            Ok(())
        })
        .invoke_handler(tauri::generate_handler![
            get_vault,
            set_vault,
            attachments_dir,
            list_boards,
            load_board,
            save_board,
            delete_board,
            import_attachment,
            save_attachment,
            open_attachment,
            fetch_page,
            download_attachment,
            open_url
        ])
        .run(tauri::generate_context!())
        .expect("error al iniciar la aplicación");
}
