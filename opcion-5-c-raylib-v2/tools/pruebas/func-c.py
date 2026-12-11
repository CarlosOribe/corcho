# Pruebas funcionales de la versión C v2: eventos reales reproducidos por raylib + el JSON guardado.
# Las coordenadas son de la interfaz actual (1360×860) y del tema TH (por defecto 0).
import glob, json, os, shutil, subprocess, sys
from rae import Rae
B = os.path.dirname(os.path.abspath(__file__)); OUT = f'{B}/f'
EXE = os.path.normpath(f'{B}/../../build/corcho-c')
DATA = f'{B}/cfunc'; V = f'{DATA}/dev.interfaceorg.corcho-c2'
TH = os.environ.get('TH', '0')
os.makedirs(OUT, exist_ok=True)

def run(r, name, keep=False):
    if not keep: shutil.rmtree(DATA, ignore_errors=True)
    r.shot(); last = r.save(f'{B}/cf.rae')
    env = dict(os.environ, WAYLAND_DISPLAY='wl-bench', XDG_DATA_HOME=DATA, XDG_CONFIG_HOME=f'{DATA}/cfg', CORCHO_NO_EXTERNAL='1',
               CORCHO_REPLAY=f'{B}/cf.rae', CORCHO_SHOTS=f'{OUT}/c-{name}', CORCHO_SHOT=f'{OUT}/c-{name}-fin.png', CORCHO_SHOT_FRAME=str(last + 40))
    if not keep: env['CORCHO_THEME'] = TH
    env.pop('DISPLAY', None)
    subprocess.run([EXE], env=env, stderr=subprocess.DEVNULL, stdout=subprocess.DEVNULL, timeout=90)

def state():
    files = glob.glob(f'{V}/tableros/*.json')
    last = open(f'{V}/ultimo-tablero.txt').read().strip() if os.path.exists(f'{V}/ultimo-tablero.txt') else None
    cur = next((f for f in files if os.path.basename(f) == f'{last}.json'), files[0] if files else None)
    b = json.load(open(cur)) if cur else None
    return dict(boards=len(files), board=b, all=[json.load(open(f))['name'] for f in files])

def by(s, t): return next((i for i in s['board']['ideas'] if i['title'] == t), None)

# Barra superior, menús y barras de abajo
EMPTY = (560, 720); MORE = (1318, 36); BOARDS = (145, 36); ADD = (1037, 36); KINDS = (1072, 36); TAG = (1105, 36)
FOCUS = (1138, 36); DRAW = (1172, 36); THEME = (1245, 36); UNDO = (225, 36); REDO = (258, 36); OMNI = (680, 36)
MENU_X = 1200; BAR_Y = 822
tests = []
def test(name):
    def deco(f): tests.append((name, f)); return f
    return deco

@test('Crear idea (doble clic en el fondo)')
def _():
    r = Rae(); r.dbl(*EMPTY); r.key('esc'); r.wait(40); run(r, 'crear')
    n = len(state()['board']['ideas']); return n == 7, f'{n} ideas'

@test('Crear idea con el botón «+ Idea»')
def _():
    r = Rae(); r.click(*ADD); r.key('esc'); r.wait(40); run(r, 'boton')
    n = len(state()['board']['ideas']); return n == 7, f'{n} ideas'

@test('Editar título (Ctrl+A) y texto Markdown')
def _():
    r = Rae(); r.click(741, 308); r.key('a', ('ctrl',)); r.type('Colores'); r.key('enter'); r.type(' **muy** importante'); r.key('esc'); r.wait(40); run(r, 'editar')
    i = by(state(), 'Colores'); return bool(i and i['body'].endswith('**muy** importante')), f"título={bool(i)} texto={i and i['body'][-20:]!r}"

@test('Seleccionar palabra (Shift+Ctrl+←) y escribir encima')
def _():
    r = Rae(); r.click(520, 425); r.key('enter'); r.key('left', ('ctrl', 'shift')); r.type('notas'); r.key('esc'); r.wait(40); run(r, 'selpalabra')
    i = by(state(), 'Proyecto: tablero de notas'); return i is not None, 'título=' + str(i and i['title'])

@test('Seleccionar con Shift+← y cortar/pegar (Ctrl+X / Ctrl+V)')
def _():
    r = Rae(); r.click(520, 425); r.key('enter'); [r.key('left', ('shift',)) for _ in range(5)]; r.key('x', ('ctrl',)); r.key('home'); r.key('v', ('ctrl',)); r.key('esc'); r.wait(40); run(r, 'selcortar')
    i = by(state(), 'ideasProyecto: tablero de '); return i is not None, 'títulos=' + ', '.join(x['title'] for x in state()['board']['ideas'][:6])

