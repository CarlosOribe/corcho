# InterfaceOrg: prototipos de tablero de ideas

Tres versiones de prueba de la misma idea: un tablero de corcho donde pones ideas,
las unes con hilos y les adjuntas archivos. Las tres:

- **Funcionan 100 % sin internet.** Las fuentes van dentro de la app, no hay CDN, y en la
  versión empaquetada la CSP impide que la interfaz se conecte a nada. La única conexión
  es cuando **tú añades un enlace web**: la app descarga una vez el título, la descripción y
  la imagen de la página, y los guarda en local para verlos sin conexión.
- **Funcionan en Linux y en Windows.**
- **Guardan todo en archivos locales**, en una carpeta que puedes elegir (como la bóveda
  de Obsidian): un `.json` legible por tablero y una carpeta `adjuntos/`.
- Tienen los mismos 4 temas (**Corcho, Pizarra, Papel, Neón**), búsqueda, colores por
  tarjeta, adjuntos con miniatura de imágenes, arrastrar archivos desde el explorador
  y un botón de prueba de rendimiento.
- **Deshacer y rehacer** (Ctrl+Z / Ctrl+Shift+Z o Ctrl+Y), con un historial por tablero.
- **Varios tableros**, y una idea puede **llevar a otro tablero** (con botón para volver).
- **Hilos con tipo y etiqueta**: Relación, Causa →, Depende de →, Apoya →, Contradice.
  Cada tipo tiene su color y su trazo en cada tema.
- **Copiar, cortar, pegar y duplicar** tarjetas (Ctrl+C/X/V/D), también entre tableros y
  entre apps. Pegar una **imagen** crea una foto; una **URL**, un enlace web; un **texto**, una nota.
- **Selección múltiple**: Shift + arrastrar en el fondo dibuja un rectángulo; Ctrl+clic
  añade o quita tarjetas. Abajo aparece una barra para colorear, duplicar, agrupar o borrar.
- **Zonas**: rectángulos con nombre para agrupar tarjetas. Al moverlas se llevan las
  tarjetas de dentro; se mueven por la barra del título y cambian de tamaño por la esquina.
- **#etiquetas** en el texto, con un filtro (botón **#**) que atenúa lo que no la lleva.
- **[[Enlaces]]** a otras ideas: al escribir `[[Nombre]]` se crea un hilo hacia esa idea
  (y la idea, si no existía).
- **Modo enfoque** (◎ o tecla **F**): atenúa todo lo que no está unido a la tarjeta seleccionada.
- **Markdown** en el texto: `**negrita**`, `*cursiva*`, listas, `# títulos`, `> citas`,
  `` `código` `` y **listas de tareas** `- [ ]` con barra de progreso.
- **Tipos de tarjeta** (menú ▾ junto a **+ Idea**): nota, nota mini, cartulina de título,
  **foto tipo polaroid** y **enlace web** con su vista previa guardada.
- **Ancho ajustable**: arrastra la esquina inferior derecha de una tarjeta.

| | Opción 1 | Opción 2 | Opción 3 |
|---|---|---|---|
| Carpeta | `opcion-1-svelte-tauri` | `opcion-2-react-electron` | `opcion-3-pixi-tauri` |
| Interfaz | Svelte 5 + Svelte Flow | React 19 + React Flow | TypeScript + PixiJS (WebGL) |
| Escritorio | Tauri 2 (Rust) | Electron | Tauri 2 (Rust) |
| Cómo se dibuja | HTML/CSS (DOM) | HTML/CSS (DOM) | GPU (WebGL), la interfaz en HTML |
| Tamaño instalador | ~5–10 MB | ~90–110 MB | ~5–10 MB |
| Memoria en uso | baja | media-alta | baja |
| Estilos y temas | CSS: total libertad | CSS: total libertad | temas como datos en TS; más trabajo por estilo |
| Rendimiento | muy bueno hasta unos miles de tarjetas | muy bueno hasta unos miles | decenas de miles |
| Motor web | WebKitGTK en Linux, WebView2 en Windows | Chromium (igual en todos) | WebKitGTK / WebView2 |
| Ecosistema | grande | el más grande | medio |
| Código | el más corto y legible | algo más verboso | más código propio (pan, zoom, hit-test…) |

## Cómo probarlas

Requisitos comunes: **Node.js 22+**.
Para las opciones con Tauri también necesitas **Rust** (`rustup`). En Windows, además, las
"Build Tools de Visual Studio" (C++); WebView2 ya viene con Windows 10/11.

