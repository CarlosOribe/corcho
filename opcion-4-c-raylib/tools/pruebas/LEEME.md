# Pruebas de la versión C

Reproducen ratón y teclado de verdad (formato de eventos de raylib) en un Weston sin pantalla y comprueban el JSON guardado.

```sh
weston --backend=headless --renderer=gl --width=1360 --height=860 --socket=wl-bench --idle-time=0 &
TH=0 python3 func-c.py            # todas las pruebas, tema 0..4 (Cuaderno, Metro, Suiza, Lienzo, Corcho)
TH=3 python3 func-c.py tablero    # solo las que contienen «tablero»
```

`--idle-time=0` es obligatorio: si no, Weston apaga la pantalla a los 5 minutos y la app deja de recibir fotogramas.
Las coordenadas dependen del tema (la altura de las tarjetas cambia con el tamaño del título).
Capturas en `f/`, datos de prueba en `cfunc/` (se borran en cada prueba).