@test('Seleccionar texto arrastrando con el ratón')
def _():
    r = Rae(); r.click(741, 308); r.wait(6); r.drag(699, 308, 735, 308, steps=8); r.type('Ideas'); r.key('esc'); r.wait(40); run(r, 'selraton')
    t = [i['title'] for i in state()['board']['ideas']]; ok = 'Ideas visuales' in t; return ok, ', '.join(t)

@test('Marcar tarea y barra de progreso')
def _():
    r = Rae(); r.click(991, 484); r.wait(40); run(r, 'tarea')
    b = by(state(), 'Por hacer')['body']; return '- [x] Probar las zonas' in b, b.split('\n')[1]

@test('Deshacer y rehacer (teclado y botones)')
def _():
    r = Rae(); r.click(991, 484); r.wait(30); r.click(*EMPTY); r.key('z', ('ctrl',)); r.wait(40); run(r, 'undo')
    a = '- [ ] Probar' in by(state(), 'Por hacer')['body']
    r = Rae(); r.click(991, 484); r.wait(30); r.click(*EMPTY); r.click(*UNDO); r.wait(30); r.click(*REDO); r.wait(40); run(r, 'redo')
    b = '- [x] Probar' in by(state(), 'Por hacer')['body']
    return a and b, f'deshacer={a} rehacer(botones)={b}'

@test('Unir con la chincheta (nuevo hilo)')
def _():
    r = Rae(); r.drag(267, 220, 1040, 540, steps=20); r.wait(40); run(r, 'unir')
    s = state(); a, b = by(s, 'Local primero')['id'], by(s, 'Por hacer')['id']
    ok = any({l['from'], l['to']} == {a, b} for l in s['board']['links']); return ok, f"{len(s['board']['links'])} hilos"

@test('Tipo y etiqueta del hilo (barra del hilo)')
def _():
    r = Rae(); r.click(540, 598); r.wait(6); r.click(638, BAR_Y); r.click(870, BAR_Y); r.key('a', ('ctrl',)); r.type('choca'); r.key('enter'); r.wait(40); run(r, 'hilo')
    l = next((l for l in state()['board']['links'] if l['label'] == 'choca'), None)
    return bool(l and l['kind'] == 'contradice'), (f"{l['kind']}/{l['label']}" if l else 'sin cambios')

@test('Hilo ortogonal (barra del hilo)')
def _():
    r = Rae(); r.click(540, 598); r.wait(6); r.click(720, BAR_Y); r.wait(40); run(r, 'orto')
    kinds = sorted(l['kind'] for l in state()['board']['links']); return 'ortogonal' in ' '.join(kinds) or 'orto' in ' '.join(kinds), ', '.join(kinds)

@test('Selección múltiple (Shift+arrastrar) y duplicar')
def _():
    r = Rae(); r.drag(150, 190, 620, 450, steps=12, mods=('shift',)); r.key('d', ('ctrl',)); r.wait(40); run(r, 'multi')
    n = len(state()['board']['ideas']); return n >= 8, f'{n} ideas (≥2 duplicadas)'

@test('Copiar y pegar (Ctrl+C / Ctrl+V)')
def _():
    r = Rae(); r.click(200, 585); r.key('c', ('ctrl',)); r.move(*EMPTY, 4); r.key('v', ('ctrl',)); r.wait(40); run(r, 'pegar')
    n = sum(i['title'] == 'Adjuntos' for i in state()['board']['ideas']); return n == 2, f'{n} «Adjuntos»'

@test('Agrupar en zona (barra de selección)')
def _():
    r = Rae(); r.drag(150, 190, 620, 450, steps=12, mods=('shift',)); r.wait(6); r.shot(); r.click(823, BAR_Y); r.wait(40); run(r, 'zona')
    n = len(state()['board']['groups']); return n == 2, f'{n} zonas'

@test('Auto-organizar zona')
def _():
    r = Rae(); r.drag(150, 190, 620, 450, steps=12, mods=('shift',)); r.wait(6); r.click(823, BAR_Y); r.wait(10); r.shot()
    r.click(808, BAR_Y); r.wait(40); run(r, 'autoorg')
    s = state(); g = s['board']['groups'][-1]; ins = [i for i in s['board']['ideas'] if i['title'] in ('Local primero', 'Proyecto: tablero de ideas')]
    xs = sorted(round(i['x'] - g['x']) for i in ins); return len(g) and xs[0] == 20, f'x relativas={xs}'

