"""Drive the real SDL game with XTest on a private Xvfb display.

Requires python-xlib, Pillow, Xvfb, and xauth. No input is sent to an
existing desktop. Use --wine /path/to/wine64 for the Windows build.
"""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time


def run(args, folder):
    from Xlib import display, X, XK
    from Xlib.ext.xtest import fake_input
    from PIL import Image, ImageChops, ImageStat
    d = display.Display()
    root = d.screen().root
    command = [args.wine, args.exe] if args.wine else ['make', 'play']
    process = subprocess.Popen(command, env={**os.environ, 'SDL_AUDIODRIVER': 'dummy'})

    def key(name):
        code = d.keysym_to_keycode(XK.string_to_keysym(name))
        fake_input(d, X.KeyPress, code)
        fake_input(d, X.KeyRelease, code)
        d.sync()

    def move(x, y):
        fake_input(d, X.MotionNotify, x=x + geometry.x, y=y + geometry.y)
        d.sync()

    def snap(name):
        assert process.poll() is None
        time.sleep(.18)
        width, height = geometry.width, geometry.height
        data = window.get_image(0, 0, width, height, X.ZPixmap, 0xffffffff)
        image = Image.frombytes('RGB', (width, height), data.data, 'raw', 'BGRX')
        image.save(folder / (name+'.png'))
        return image

    def change(a, b):
        crop = ImageChops.difference(a, b).crop((400, 130, 900, 560))
        return sum(ImageStat.Stat(crop).mean)/3

    try:
        end = time.monotonic() + 35
        window = None
        while not window and time.monotonic() < end and process.poll() is None:
            for child in root.query_tree().children:
                if str(child.get_wm_name()).startswith('Voxics'):
                    window = child
            time.sleep(.035)
        assert window is not None, 'no SDL game window'
        geometry = window.get_geometry()
        assert (geometry.width, geometry.height) == (1280, 720)
        window.set_input_focus(X.RevertToParent, X.CurrentTime)
        d.sync()
        move(10, 500)
        time.sleep(.5)
        base = snap('start')
        key('x')
        assert change(base, snap('load')) > 2
        key('x')
        key('2')
        time.sleep(.86)
        key('space')
        partial = snap('partial')
        assert change(partial, snap('paused')) == 0
        key('r')
        move(10, 200)
        assert change(base, snap('reset')) < .05

        move(620, 300)
        fake_input(d, X.ButtonPress, 1)
        for i in range(8):
            move(620 + i*12, 300 + i*6)
        fake_input(d, X.ButtonRelease, 1)
        d.sync()
        move(10, 200)
        assert change(base, snap('orbit')) > 15
        key('f')
        time.sleep(.16)
        move(643, 541)
        fake_input(d, X.ButtonPress, 1)
        fake_input(d, X.ButtonRelease, 1)
        d.sync()
        time.sleep(1.8)
        assert change(base, snap('collapse')) > 10
        time.sleep(6.9)
        final = snap('end')
        assert change(base, final) > 30
        key('v')
        assert change(final, snap('fixed')) > 10
        key('v')
        key('t')
        assert change(final, snap('replay')) > 20
        key('Escape')
        assert process.wait(timeout=10) == 0
        print('PASS SDL load view, pause, reset, orbit, click, framing, replay and exit')
    finally:
        if process.poll() is None:
            key('Escape')
            process.wait(timeout=10)
        d.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path)
    parser.add_argument('--wine')
    parser.add_argument('--exe', default='build/win64/Voxics.exe')
    args = parser.parse_args()
    # The outer invocation never uses the existing DISPLAY.
    if os.environ.get('VOXICS_PRIVATE_DISPLAY') != 'created':
        cmd = ['xvfb-run', '-a', '-s', '-screen 0 1600x1000x24 -nolisten tcp',
               sys.executable, *sys.argv]
        subprocess.run(cmd, env={**os.environ, 'VOXICS_PRIVATE_DISPLAY': 'created'}, check=True)
        return
    with tempfile.TemporaryDirectory() as tmp:
        folder = args.out or Path(tmp)
        folder.mkdir(parents=True, exist_ok=True)
        run(args, folder)


if __name__ == '__main__':
    main()