```bash
cd opcion-1-svelte-tauri   # o la carpeta que quieras probar
npm install
npm run app                # abre la app de escritorio en modo desarrollo
npm run app:build          # genera el instalador (.deb/.AppImage/.rpm o .msi/.exe)
npm run dev                # solo la interfaz en el navegador (sin adjuntos)
```

La primera vez, `npm run app` en las opciones de Tauri compila Rust, y tarda ~2 minutos.
Las siguientes veces arranca en segundos.

> Los instaladores de Windows se generan **en Windows**: copia la carpeta, ejecuta
> `npm install` y `npm run app:build`. El código es el mismo y no hay que cambiar nada.

## Uso

- **Doble clic en el fondo**: nueva idea
- **Arrastrar la chincheta** de una tarjeta hasta otra: unirlas con un hilo
- **Supr / Retroceso**: borrar lo seleccionado (tarjeta o hilo)
- **Ctrl+Z / Ctrl+Shift+Z (o Ctrl+Y)**: deshacer / rehacer. También los botones ↶ ↷
- **Clic en un hilo** (o en su etiqueta): abajo aparece el editor del hilo: tipo,
  etiqueta, ⇄ invertir la dirección y ✂ cortar
- **📋 nombre del tablero ▾** (arriba): renombrar, cambiar de tablero, crear uno nuevo,
  borrarlo (dos clics) y **📁 Cambiar carpeta…**
- **🔗 en una tarjeta** (opciones 1 y 2) o **↗ Tablero** en su editor (opción 3): enlazar la
  idea con otro tablero, o crear uno nuevo a partir de ella. En la tarjeta aparece
  **↗ nombre**; al pulsarlo entras en ese tablero, y **← nombre** (arriba) te devuelve
- **Soltar archivos** sobre una tarjeta: adjuntarlos. Si los sueltas en el fondo, se crea una idea nueva.
- **Rueda**: zoom · **arrastrar el fondo**: moverse
- **Shift + arrastrar** en el fondo: seleccionar varias · **Ctrl+clic**: añadir/quitar de la selección
- **Ctrl+A**: seleccionar todo · **Ctrl+C / X / V / D**: copiar / cortar / pegar / duplicar
- **▾ junto a + Idea**: lista de tareas, nota mini, cartulina, foto, zona o enlace web
- **#**: filtrar por etiqueta · **◎ o F**: enfoque · **Esc**: quitar el filtro o el enfoque
- **Esquina inferior derecha** de una tarjeta: cambiar el ancho (en las zonas, el tamaño)
- Opciones 1 y 2: **clic en el texto** de una tarjeta para editarlo (se ve con formato al
  salir). Clic en una casilla `☐` la marca, en una `#etiqueta` filtra y en un `[[enlace]]` te lleva a esa idea.
- Opción 3: **doble clic en una tarjeta** o **Enter** para editarla, con el tipo de tarjeta
  arriba. Las casillas de tarea se marcan con un clic en el lienzo; las etiquetas y los
  enlaces se usan desde el botón **#** y el editor (el lienzo no tiene texto pulsable).
  **Doble clic en la barra de una zona** para cambiarle el nombre.

## Dónde quedan tus datos

Cada app guarda sus tableros en la **carpeta de tableros** que elijas desde el menú
📋 → **📁 Cambiar carpeta…**. Dentro de ella:

```
tableros/<id>.json     un archivo por tablero (JSON legible)
tableros/.borrados/    los tableros que borras (no se pierden)
adjuntos/              copias de los archivos adjuntos
```

Mientras no elijas ninguna, se usa la carpeta de datos de cada app:

| | Linux | Windows |
|---|---|---|
| Opción 1 | `~/.local/share/dev.interfaceorg.corcho-svelte/` | `%APPDATA%\dev.interfaceorg.corcho-svelte\` |
| Opción 2 | `~/.config/Corcho React/` | `%APPDATA%\Corcho React\` |
| Opción 3 | `~/.local/share/dev.interfaceorg.corcho-pixi/` | `%APPDATA%\dev.interfaceorg.corcho-pixi\` |

La carpeta elegida se recuerda en `config.json`, dentro de esa misma carpeta de datos.
Si tenías un `tablero.json` de la versión anterior, la app lo convierte sola en
`tableros/principal.json` la primera vez que se abre.

Las tres usan **el mismo formato** (`src/model.ts`), así que pueden abrir la misma carpeta
de tableros. Puedes ponerla en Syncthing, Nextcloud o un repositorio Git. Evita, eso sí,
tener **el mismo tablero** abierto en dos apps a la vez: la última que guarde gana.

## Cómo está organizado el código (para mantener y ampliar)

```
src/model.ts      → los datos: Idea, Link, Group (zona), Board, tipos de tarjeta y de hilo,
                    historial, etiquetas, [[enlaces]], tareas, portapapeles.
                    No sabe nada de la interfaz. Idéntico en las tres.