@test('Filtro por #etiqueta (menú #)')
def _():
    r = Rae(); r.click(*TAG); r.wait(6); r.shot(); r.click(1135, 111); r.wait(20); run(r, 'tag')
    return None, 'ver captura'

@test('[[Enlace]] crea la idea y el hilo')
def _():
    r = Rae(); r.click(780, 345); r.key('enter'); r.key('enter')
    r.type(' ver [[Paleta nueva]]'); r.key('esc'); r.wait(40); run(r, 'wiki')
    s = state(); n = by(s, 'Paleta nueva'); t = by(s, 'Temas visuales')
    ok = bool(n and any(l['from'] == t['id'] and l['to'] == n['id'] for l in s['board']['links'])); return ok, f'idea={bool(n)} hilo={ok}'

@test('Modo enfoque (F y botón)')
def _():
    r = Rae(); r.click(200, 585); r.key('f'); r.wait(20); r.shot(); r.key('f'); r.click(*FOCUS); r.wait(20); run(r, 'foco')
    return None, 'ver capturas'

@test('Tipos de tarjeta (menú ▾), con código')
def _():
    r = Rae()
    for y in (147, 117, 207, 237):
        r.click(*KINDS); r.wait(4); r.click(1070, y); r.key('esc'); r.key('esc')
    r.wait(40); run(r, 'tipos')
    got = [i['kind'] + ('+tareas' if '- [ ]' in i['body'] else '') for i in state()['board']['ideas'][6:]]
    ok = 'titulo' in got and 'mini' in got and 'codigo' in got and any(g.endswith('+tareas') for g in got); return ok, ', '.join(got)

@test('Cambiar el ancho (asa)')
def _():
    r = Rae(); r.click(200, 585); hx, hy = 340, 594; r.move(hx, hy, 4); r.drag(hx, hy, hx + 140, hy, steps=10); r.wait(40); run(r, 'ancho')
    w = by(state(), 'Adjuntos')['w']; return bool(w and w > 300), f'w={w}'

@test('Mover tarjeta (arrastrar)')
def _():
    r = Rae(); r.drag(760, 600, 860, 660, steps=10); r.wait(40); run(r, 'mover')
    i = by(state(), 'Conexiones'); return i['x'] > 400, f"x={i['x']}"

@test('Borrar (Supr) y deshacer')
def _():
    r = Rae(); r.click(200, 585); r.key('delete'); r.wait(40); run(r, 'borrar')
    a = len(state()['board']['ideas'])
    r = Rae(); r.click(200, 585); r.key('delete'); r.wait(30); r.key('z', ('ctrl',)); r.wait(40); run(r, 'borrar2')
    b = len(state()['board']['ideas']); return a == 5 and b == 6, f'tras borrar {a}, tras deshacer {b}'

@test('Paleta: buscar e ir a la idea (clic en el buscador)')
def _():
    r = Rae(); r.click(*OMNI); r.wait(4); r.type('xx'); r.key('backspace'); r.key('backspace'); r.type('tema'); r.wait(10); r.shot(); r.key('enter'); r.wait(30); run(r, 'buscar')
    return None, 'ver capturas'

@test('Paleta: comando «Crear Nota» (Ctrl+K) y Ctrl+P')
def _():
    r = Rae(); r.key('k', ('ctrl',)); r.type('crear nota'); r.key('enter'); r.key('esc'); r.wait(10)
    r.key('p', ('ctrl',)); r.type('crear nota'); r.key('enter'); r.key('esc'); r.wait(40); run(r, 'paleta')
    n = len(state()['board']['ideas']); return n == 8, f'{n} ideas'

@test('Cambiar de tema (menú de temas)')
def _():
    r = Rae(); r.click(*THEME); r.wait(6); r.click(1107, 261); r.wait(40); run(r, 'tema')
    t = state()['board']['theme']; return t == 'nordico', t

