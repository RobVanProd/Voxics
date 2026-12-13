// Compare the exact native trace against the Wasm engine distributed with
// the browser game. No frame timing from this verification is a benchmark.
const fs = require('node:fs');
const path = require('node:path');
const cp = require('node:child_process');
const assert = require('node:assert/strict');
const [nativeFile, wasmFile] = process.argv.slice(2).map(s => path.resolve(s));
const create = require(wasmFile);
const tmp = fs.mkdtempSync(path.join(path.dirname(wasmFile), 'parity-'));

(async () => {
  const M = await create();
  M._vx_init();
  M._vx_view(1280,720,.67,.205,6.45,38,.67,0);
  assert.equal(M._vx_pick(643,541),M._vx_target(1));
  assert.ok(M._vx_face_size() > 1000*24 && M._vx_face_size()%24 === 0);
  const hash = () => BigInt.asUintN(64, M._vx_hash());
  const init = hash();
  const sample = path.join(tmp,'Yard-Blue.obj');
  cp.execFileSync('python3',[path.join(__dirname,'../scripts/yard_blue.py'),sample]);
  const blue = fs.readFileSync(sample);
  const cases = ['none', 'pier', 'bay', 'trim', 'corner'];
  for (const [preset, scenario] of cases.entries()) {
    const csv = path.join(tmp, scenario+'.csv');
    cp.execFileSync(nativeFile, ['--bench','--verify','--frames','540','--edit-at','0',
      '--scenario',scenario,'--width','640','--height','360','--csv',csv]);
    const data = fs.readFileSync(csv, 'utf8').trim().split('\n').map(s => s.trim().split(','));
    const keys = data.shift();
    assert.equal(data.length, 540);
    let last = 0;
    for (let pass = 0; pass < 2; ++pass) {
      // Replace meshes in place on the replay pass of every scenario.
      const before = hash();
      const ptr = M._vx_art_buffer(pass ? blue.length : 0);
      if (pass) M.HEAPU8.set(blue,ptr);
      assert.equal(M._vx_apply_art(),pass ? 34 : 0);
      assert.equal(hash(),before);
      M._vx_reset(pass);
      assert.equal(hash(), init);
      data.forEach((r, i) => {
        M._vx_step(1, !i && !pass ? M._vx_target(preset) : -1, 0);
        assert.equal(hash(), BigInt(r[keys.indexOf('hash')]),
                     scenario + ' pass ' + pass + ' step ' + (i + 1));
        if (+r[keys.indexOf('awake')]) last = i + 1;
      });
    }
    let addr = M._vx_stats(-1)/8;
    let state = M.HEAPF64.slice(addr, addr + 20);
    assert.equal(state[1], state[2]);
    assert.ok(state[7]<=25);
    assert.ok(last<480);
    if (preset===1 || preset===4) assert.equal(state[11], 1);
    if (preset===2) assert.ok(state[1]>0 && state[1]<20);
    if (preset===3 || preset===0) assert.equal(state[1], 0);
    console.log(scenario, '540/540 + custom mesh replay, loose',state[1],'last moving',last,
                'final hash',String(hash()));
  }
  console.log('PASS native / WebAssembly exact physics and replay');
})().catch(e => {console.error(e);process.exitCode=1;})
   .finally(() => fs.rmSync(tmp, {recursive:true, force:true}));
