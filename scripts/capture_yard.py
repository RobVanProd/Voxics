"""Record the real Yard game into a 60 Hz MP4 with contact-driven audio.

Requires Linux, Python 3, ffmpeg with libx264, ffprobe and make
build/collapse_bench. The optional four-edit reel uses drawtext and
fontconfig. This is an offline recording, never a frame-rate test.
"""
import argparse
import csv
import json
import os
from pathlib import Path
import subprocess
import tempfile

from yard_blue import sample

ROOT = Path(__file__).resolve().parents[1]
RATE = 60
SHOTS = [
    ('pier', 600, 60, 'Pier', 'Four floors', ['--orbit']),
    ('bay', 288, 48, 'Upper bay', 'Local damage', ['--left']),
    ('trim', 150, 36, 'Roof trim', 'Standing control', []),
    ('corner', 540, 48, 'Corner', 'Blue cladding', ['--orbit', '--left']),
]


def title(i, name, subtitle):
    # Captions describe the chosen edit. The scene, selection highlight
    # and every falling mesh come from the game itself.
    def text(x, y, s, size, color, font='Sans Bold'):
        return (f"drawtext=font='{font}':fontsize={size}:fontcolor={color}:"
                f"text='{s}':x={x}:y={y}")
    return [
        'drawbox=x=48:y=48:w=359:h=116:color=0x0e1a22@0.94:t=fill',
        'drawbox=x=48:y=48:w=5:h=116:color=0xffb636:t=fill',
        text(73, 69, 'VOXICS   /   YARD 04', 17, '0xffb636', 'Monospace Bold'),
        text(72, 97, name, 29, '0xf7f8f4'),
        text(74, 137, subtitle, 15, '0xbdd1d7'),
        'drawbox=x=338:y=82:w=45:h=45:color=0xffb636:t=fill',
        text(352, 93, str(i), 27, '0x101c22', 'Monospace Bold')
    ]


def inspect(path, count):
    details = json.loads(subprocess.check_output(
        ['ffprobe', '-v', 'error', '-show_streams', '-of', 'json', path]))
    v = next(s for s in details['streams'] if s['codec_type'] == 'video')
    assert (int(v['nb_frames']), v['r_frame_rate']) == (count, '60/1')


def shot(folder, binary, width, crf, index, spec, pcm, skin=None, plan=None):
    name, frames, edit, caption, subtitle, motion = spec
    print(f'Recording {name}, {frames} ticks at {width} × {width*9//16}', flush=True)
    dest = folder / f'{name}.mp4'
    audio = folder / f'{name}.f32'
    data = folder / f'{name}.csv'
    flags = ['--skin', str(skin)] if skin else []
    # Use an anonymous pipe to avoid storing uncompressed frames on disk.
    read, write = os.pipe()
    height = width*9//16
    action = ['--plan', plan] if plan else ['--scenario', name, '--edit-at', str(edit)]
    game = [binary, '--bench', *action, '--frames', str(frames),
            '--width', str(width), '--height', str(height),
            '--no-hud', '--raw', f'/dev/fd/{write}', '--audio', audio, '--csv', data,
            *motion, *flags]
    vf = ['scale=1920:1080:flags=lanczos:out_color_matrix=bt709', 'format=yuv420p']
    if index:
        game += ['--mark']
        vf += title(index, caption, subtitle)
    encode = ['ffmpeg', '-nostdin', '-v', 'error', '-y', '-filter_threads', '2',
              '-f', 'rawvideo', '-pixel_format', 'bgra', '-video_size', f'{width}x{height}',
              '-framerate', '60', '-i', 'pipe:0', '-vf', ','.join(vf),
              '-c:v', 'libx264', '-threads', '3', '-preset', 'fast', '-crf', str(crf),
              '-color_primaries', 'bt709', '-color_trc', 'bt709', '-colorspace', 'bt709', dest]
    with os.fdopen(read, 'rb') as pipe, os.fdopen(write, 'wb') as out:
        with subprocess.Popen(game, pass_fds=(write,), stdout=None if plan else subprocess.DEVNULL) as child:
            out.close()
            try:
                subprocess.run(encode, stdin=pipe, check=True)
            finally:
                pipe.close()
            if child.wait() != 0:
                raise RuntimeError(f'{name} capture failed')
    inspect(dest, frames)
    with data.open() as f:
        results = list(csv.DictReader(f))
    assert len(results) == frames and int(results[-1]['tick']) == frames
    state = results[-1]
    print(f"{state['sleeping']} of {state['loose']} pieces asleep, "
          f"{float(state['drop']):.1%} drop, {float(state['contained']):.1%} in zone")
    sound = audio.read_bytes()
    assert len(sound) == frames * 800 * 4
    pcm.write(sound)
    return dest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--exe', type=Path, default=ROOT / 'build/collapse_bench')
    parser.add_argument('--width', choices=(1920, 2560, 3840), type=int, default=2560,
                        help='Render width before downsampling to 1920')
    parser.add_argument('--crf', type=int, default=16)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--reel', action='store_true', help='Capture all four edits with captions')
    mode.add_argument('--scenario', default='pier', choices=[s[0] for s in SHOTS])
    mode.add_argument('--plan', type=Path, help='Replay a .yard file with the orbiting camera')
    parser.add_argument('--frames', type=int, help='Frames for a plan, default 600')
    parser.add_argument('--left', action='store_true', help='Film a plan from the other side')
    parser.add_argument('--skin', type=Path, help='Use these meshes in a single shot')
    args = parser.parse_args()
    if args.output.exists():
        parser.error('Choose a new output path')
    if args.reel and args.skin:
        parser.error('The reel uses the built-in example for the final shot')
    if args.frames is not None and (not args.plan or not 1 <= args.frames <= 60000):
        parser.error('Choose 1 to 60000 frames for a .yard plan')
    if args.left and not args.plan:
        parser.error('Use --left with --plan')
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.output.parent) as tmp:
        folder = Path(tmp).resolve()
        blue = folder / 'Yard-Blue.obj'
        blue.write_text(sample(), encoding='ascii')
        total = 0
        video = []
        with (folder / 'all.f32').open('wb') as pcm:
            motion = ['--orbit', '--left'] if args.left else ['--orbit']
            shots = [('plan', args.frames or 600, 0, '', '', motion)] if args.plan else SHOTS
            for i, spec in enumerate(shots, 1):
                if not args.reel and not args.plan and spec[0] != args.scenario:
                    continue
                skin = (blue if spec[0] == 'corner' else None) if args.reel else args.skin
                path = shot(folder, args.exe, args.width, args.crf, i if args.reel else 0,
                            spec, pcm, skin, args.plan)
                video.append(f"file '{path.name}'\n")
                total += spec[1]
        (folder / 'reel.txt').write_text(''.join(video), encoding='ascii')
        target = folder / 'out.mp4'
        subprocess.run(['ffmpeg', '-nostdin', '-v', 'error', '-f', 'concat', '-i', folder / 'reel.txt',
                        '-f', 'f32le', '-ar', '48000', '-ac', '1', '-i', folder / 'all.f32',
                        '-c:v', 'copy', '-c:a', 'aac', '-b:a', '160k', '-movflags', '+faststart',
                        '-metadata', 'title=Voxics  /  Yard 04', target], check=True)
        inspect(target, total)
        target.rename(args.output)
        print(f'{args.output}  {total} frames  {total/RATE:.2f} seconds')


if __name__ == '__main__':
    main()