@test('Nuevo tablero y cambiar entre tableros')
def _():
    r = Rae(); r.click(*BOARDS); r.wait(4); r.click(180, 205); r.wait(4); r.key('a', ('ctrl',)); r.type('Segundo'); r.key('enter'); r.key('esc'); r.wait(40); run(r, 'tableros')
    s = state(); ok1 = s['boards'] == 2 and len(s['board']['ideas']) == 0
    r = Rae(); r.click(*BOARDS); r.wait(4); r.click(250, 171); r.wait(40); run(r, 'tableros2', keep=True)
    s2 = state(); return ok1 and len(s2['board']['ideas']) == 6, f"tableros={'|'.join(s['all'])} vuelta={s2['board']['name']}"

@test('Enlazar idea con tablero, seguirlo y volver (←)')
def _():
    r = Rae(); r.click(470, 360); r.wait(4); r.click(559, 420); r.wait(4); r.shot(); r.click(680, 517); r.wait(30); run(r, 'enlace')
    s = state(); linked = by(s, 'Proyecto: tablero de ideas')['board']
    r = Rae(); r.click(505, 423); r.wait(30); r.shot(); r.click(120, 36); r.wait(30); run(r, 'enlace2', keep=True)
    back = state()['board']['name']
    return bool(linked) and back == 'Principal', f'enlace={bool(linked)} vuelta={back}'

@test('Persistencia (recargar la app)')
def _():
    r = Rae(); r.click(200, 585); r.key('enter'); r.key('a', ('ctrl',)); r.type('Archivos guardados'); r.key('esc'); r.wait(40); run(r, 'persist')
    r = Rae(); r.wait(10); run(r, 'persist2', keep=True)
    return by(state(), 'Archivos guardados') is not None, 'reabierta'

@test('Insignia (tecla B)')
def _():
    r = Rae(); r.click(200, 585); r.key('b'); r.key('b'); r.wait(40); run(r, 'insignia')
    b = by(state(), 'Adjuntos').get('badge'); return b == 2, f'insignia={b}'

@test('Dibujo libre (P) y goma')
def _():
    r = Rae(); r.key('p'); r.drag(600, 680, 900, 760, steps=10); r.drag(600, 760, 900, 680, steps=10); r.wait(10); r.shot(); r.key('esc'); r.wait(40); run(r, 'dibujo')
    n = len(state()['board'].get('strokes', [])); return n == 2, f'{n} trazos'

@test('Modo Zen (F10, espacio, Esc)')
def _():
    r = Rae(); r.key('f10'); r.wait(10); r.key('space'); r.wait(20); r.shot(); r.key('esc'); r.wait(20); run(r, 'zen')
    return None, 'ver capturas'

@test('Exportar PNG, Markdown y JSON Canvas (menú «más»)')
def _():
    r = Rae()
    for y in (235, 265, 295):
        r.click(*MORE); r.wait(4); r.click(MENU_X, y); r.wait(10)
    r.wait(30); run(r, 'exportar')
    got = [os.path.basename(p) for p in glob.glob(f'{V}/export-*') + glob.glob(f'{V}/*.canvas')]
    return len(got) == 3, ', '.join(sorted(got)) or 'nada'

@test('Vaciar tablero (menú «más», dos clics)')
def _():
    r = Rae(); r.click(*MORE); r.wait(4); r.click(MENU_X, 389); r.wait(4); r.click(MENU_X, 389); r.wait(40); run(r, 'vaciar')
    n = len(state()['board']['ideas']); return n == 0, f'{n} ideas'

@test('+1000 ideas (menú «más»)')
def _():
    r = Rae(); r.click(*MORE); r.wait(4); r.click(MENU_X, 359); r.wait(60); run(r, 'stress')
    n = len(state()['board']['ideas']); return n == 1006, f'{n} ideas'

@test('Zoom (rueda y botones)')
def _():
    r = Rae(); r.move(*EMPTY)
    for k in range(3): r.e(8, 0, 1); r.wait(2)
    r.click(1277, 828); r.click(1187, 828); r.click(1322, 828); r.wait(10); run(r, 'zoom')
    return None, 'ver captura'

only = sys.argv[1] if len(sys.argv) > 1 else ''
res = []
for name, f in tests:
    if only.lower() not in name.lower(): continue
    try: ok, info = f()
    except Exception as e: ok, info = False, f'ERROR: {e}'
    res.append(dict(name=name, ok=ok, info=info))
    print(('·' if ok is None else '✔' if ok else '✘'), name, '—', info, flush=True)
bad = sum(r['ok'] is False for r in res)
print(f"\n{sum(r['ok'] is True for r in res)} bien · {bad} mal · {sum(r['ok'] is None for r in res)} a ojo")
sys.exit(1 if bad else 0)