src/markdown.ts   → Markdown → bloques; de ahí a HTML (1 y 2) o a texto de PixiJS (3)
src/clipboard.ts  → Ctrl+C/X/V fuera de los campos de texto (idéntico en las tres)
src/web.ts        → vista previa de los enlaces web (título, descripción, imagen)
src/library.ts    → la biblioteca de tableros: abrir, crear, borrar, volver atrás,
                    guardado automático y deshacer. Sin framework, idéntico en las tres.
src/storage.ts    → leer/guardar en disco (Tauri o Electron) con un contrato único
src/themes.css    → los temas: SOLO variables CSS. Un tema nuevo = copiar un bloque.
src/cards.css     → la forma de tarjetas, hilos y barra (usa solo variables)
src/boards.css    → menú de tableros, editor de hilos, enlaces entre tableros
src/features.css  → Markdown, tipos de tarjeta, zonas, barra de selección, filtros
IdeaCard / Zone / ThreadEdge / Board → componentes de la interfaz
src-tauri/src/lib.rs  o  electron/main.cjs → el "backend" local (archivos y descarga de
                    las vistas previas web)
```

(En la opción 1, los `.ts` y los componentes están en `src/lib/`.)

**Añadir un tema** (opciones 1 y 2): copia el bloque `[data-theme='papel']` de `themes.css`,
cámbiale el nombre y añádelo a `THEMES` en `model.ts`. En la opción 3 se añade además
su versión para el lienzo en `canvasThemes.ts`. Los colores de los tipos de hilo de cada
tema son las variables `--k-causa`, `--k-depende`, `--k-apoya` y `--k-contradice`.

**Añadir un tipo de hilo**: añádelo a `LINK_KINDS` en `model.ts`, ponle color en cada tema
(`themes.css`, y `kinds` en `canvasThemes.ts` para la opción 3) y, si quieres, un trazo
propio en `boards.css`.

## Opción 4: C + raylib

Carpeta `opcion-4-c-raylib`. Es la misma app escrita en C, **con las mismas mejoras**
que las opciones 1–3:

- deshacer y rehacer (Ctrl+Z, Ctrl+Shift+Z / Ctrl+Y), con historial propio por tablero;
- varios tableros en una carpeta que eliges, enlaces de una idea a otro tablero y «←» para volver;
- tipos de hilo (relación, causa, depende de, apoya, contradice) con etiqueta e inversión;
- copiar, cortar, pegar y duplicar (Ctrl+C/X/V/D), con un formato compatible con las otras opciones;
- selección múltiple (Ctrl+clic, Shift+arrastrar, Ctrl+A) y zonas para agrupar;
- filtro por `#etiqueta`, `[[enlaces]]` entre ideas (crea la idea si no existe) y modo enfoque (F);
- Markdown (títulos, listas, citas, código, negrita, cursiva, tachado) y tareas `- [ ]` con barra de progreso;
- tipos de tarjeta: nota, mini, título, foto (polaroid) y web (descarga título, texto e imagen);
- ancho de la tarjeta con el asa de la esquina, pegar imágenes y soltar archivos;
- además: 4 temas, adjuntos con miniatura, búsqueda, minimapa, zoom y la prueba de +1000 ideas.

```bash
cd opcion-4-c-raylib
cmake -B build            # en Windows igual (con Visual Studio o MinGW)
cmake --build build       # → build/corcho-c  (un único ejecutable de ~2,4 MB)
```

