# Pruebas de la versión C v2

Reproducen ratón y teclado de verdad (formato de eventos de raylib) en un Weston sin pantalla y comprueban el JSON guardado.

```sh
cmake --build build                       # las pruebas usan ../../build/corcho-c
weston --backend=headless --renderer=gl --width=1360 --height=860 --socket=wl-bench --idle-time=0 &
python3 func-c.py                         # todas las pruebas (tema 0)
python3 func-c.py paleta                  # solo las que contienen «paleta»
```

- `--idle-time=0` es obligatorio: si no, Weston apaga la pantalla a los 5 minutos y la app deja de recibir fotogramas.
- Las coordenadas son de la interfaz actual a 1360×860 y del tema 0. Si cambia la barra, los menús o el tema, hay que ajustarlas.
- `✔` pasa, `✘` falla, `·` se revisa a ojo en la captura. El programa sale con 1 si alguna falla.
- Capturas en `f/`, datos de prueba en `cfunc/` (se borran en cada prueba). Nunca tocan tu carpeta de datos real.
