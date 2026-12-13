"""Drive the real SDL game with XTest on a private Xvfb display.

Requires python-xlib, Pillow, Xvfb, and xauth. No input is sent to an
existing desktop. Use --wine /path/to/wine64 for the Windows build.
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time


def drop(d, window, path):
    """Send a file URI using Xdnd, like a file manager on the test display."""
    from Xlib import X, protocol
    root = d.screen().root
    sender = root.create_window(0, 0, 1, 1, 0, X.CopyFromParent, X.InputOutput, X.CopyFromParent)
    atom = d.intern_atom
    uri = atom('text/uri-list')
    selection = atom('XdndSelection')
    sender.set_selection_owner(selection, X.CurrentTime)

    def message(name, *data):
        window.send_event(protocol.event.ClientMessage(
            window=window, client_type=atom(name), data=(32, [sender.id, *data])))
        d.flush()

    message('XdndEnter', 5 << 24, uri, 0, 0)
    message('XdndPosition', 0, 640 << 16 | 480, X.CurrentTime, atom('XdndActionCopy'))
    end = time.monotonic() + 5
    try:
        while time.monotonic() < end:
            if not d.pending_events():
                time.sleep(.01)
                continue
            event = d.next_event()
            if event.type == X.ClientMessage and event.client_type == atom('XdndStatus'):
                assert event.data[1][1] & 1
                message('XdndDrop', 0, X.CurrentTime, 0, 0)
            if event.type == X.SelectionRequest and event.selection == selection:
                assert event.target == uri
                data = (path.resolve().as_uri() + '\r\n').encode('ascii')
                event.requestor.change_property(event.property, uri, 8, data)
                event.requestor.send_event(protocol.event.SelectionNotify(
                    time=event.time, requestor=event.requestor, selection=selection,
                    target=uri, property=event.property))
                d.flush()
            if event.type == X.ClientMessage and event.client_type == atom('XdndFinished'):
                return
        raise RuntimeError('File drop timed out')
    finally:
        sender.destroy()
        d.flush()


def run(args, folder):
    from Xlib import display, X, XK
    from Xlib.ext.xtest import fake_input
    from PIL import Image, ImageChops, ImageStat
    d = display.Display()
    root = d.screen().root
    if args.wine:
        command = [args.wine, args.exe or 'build/win64/Voxics.exe']
    else:
        command = [args.exe] if args.exe else ['make', 'play']
    if args.plans:
        # K writes alongside the game. Run an isolated copy so the test
        # cannot change, or depend on, any plans a player has saved.
        copy = Path(tempfile.mkdtemp(prefix='Plan checks ', dir=folder))
        if command[0] == 'make':
            command = ['build/voxics_collapse']
        command[-1] = shutil.copy2(command[-1], copy)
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
        if args.drop:
            drop(d, window, args.drop)
            blue = snap('blue')
            assert change(base, blue) > 2 and '34 pieces' in window.get_wm_name()
            key('z')
            assert change(blue, snap('roof')) > 20
            key('f')
            assert change(blue, snap('restored-view')) == 0
            bad = folder / 'bad art.obj'
            bad.write_text('o Y04_0\nf 1 2 3\n')
            drop(d, window, bad)
            assert change(blue, snap('unchanged')) == 0 and 'failed' in window.get_wm_name()
            key('o')
            assert change(base, snap('original')) == 0
            print('PASS SDL file drop, invalid import and restore')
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
        # Freeze the exact same particle state during the camera check.
        # The last dust can keep dissipating after the bodies are asleep.
        key('space')
        final = snap('end')
        assert change(base, final) > 30
        key('z')
        assert change(final, snap('overhead')) > 20
        key('f')
        assert change(final, snap('tracked')) == 0
        key('v')
        assert change(final, snap('fixed')) > 10
        key('v')
        if args.plans:
            def save(number):
                key('k')
                path = copy / f'Yard-04-{number}.yard'
                until = time.monotonic() + 5
                while time.monotonic() < until:
                    # A release and a second press in the same X server
                    # millisecond can be coalesced into one held key by SDL.
                    if path.exists() and path.name in window.get_wm_name():
                        return path
                    time.sleep(.025)
                raise AssertionError((path, window.get_wm_name()))

            plan = save(1)
            reserved = copy / 'Yard-04-2.yard'
            reserved.write_bytes(b'already exists')
            second = save(3)
            snap('saved')
            assert plan.read_text().endswith('\n0 45\n')
            assert plan.read_bytes() == second.read_bytes() and reserved.read_bytes() == b'already exists'
            if not args.wine:
                bad = copy / 'bad.yard'
                bad.write_text('VOXICS-Y04 1\n90 45\n0 1\n')
                drop(d, window, bad)
                assert change(final, snap('bad-plan')) == 0 and 'failed' in window.get_wm_name()
                drop(d, window, plan)
                assert change(final, snap('plan')) > 20 and 'Playing' in window.get_wm_name()
                print('PASS native plan drop and rejection')
            print('PASS saving plans without overwrite')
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
    parser.add_argument('--exe', help='Direct entry point instead of make play or the default Windows executable')
    parser.add_argument('--drop', type=Path, help='Test file drop with the generated Yard-Blue.obj')
    parser.add_argument('--plans', action='store_true', help='Test plan files using a private copy of a built executable')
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
