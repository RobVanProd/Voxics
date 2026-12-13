"""Play the self-contained game in a fresh browser. Requires Playwright.

The ordinary run supplies the unmodified contents of Voxics.html. Use
--renderer gpu for a reduced WebGL smoke test on a software GL driver.
No web server or external resource may be required.
"""
import argparse
import csv
import json
import math
from pathlib import Path
import statistics
import struct
import tempfile


def glb(path, animated, count):
    data = path.read_bytes()
    magic, version, size, length, kind = struct.unpack_from('<4sIII4s', data)
    assert (magic, version, size, kind) == (b'glTF', 2, len(data), b'JSON')
    asset = json.loads(data[20:20+length])
    assert asset['asset']['extras']['tickRate'] == 60
    assert len(asset['scenes'][0]['nodes']) == count
    assert bool(asset.get('animations')) == animated
    if animated:
        anim = asset['animations'][0]
        assert any(x['interpolation'] == 'STEP' for x in anim['samplers'])
        assert any(x['target']['path'] == 'rotation' for x in anim['channels'])
    print(f'{path.name}  {count} pieces  {len(data):,} bytes')
    return asset


def vertices(asset, piece):
    node = next(n for n in asset['nodes'] if n['extras'].get('piece') == piece)
    primitives = asset['meshes'][node['mesh']]['primitives']
    return sum(asset['accessors'][p['attributes']['POSITION']]['count'] for p in primitives)


def measure(page, folder, repeat):
    """Observe canvas updates in a real-time run with no screenshot calls."""
    page.evaluate("""() => {
      const el=document.querySelector('#game'), view=document.querySelector('#view');
      window.log=[];
      window.observer=new MutationObserver(() => {
        const d=el.dataset;
        log.push({clock_ms:performance.now(),frame:+d.frames,tick:+d.tick,loose:+d.loose,
                  sleeping:+d.sleep,active:+d.active,width:view.width,height:view.height,
                  physics_ms:+d.physics,software_draw_ms:+d.render || 0});
      });
      observer.observe(el, {attributes:true,attributeFilter:['data-frames']});
    }""")
    for k in range(repeat):
        page.evaluate('log.length=0')
        page.keyboard.press('1')
        page.wait_for_function('log.length>10 && log.at(-1).tick>=467 && !log.at(-1).active', timeout=45000)
        rows = page.evaluate('log')
        with (folder / f'web-{k+1}.csv').open('w', newline='') as f:
            writer = csv.DictWriter(f, fieldnames=rows[0].keys())
            writer.writeheader()
            writer.writerows(rows)
        moving = [row for row in rows if row['loose'] > row['sleeping']]
        intervals = sorted(b['clock_ms']-a['clock_ms'] for a, b in zip(moving, moving[1:]))
        assert moving and all(t > 0 for t in intervals)
        quantiles = [intervals[math.ceil(len(intervals)*p)-1] for p in (.50, .95, .99, 1.)]
        print(f"{len(moving)} moving views, {1000/statistics.mean(intervals):.2f} updates/s, "
              f"interval p50/95/99/max {'/'.join(f'{x:.2f}' for x in quantiles)} ms")
        assert rows[-1]['loose'] == rows[-1]['sleeping'] == 172
        assert page.locator('#status').inner_text() == 'Target met'
        page.wait_for_timeout(250)
    page.evaluate('observer.disconnect()')


