# Opción 5: C + raylib v2 (Interfaz Rediseñada & Nuevas Funcionalidades)

Esta versión es una evolución directa de la **Opción 4 (C + raylib)**, manteniendo el 100% de sus virtudes fundamentales (ejecutable autónomo de ~2,3 MB, cero dependencias externas, gráficos acelerados por OpenGL inmediato, 100% offline y local-first), pero introduciendo una interfaz renovada y nuevas capacidades funcionales.

## 🚀 Novedades y Mejoras Implementadas

### 1. Barra Superior Rediseñada en 3 Bloques (Top Command Bar)
- **Bloque Izquierdo**: Identidad `Corcho` con indicador verde `●` de guardado local atómico en tiempo real, selector de tableros desplegable con breadcrumb integrado (`← Volver`) y botones discretos de deshacer/rehacer (`↶ ↷`).
- **Bloque Central (Omnibox & Buscador)**: Barra central estilizada con chip `Ctrl K`. Al hacer clic o presionar la combinación de teclas, se despliega la **Paleta de Comandos**.
- **Bloque Derecho (Herramientas y Estilo)**: Botón primario de acento `+ Idea` con desplegable rápido de tipos, filtro de `# Etiquetas`, modo `◎ Enfoque (F)`, selector de los 8 temas (*Corcho, Pizarra, Papel, Neón, Blueprint, Nórdico, Obsidiana, Cuaderno*) y menú `⋯` de opciones avanzadas.

### 2. Paleta de Comandos Global (`Ctrl+K`)
- Acceso inmediato con el teclado (`Ctrl+K` o `Ctrl+P`) o clic en el buscador central.
- **Búsqueda interactiva de ideas**: Escribe palabras clave y navega con flechas `↑ ↓` y `Enter` para centrar y enfocar automáticamente la cámara en la tarjeta encontrada.
- **Salto entre tableros**: Cambia de tablero al instante sin pasar por menús.
- **Acciones rápidas**: Crear notas, snippets de código, polaroids, cambiar temas o encuadrar el lienzo.

### 3. Puertos Magnéticos de Conexión en Tarjetas (Smart Connection Ports)
- Al conectar tarjetas o pasar el ratón, se muestran los 4 puertos magnéticos en los bordes (*Norte, Sur, Este, Oeste*).
- El motor de trazado de hilos calcula automáticamente el par de puertos más cercano entre las tarjetas conectadas, eliminando el "efecto spaghetti" y los cruces forzados por el centro del texto.

### 4. Nuevo Tipo de Tarjeta: Snippet de Código (`K_CODE`)
- Tarjeta estilizada con fondo oscuro contrastado (`#182128`), tipografía de código limpia y cabecera de lenguaje, ideal para notas técnicas y arquitectura.

### 5. Auto-Organización en Zonas (`Auto-layout`)
- Al seleccionar una zona, la barra inferior incluye ahora el botón `⊞ Auto-organizar`.
- Distribuye automáticamente todas las tarjetas interiores en una cuadrícula/masonry limpia y ajusta la altura de la zona para que todo encaje sin solapamientos.

### 6. Más funciones
- **Exportar** el tablero a PNG (solo el tablero, sin la interfaz), a Markdown y a JSON Canvas (Obsidian). Se guardan en la carpeta de datos.
- **Modo dibujo** (P) con lápiz y goma (E), **modo Zen** de presentación (F10) e **insignias** en las tarjetas (B).
- **Blueprint** dibuja las notas con borde blanco, como un plano.

### 7. HUD Espacial Inferior & Navegación de Cámara
- Controles de zoom compactos en la esquina inferior derecha: `[ − ] [ 100% ] [ + ] [ ⛶ ]` (*Fit View / Shift+1*).
- Minimapa panorámico integrado directamente junto a los controles de zoom.
- Estadísticas técnicas y ruta local reubicadas como una píldora discreta en la esquina inferior izquierda con tooltip al pasar el ratón.

---

## 🛠️ Cómo Compilar y Ejecutar

Requisitos: **CMake 3.16+** y compilador de C (**GCC** o **Clang** en Linux; **Visual Studio** o **MinGW** en Windows). Raylib y cJSON ya están incluidos dentro de `vendor/`.

```bash
cd opcion-5-c-raylib-v2
cmake -B build
cmake --build build
./build/corcho-c
```

## 🧪 Pruebas automáticas

`tools/pruebas/func-c.py` reproduce ratón y teclado reales en un Weston sin pantalla y comprueba el JSON guardado (35 pruebas). Cómo correrlas: `tools/pruebas/LEEME.md`.

## 📁 Almacenamiento Local y Compatibilidad

Usa el mismo formato JSON v3 que las demás versiones, pero **su propia carpeta de datos**:
- En Linux: `~/.local/share/dev.interfaceorg.corcho-c2/`
- En Windows: `%APPDATA%\dev.interfaceorg.corcho-c2\`

La primera vez que se abre copia los tableros y adjuntos de la opción 4 (`dev.interfaceorg.corcho-c`); el original no se toca.
Va aparte porque la opción 4 no conoce los dibujos, las tarjetas de código ni los temas nuevos, y al guardar los perdería.
Los tableros de las otras versiones se abren aquí sin problemas; en sentido contrario se pierde lo que es solo de esta versión.
Si eliges a mano la misma carpeta de bóveda en las dos versiones, vuelven a compartirla.
