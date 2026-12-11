# Capturas de estados: python3 shots.py <prefijo> <tema>
import os, subprocess, sys, shutil
from rae import Rae
B = os.path.dirname(os.path.abspath(__file__)); EXE = os.path.normpath(f'{B}/../../build/corcho-c')
pre, th = sys.argv[1], sys.argv[2]
def run(r, name):
    D = f'{B}/design/d'; shutil.rmtree(D, ignore_errors=True)
    r.shot(); last = r.save(f'{B}/s.rae')
    env = dict(os.environ, WAYLAND_DISPLAY='wl-bench', XDG_DATA_HOME=D, XDG_CONFIG_HOME=D + '/c', CORCHO_NO_EXTERNAL='1', CORCHO_THEME=th,
               CORCHO_REPLAY=f'{B}/s.rae', CORCHO_SHOTS=f'{B}/design/{pre}-{name}', CORCHO_SHOT=f'{B}/design/{pre}-{name}-fin.png', CORCHO_SHOT_FRAME=str(last + 20))
    env.pop('DISPLAY', None)
    subprocess.run([EXE], env=env, stderr=subprocess.DEVNULL, stdout=subprocess.DEVNULL, timeout=60)
exec(open(f'{B}/scenes.py').read())
