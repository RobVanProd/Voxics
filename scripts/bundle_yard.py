"""Inline the local game, Wasm engine and shaders in a portable HTML file."""
import pathlib
import re
import sys
from yard_blue import sample

SOURCE = pathlib.Path(__file__).resolve().parents[1] / 'apps' / 'collapse' / 'web'


def read(name):
    return (SOURCE / name).read_text(encoding='utf-8')


def script(text):
    return re.sub('</script', r'<\\/script', text, flags=re.IGNORECASE)


def bundle(module, output):
    worker = module.read_text(encoding='utf-8') + '\n' + read('worker.js')
    source = read('index.html')
    for name, data in [('STYLE', read('style.css')), ('BLUE', script(sample())),
                       ('RENDER', script(read('render.js'))),
                       ('GAME', script(read('game.js'))), ('WORKER', script(worker))]:
        token = '@@' + name + '@@'
        if source.count(token) != 1:
            raise ValueError(f'Expected one {token} in game template')
        source = source.replace(token, data)
    output.write_text(source, encoding='utf-8')
    print(f'Open {output} in a browser ({output.stat().st_size:,} bytes, offline)')


if __name__ == '__main__':
    bundle(*(pathlib.Path(arg) for arg in sys.argv[1:]))
