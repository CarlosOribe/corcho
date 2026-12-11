# Corcho C v2 (opcion-5): contexto

## Problema
Hay dos versiones en C del tablero que crecieron por separado el 29/11. La `opcion-4` tiene el rediseño (barra fija, menú «⋯», cinco mundos, hilos que esquivan tarjetas, 60 fps con 3000 tarjetas). La `opcion-5` tiene funciones nuevas (paleta Ctrl+K, puntos de conexión, tarjetas de código, auto-organizar, dibujo, Zen, exportar, insignias, 8 temas). El usuario trabaja con la `opcion-5` (es la de rofi) y quiere que también tenga lo del rediseño.

## Solución
Llevar el rediseño de la `opcion-4` a la `opcion-5` por partes, sin perder ninguna función de la `opcion-5`, con pruebas automáticas que vigilen que nada se rompe.

## Principios irrenunciables
1. No se pierde ninguna función ni atajo que ya exista en la `opcion-5`.
2. Nunca más lenta: redibujo solo con eventos (CPU ~0 % en reposo), 60 fps con 1000 tarjetas.
3. Los tableros guardados se siguen abriendo igual: los ids de tema, tipo de tarjeta y tipo de hilo que ya estén en disco no cambian de significado.
4. Nada de emojis ni glifos que la fuente no tenga; los iconos son trazos de `src/icons.c`.
5. Un solo ejecutable sin dependencias, 100 % local.

## Lo existente (Etapa 0)
- Qué hace: todo lo del README de esta carpeta, más los arreglos del 10/12 (carpeta de datos propia `dev.interfaceorg.corcho-c2`, exportaciones sin cortes, PNG sin interfaz, paleta con tildes y Ctrl+P, auto-organizar sin solapes, sin emojis, borde blanco en Blueprint).
- Cómo se corre: `cmake -B build && cmake --build build && ./build/corcho-c`. Rofi abre `build/corcho-c`.
- Cómo se prueba: `tools/pruebas/func-c.py` (ver su LEEME), desde la etapa 1. Las de la `opcion-4` (`opcion-4-c-raylib/tools/pruebas/func-c.py`) reproducen ratón y teclado en un Weston sin pantalla y miran el JSON guardado; dependen de las coordenadas de la interfaz.
- Línea base de las pruebas en la `opcion-4` (10/12, mundo 0): 22 pasan, 0 fallan y 5 se revisan a ojo por captura (filtro #, enfoque, búsqueda, zoom).
- Línea base (10/12): compila sin avisos con `-Wall -Wextra`; con ASan/UBSan arranca y exporta sin errores. Único aviso de UBSan: `qsort` con lista vacía en `main.c:117` (inofensivo, viene de la `opcion-4`).
- Git: repositorio público https://github.com/CarlosOribe/corcho (rama main), creado el 11/12. Cada etapa validada se sube en su commit.

## Decisiones de la fusión (aprobadas por el usuario el 10/12)
- **Temas:** los 5 mundos del rediseño (Cuaderno, Metro, Suiza, Lienzo, Corcho) más los 3 propios de la `opcion-5` que no tienen equivalente (Blueprint, Nórdico, Obsidiana) = 8. Pizarra, Papel, Neón y el Cuaderno viejo de la `opcion-5` desaparecen; sus ids guardados se abren con el mundo que los reemplazó (igual que hizo la `opcion-4`).
- **Barra:** la barra fija del rediseño con su menú «⋯»; el buscador de esa barra abre la paleta Ctrl+K. Lo que hoy está en la barra de 3 bloques pasa a la barra fija o al «⋯».
- **Hilos:** la forma de cada mundo (curva, metro a 45°, codos) y el esquive de tarjetas del rediseño. Los puntos de control que se arrastran a mano se respetan: si un hilo tiene punto de control, manda el punto. Los puntos de conexión en los bordes se dejan solo para la curva.

## Mapa de etapas

| Etapa | Contenido | Estado |
|---|---|---|
| 0. Lo existente | `opcion-5` con los arreglos del 10/12 | validada |
| 1. Pruebas automáticas | `tools/pruebas` en la `opcion-5`: las 27 pruebas de la `opcion-4` adaptadas a esta interfaz, más paleta, código, auto-organizar, exportar, dibujo y Zen | validada (11/12) |
| 1.5. Selección de texto con el ratón | arrastrar dentro de una tarjeta para seleccionar texto (la `opcion-4` lo tiene, la `opcion-5` no) | entregada (esperando prueba): 30 bien, 5 a ojo |
| 2. Barra y menú «⋯» | barra fija del rediseño, buscador que abre la paleta, menú «⋯» (+1000, vaciar, atajos, fps, carpeta, exportar, Zen), pie con zoom y estado; sin tira de ayuda fija | pendiente |
| 3. Mundos | estructura de tema del rediseño; Cuaderno, Metro, Suiza, Lienzo y Corcho; Blueprint, Nórdico y Obsidiana pasados a esa estructura; ids viejos mapeados | pendiente |
| 4. Hilos | forma por mundo y esquive de tarjetas, conviviendo con puntos de control, tipo ortogonal y puntos de conexión | pendiente |
| 5. Rendimiento | nivel de detalle al alejar (60 fps con 3000 tarjetas) y medición con CORCHO_BENCH | pendiente |

Estados: pendiente → diseñada → en curso → entregada (esperando prueba) → validada.

Arreglos traídos de la `opcion-4` en la etapa 1 (las pruebas los destaparon):
- Pegar dentro de un campo funciona aunque el sistema no tenga portapapeles (copia propia de lo último copiado).
- Inicio, Fin, ↑ y ↓ al editar una tarjeta cierran la selección (antes, pegar tras Inicio reemplazaba todo el título).

Ideas anotadas para después:
- Paleta: ordenar resultados por coincidencia, no por orden de creación.
- Blueprint: mostrar el color de la tarjeta (franja o chincheta) además del borde blanco.
- Auto-organizar: columnas de ancho variable para tarjetas de anchos muy distintos.
- Decidir si se borra la `opcion-4` cuando la etapa 5 esté validada.
- Versión Pixi: ponerla al día.