Guarda los tableros en la carpeta que elijas (por defecto
`~/.local/share/dev.interfaceorg.corcho-c/`; en Windows `%APPDATA%\dev.interfaceorg.corcho-c\`),
con la misma estructura que las otras opciones: `tableros/<id>.json` (formato v3),
`tableros/.borrados/` y `adjuntos/`. Un `tablero.json` antiguo se convierte solo.

**Cómo está hecha:**

- **raylib** (OpenGL) dibuja todo, también la interfaz. No hay HTML ni CSS: cada botón,
  campo de texto, sombra y curva se dibuja a mano en cada fotograma ("modo inmediato").
- **cJSON** lee y guarda el JSON.
- Las dos librerías están copiadas en `vendor/`, y las fuentes van dentro del ejecutable,
  así que no hace falta instalar nada.

| Archivo | Qué hace |
|---|---|
| `src/model.c` | datos, JSON, etiquetas, `[[enlaces]]`, tareas y portapapeles (como `model.ts`) |
| `src/board.c` | lienzo: tarjetas por tipo, hilos, zonas, selección, arrastre, edición |
| `src/ui.c` | barra, menús (tableros, tipos, etiquetas, enlace), barras de abajo, minimapa |
| `src/main.c` | tableros en disco, historial, adjuntos y descarga de páginas web |
| `src/md.c` | Markdown: partir en líneas con estilos y saber qué hay bajo el ratón |
| `src/icons.c` | iconos dibujados con líneas (las fuentes no traen símbolos) |
| `src/theme.c` | los 4 temas como datos, y la textura del fondo |
| `src/text.c` | fuentes, partir líneas, cursor de texto, cursiva |
| `src/platform.c` | archivos, carpetas, selector, portapapeles de imágenes y descargas (Linux y Windows) |

**Qué se nota respecto a las otras:**

- **Arranca al instante** y pesa ~2,4 MB, sin motor web.
- **Rendimiento:** con 1000 tarjetas en pantalla va a ~60 fps en la gráfica integrada
  (con 2000 a la vista, ~30 fps).
- **Mucho más código propio:** ~6.500 líneas de C frente a las ~3.600 de la opción 1.
  Hay que programar cosas que el navegador da hechas: Markdown, partir el texto en líneas,
  el cursor, las sombras, los bordes discontinuos y hasta los iconos.
- **El texto es más limitado:** no hay selección con el ratón ni emojis (solo letras
  latinas, tildes y ñ), y la cursiva es la letra normal inclinada.
  Tampoco hay corrector ni métodos de entrada para otros idiomas.
- **La vista previa web** usa `curl` en segundo plano (Windows: `URLDownloadToFile`);
  lee las etiquetas `og:` de la página y guarda la imagen en `adjuntos/`.
- **Pegar imágenes** usa `wl-paste` o `xclip` en Linux.
- **Cambiar el aspecto es más laborioso:** no hay CSS, así que un tema son números en
  `theme.c`, y un efecto nuevo hay que dibujarlo a mano.
- "Vaciar" pide un segundo clic ("¿Vaciar?") en vez de un cuadro de diálogo.

## Opción 5: C + raylib v2 (Interfaz Rediseñada & Nuevas Funcionalidades)

Carpeta `opcion-5-c-raylib-v2`. Es la versión evolucionada de la Opción 4 en C nativo con raylib, preservando su peso ultraligero (~2,3 MB) y todas sus funciones originales, e introduciendo:

- **Barra superior dividida en 3 islas flotantes**: contexto/estado con indicador verde `●` de guardado local a la izquierda, buscador central omnibox, y herramientas + temas + menú `⋯` a la derecha.
- **Paleta de Comandos (`Ctrl+K`)**: buscador interactivo con centrado y zoom automático a la tarjeta encontrada, salto entre tableros y ejecución de comandos sin ratón.
- **Puertos magnéticos inteligentes de conexión**: cálculo automático del punto de anclaje más cercano entre tarjetas en los 4 bordes (Norte, Sur, Este, Oeste), eliminando hilos enredados.
- **Nuevo tipo de tarjeta**: Snippet de Código (`codigo`) con contraste oscuro y tipografía técnica.
- **Auto-organización en Zonas**: botón `⊞ Auto-organizar` para ordenar automáticamente en cuadrícula limpia las tarjetas contenidas en una zona.
- **HUD espacial inferior**: controles horizontales de zoom (`[ − ] [ 100% ] [ + ] [ ⛶ ]`) integrados con el minimapa, y estadísticas discretas en la esquina inferior izquierda.

```bash
cd opcion-5-c-raylib-v2
cmake -B build
cmake --build build
./build/corcho-c
```

## Mi recomendación

**Opción 1 (Svelte + Tauri)** para tu caso: la app es ligera, los temas son libres con CSS
y es el código más fácil de leer y ampliar. Si en Linux notas tirones (WebKitGTK es el
punto débil), la **opción 2** usa exactamente las mismas ideas con Chromium, que va igual
de fluido en todos los sistemas. La **opción 3** solo compensa si algún día un tablero va a
tener decenas de miles de elementos, porque cada estilo nuevo cuesta más.

Las opciones 1 y 2 se pueden mezclar: la interfaz Svelte funciona dentro de Electron y la
React dentro de Tauri. Lo único que cambia es `storage.ts`.
