"""Exercise the actual Mill window with XTest on a private Xvfb server."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

from test_yard_desktop import drop


def run(options, folder):
    from Xlib import display, X, XK
    from Xlib.error import BadWindow
    from Xlib.ext.xtest import fake_input
    from PIL import Image, ImageChops, ImageStat
    server = display.Display()
    root = server.screen().root
    folder.mkdir(parents=True, exist_ok=True)
    if options.exe:
        # Keep the user's plans and the program under test separate.
        directory = Path(tempfile.mkdtemp(prefix='Mill plans ', dir=folder))
        command = [shutil.copy2(options.exe, directory)]
        if options.wine:
            command.insert(0, options.wine)
    else:
        command = ['make', 'mill']
    if options.gl:
        command.append('--gl' if options.exe else 'ARGS=--gl')
    process = subprocess.Popen(command, env={**os.environ, 'SDL_AUDIODRIVER': 'dummy'})

    def key(name):
        code = server.keysym_to_keycode(XK.string_to_keysym(name))
        fake_input(server, X.KeyPress, code)
        fake_input(server, X.KeyRelease, code)
        server.sync()

    def move(x, y):
        fake_input(server, X.MotionNotify, x=geometry.x+x, y=geometry.y+y)
        server.sync()

    def click(x, y, button=1):
        move(x, y)
        fake_input(server, X.ButtonPress, button)
        fake_input(server, X.ButtonRelease, button)
        server.sync()

    def snap(name, expect=None):
        # Wait for the requested transition. A slow first shader compilation
        # or the reset immediately before a replay can leave the previous
        # image visible longer than a fixed delay.
        end = time.monotonic()+4
        time.sleep(.2)
        while True:
            assert process.poll() is None
            data = window.get_image(0, 0, 1280, 720, X.ZPixmap, 0xffffffff)
            photo = Image.frombytes('RGB', (1280, 720), data.data, 'raw', 'BGRX')
            if expect is None or expect(photo):
                photo.save(folder / f'{name}.png')
                return photo
            if time.monotonic()>end:
                photo.save(folder / f'{name}.png')
                raise AssertionError(f'timed out waiting for {name}')
            time.sleep(.04)

    def delta(a, b):
        diff = ImageChops.difference(a, b).crop((350, 95, 955, 625))
        return sum(ImageStat.Stat(diff).mean)/3

    try:
        end = time.monotonic()+40
        window = None
        while not window and time.monotonic() < end and process.poll() is None:
            for child in root.query_tree().children:
                try:
                    title = child.get_wm_name()
                except BadWindow:
                    # Wine can retire a helper between query_tree and the
                    # property read. A lost game window still fails below.
                    continue
                if str(title).startswith('Voxics'):
                    window = child
                    break
            time.sleep(.04)
        assert window is not None
        geometry = window.get_geometry()
        assert (geometry.width, geometry.height) == (1280, 720)
        window.set_input_focus(X.RevertToParent, X.CurrentTime)
        server.sync()
        move(45, 420)
        time.sleep(.45)
        # A GL context can take longer to start than the window manager.
        base = snap('start', lambda image: ImageStat.Stat(image).mean[0] > 30)
        key('F1')
        snap('help', lambda image: delta(base, image) > 9)
        key('F1')
        move(610, 250)
        fake_input(server, X.ButtonPress, 1)
        for i in range(9):
            move(610+i*14, 250+i*7)
        fake_input(server, X.ButtonRelease, 1)
        move(35, 350)
        snap('orbit', lambda image: delta(base, image) > 10)
        key('f')
        snap('home', lambda image: delta(base, image) < .1)
        click(580, 680)
        key('3')
        move(640, 335)
        snap('pick')
        click(640, 335)
        move(35, 350)
        cut = snap('cut', lambda image: delta(base, image) > 1)
        assert delta(cut, snap('paused')) == 0
        key('period')
        snap('stepped', lambda image: delta(cut, image) > .03)
        key('space')
        time.sleep(.68)
        key('space')
        snap('interior', lambda image: delta(cut, image) > .5)
        if options.exe:
            sentinel = directory / 'Mill-1.mill'
            sentinel.write_text('Keep this file')
            key('k')
            saved = directory / 'Mill-2.mill'
            end = time.monotonic()+5
            while time.monotonic() < end and not saved.exists():
                time.sleep(.05)
            assert sentinel.read_text() == 'Keep this file'
            assert saved.read_text().startswith('VOXICS-MILL 1\n0 ')
            print('PASS exclusive save')
        key('t')
        snap('playback', lambda image: delta(base, image) > 1)
        key('r')
        snap('reset', lambda image: delta(base, image) < .1)
        if options.exe and not options.wine:
            drop(server, window, saved)
            snap('import', lambda image: delta(base, image) > 1)
            key('r')
            snap('before-invalid', lambda image: delta(base, image) < .1)
            bad = folder / 'bad.mill'
            bad.write_text('VOXICS-MILL 1\n0 1\n')
            drop(server, window, bad)
            assert delta(base, snap('invalid')) < .1
        key('Escape')
        assert process.wait(timeout=12) == 0
        print('PASS Mill window, controls, orbit, pick, cut, single step, replay and reset')
    finally:
        if process.poll() is None:
            key('Escape')
            try:
                process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                process.terminate()
                process.wait(timeout=10)
        server.close()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path)
    parser.add_argument('--exe')
    parser.add_argument('--wine')
    parser.add_argument('--gl', action='store_true')
    args = parser.parse_args()
    if os.environ.get('VOXICS_PRIVATE_DISPLAY') != 'created':
        subprocess.run(['xvfb-run', '-a', '-s', '-screen 0 1600x1000x24 -nolisten tcp',
                        sys.executable, *sys.argv],
                       env={**os.environ, 'VOXICS_PRIVATE_DISPLAY': 'created'}, check=True)
    else:
        with tempfile.TemporaryDirectory() as tmp:
            run(args, args.out or Path(tmp))
