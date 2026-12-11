"""Genera src/assets_data.h con las fuentes y el icono dentro del ejecutable
(así funciona sin instalar nada y sin depender de rutas)."""
import os, sys
here = os.path.dirname(os.path.abspath(__file__))
assets = os.path.join(here, '..', 'assets')
files = sorted(f for f in os.listdir(assets) if f.endswith(('.ttf', '.png')))
with open(os.path.join(here, '..', 'src', 'assets_data.h'), 'w') as out:
    out.write('// Generado por tools/embed.py: no editar a mano.\n#pragma once\n\n')
    for f in files:
        name = 'asset_' + f.replace('-', '_').replace('.', '_')
        data = open(os.path.join(assets, f), 'rb').read()
        out.write(f'static const unsigned char {name}[{len(data)}] = {{\n')
        for i in range(0, len(data), 20):
            out.write('  ' + ','.join(str(b) for b in data[i:i + 20]) + ',\n')
        out.write('};\n\n')
print('assets:', ', '.join(files))