def play(page, source, args, folder):
    problems = []
    external = []
    page.on('pageerror', lambda error: problems.append(str(error)))
    page.on('console', lambda msg: problems.append(msg.text) if msg.type == 'error' else None)
    page.on('request', lambda request: external.append(request.url)
            if request.url.startswith(('http:', 'https:')) else None)
    if args.renderer != 'auto':
        query = 'new URLSearchParams(location.search)'
        assert source.count(query) == 1
        source = source.replace(query, f'new URLSearchParams("render={args.renderer}")')
    page.set_content(source)
    page.locator('#loading').wait_for(state='hidden', timeout=30000)
    game = page.locator('#game')
    key = page.keyboard.press

    def click(name):
        page.locator(f'[data-key="{name}"]').click()

    def state():
        return game.evaluate('e=>({...e.dataset})')

    def until(condition):
        page.wait_for_function('() => { const d=document.querySelector("#game").dataset; return ' +
                               condition + '; }', timeout=25000)

    def download(name, dest):
        key('g')
        assert page.locator('#export').is_visible()
        with page.expect_download() as event:
            click(name)
        path = folder / dest
        event.value.save_as(path)
        return path

    def snap(label):
        if args.shots:
            page.screenshot(path=folder / f'{label}.png', timeout=20000)

    mode = state()['renderer']
    print(f'Browser {page.context.browser.version}, renderer {mode}', flush=True)
    if args.renderer != 'auto':
        assert mode == ('webgl2' if args.renderer == 'gpu' else 'cpu')
    assert state()['tick'] == '0' and state()['loose'] == '0'
    def change_art(obj):
        key('g')
        assert page.locator('#export').is_visible()
        with page.expect_file_chooser() as chooser:
            click('load')
        chooser.value.set_files({'name': 'mesh.obj', 'mimeType': 'text/plain', 'buffer': obj})

    def open_plan(data):
        key('g')
        with page.expect_file_chooser() as chooser:
            click('open-plan')
        chooser.value.set_files({'name': 'Test.yard', 'mimeType': 'text/plain', 'buffer': data})

    marker = b'o Y04_45_Detail\nv -2 6 7 1 0 0\nv 2 6 7 1 0 0\nv -2 10 7 1 0 0\nf 1 2 3\n'
    change_art(marker)
    until('+d.custom===1')
    page.mouse.move(480, 374)
    until('+d.selected===45')
    snap('triangle')
    painted = download('mesh', 'custom.glb')
    glb(painted, False, 124)
    change_art(marker + b'f 2 3 42\n')
    page.wait_for_function('document.getElementById("art-info").textContent.includes("out of range")')
    assert state()['custom'] == '1'
    key('Escape')
    assert download('mesh', 'after-error.glb').read_bytes() == painted.read_bytes()
    key('g')
    click('original')
    until('+d.custom===0')
    assert state()['tick'] == '0'
    if args.runs:
        measure(page, folder, args.runs)
        key('r')
        until('+d.tick===0 && !+d.loose')
    snap('intact')
    intact = download('mesh', 'intact.glb')
    glb(intact, False, 124)
    assert intact.read_bytes() != painted.read_bytes()
    page.mouse.move(643, 541)
    until('+d.selected===45')
    assert 'Pier joint' in page.locator('#hover').inner_text()
    key('Space')
    page.mouse.click(643, 541)
    until('+d.tick===1 && +d.loose===2 && +d.paused')
    key('.')
    until('+d.tick===2')
    plan = download('plan', 'click.yard').read_bytes()
    assert plan.startswith(b'VOXICS-Y04 1\n') and plan.endswith(b'\n0 45\n')
    open_plan(plan + b'0 7\n')
    page.wait_for_function('document.getElementById("plan-info").textContent.includes("must increase")')
    assert state()['tick'] == '2' and state()['paused'] == '1'
    key('Escape')
    key('g')
    snap('models')
    click('blue')
    until('+d.custom===34 && +d.tick===2 && +d.paused')
    page.wait_for_timeout(250)
    snap('blue')
    frame = int(state()['frames'])
    click('z')
    until(f'+d.frames>{frame} && +d.tick===2 && +d.paused')
    snap('roof')
    key('f')
    key('g')
    click('original')
    until('+d.custom===0 && +d.tick===2 && +d.paused')
    click('x')
    assert page.locator('#loads').get_attribute('aria-pressed') == 'true'
    assert page.locator('#overlay-load').is_visible()
    click('s')
    assert page.locator('#speed').get_attribute('aria-pressed') == 'true'
    click('m')
    assert page.locator('#sound').get_attribute('aria-label') == 'Enable sound'
    key('h')
    assert not page.locator('#hud').is_visible()
    click('h')
    click('?')
    assert mode.lower()[:3] == page.locator('#details').inner_text().lower()[:3]
    key('Escape')
    for k in ['x', 's', 'm']:
        key(k)
    assert state()['tick'] == '2'
    snap('joint')
    if args.renderer != 'gpu' or args.full:
        page.mouse.move(30, 400)
        key('Space')
        until('+d.tick>=92')
        key('Space')
        until('+d.paused && +d.impacts>0')
        snap('debris')
        page.wait_for_timeout(250)
        frozen = int(state()['tick'])
        key('.')
        until(f'+d.tick==={frozen+1}')
        click('t')
        until('+d.tick>0 && +d.tick<80 && !+d.paused')
        until('+d.tick>=467 && +d.sleep===172 && !+d.active')
        d = state()
        assert int(d['impacts']) == 173 and float(d['drop']) > .80 and float(d['zone']) > .83
        assert page.locator('#status').inner_text() == 'Target met'
        snap('settled')
        original = glb(download('animation', 'cut.glb'), True, 220)
        glb(download('mesh', 'pile.glb'), False, 172)
        key('g')
        click('blue')
        until('+d.custom===34 && +d.sleep===172')
        custom = glb(download('animation', 'custom-cut.glb'), True, 220)
        assert (folder / 'custom-cut.glb').read_bytes() != (folder / 'cut.glb').read_bytes()
        # The sample contains only the intact deck artwork. Both sides
        # of all four fractured roof panels must inherit their paint.
        for piece in (202, 203, 211, 212, 238, 239, 247, 248):
            assert vertices(custom, piece) > vertices(original, piece)
        click('z')
        page.wait_for_timeout(250)
        snap('painted-pile')
        key('f')
        click('3')
        until('+d.tick>0 && +d.tick<100 && +d.loose===0')
        click('2')
        until('+d.loose===6 && +d.sleep===6 && +d.custom===34')
        assert float(state()['drop']) < .05
        snap('partial')
        # The first trim is now gone when the second tries to cut it.
        # The later valid input must still reach the upper bay.
        test = b'VOXICS-Y04 1\n0 251\n1 251\n35 153\n'
        open_plan(test)
        until('+d.missed===1 && +d.tick>=36 && +d.loose>0 && +d.custom===34')
        with page.expect_download() as event:
            key('k')
        saved = folder / 'saved.yard'
        event.value.save_as(saved)
        assert saved.read_bytes().endswith(b'0 251\n1 251\n35 153\n')
        open_plan(plan)
        until('+d.missed===0 && +d.loose>0 && +d.tick>1 && +d.tick<120')
        assert state()['custom'] == '34'
    key('r')
    until('+d.tick===0 && !+d.loose')
    page.mouse.move(650, 300)
    page.mouse.down()
    page.mouse.move(740, 340, steps=5)
    page.mouse.up()
    page.mouse.wheel(0, 150)
    key('c')
    page.wait_for_timeout(300)
    assert state()['tick'] == '0'
    key('f')
    page.set_viewport_size({'width': 390, 'height': 844})
    page.wait_for_function('document.querySelector("#view").width < document.querySelector("#view").height')
    snap('portrait')
    assert page.locator('.side').bounding_box()['y'] < 200
    click('4')
    until('+d.tick>0 && +d.loose>0')
    click('r')
    until('+d.tick===0 && !+d.loose')
    assert not external, external
    assert not problems, problems
    print('PASS browser input, view, export, reset, offline loading')


def main():
    from playwright.sync_api import sync_playwright
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('html', type=Path, nargs='?', default=Path('build/Voxics.html'))
    parser.add_argument('--chromium', help='Path to a system Chromium executable')
    parser.add_argument('--out', type=Path, help='Keep exported files and measurements here')
    parser.add_argument('--renderer', choices=('auto', 'cpu', 'gpu'), default='auto')
    parser.add_argument('--shots', action='store_true')
    parser.add_argument('--full', action='store_true', help='Run the full tape even on emulated WebGL')
    parser.add_argument('--runs', type=int, default=0, help='Number of real-time runs to measure')
    args = parser.parse_args()
    with sync_playwright() as pw, tempfile.TemporaryDirectory() as temp:
        folder = args.out or Path(temp)
        folder.mkdir(exist_ok=True, parents=True)
        browser = pw.chromium.launch(headless=True, executable_path=args.chromium)
        try:
            page = browser.new_page(viewport={'width': 1280, 'height': 720}, accept_downloads=True)
            play(page, args.html.read_text(encoding='utf-8'), args, folder)
        finally:
            browser.close()


if __name__ == '__main__':
    main()
