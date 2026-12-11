# Genera listas de eventos para CORCHO_REPLAY (formato de texto de raylib: "e frame tipo p0 p1 p2")
KEY = dict(left=263, right=262, up=265, down=264, end=269, home=268, ctrl=341, shift=340, enter=257, esc=256, delete=261,
           backspace=259, tab=258, f=70, p=80, k=75, b=66, e=69, f10=299, space=32, d=68, c=67, v=86, a=65, z=90, y=89, x=88)
class Rae:
    def __init__(s, start=60): s.f = start; s.ev = []
    def e(s, t, a=0, b=0): s.ev.append((s.f, t, a, b))
    def wait(s, n=3): s.f += n
    def move(s, x, y, n=2): s.e(7, int(x), int(y)); s.wait(n)
    def down(s): s.e(6, 0); s.wait(2)
    def up(s): s.e(5, 0); s.wait(2)
    def click(s, x, y, after=4): s.move(x, y); s.down(); s.up(); s.wait(after)
    def dbl(s, x, y): s.move(x, y); s.down(); s.up(); s.wait(1); s.down(); s.up(); s.wait(4)
    def drag(s, x0, y0, x1, y1, steps=8, mods=()):
        for m in mods: s.e(2, KEY[m])
        s.move(x0, y0); s.down()
        for k in range(1, steps + 1): s.move(x0 + (x1 - x0) * k / steps, y0 + (y1 - y0) * k / steps, 1)
        s.wait(2); s.up()
        for m in mods: s.e(1, KEY[m])
        s.wait(3)
    def key(s, k, mods=()):
        for m in mods: s.e(2, KEY[m])
        s.wait(1); s.e(2, KEY[k]); s.wait(2); s.e(1, KEY[k]); s.wait(1)
        for m in mods: s.e(1, KEY[m])
        s.wait(3)
    def type(s, text):
        for ch in text: s.e(99, ord(ch)); s.wait(1)
        s.wait(2)
    def shot(s): s.wait(3); s.e(98); s.wait(2)
    def save(s, path):
        with open(path, 'w') as o:
            o.write(f'# corcho\nc {len(s.ev)}\n')
            for f, t, a, b in s.ev: o.write(f'e {f} {t} {a} {b} 0\n')
        return s.f
