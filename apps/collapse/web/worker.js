// Loaded after Emscripten's single-file module in a dedicated Blob worker.
// The UI never holds live views into the module's growable linear memory.
const engine = createVoxics();
const floats = (mod, ptr, n) => mod.HEAPF32.slice(ptr / 4, ptr / 4 + n);
const text = (M,p) => new TextDecoder().decode(M.HEAPU8.subarray(p,M.HEAPU8.indexOf(0,p)));
let initialized = false;
function art(M, bytes) {
  const p = M._vx_art_buffer(bytes.length);
  if (bytes.length && !p) throw new Error('Use an OBJ up to 16 MiB');
  M.HEAPU8.set(bytes, p);
  const parts = M._vx_apply_art();
  if (parts < 0) throw new Error(text(M,M._vx_art_error()));
  return parts;
}

self.onmessage = async function ({data: cmd}) {
  try {
    const M = await engine;
    if (!initialized) {
      M._vx_init();
      initialized = true;
      if (cmd.painter) {
        if (cmd.art?.length) art(M,cmd.art);
        // Prepare the action view during initial loading. The independent
        // painter never steps the world.
        M._vx_view(...cmd.view);
        M._vx_pixels(-1,0);
        self.postMessage({painter:true});
        return;
      }
      const faces = floats(M, M._vx_faces(), M._vx_face_size());
      self.postMessage({faces}, [faces.buffer]);
      return;
    }
    if (cmd.plan) {
      const p = M._vx_plan_buffer(cmd.plan.length);
      if (!p) { self.postMessage({planError:'Choose a plan up to 64 KiB'}); return; }
      M.HEAPU8.set(cmd.plan,p);
      const cuts = M._vx_apply_plan();
      self.postMessage(cuts < 0 ? {planError:text(M,M._vx_plan_error())} : {cuts});
      return;
    }
    if (cmd.art) {
      try {
        const changed = art(M,cmd.art);
        if (cmd.painter) self.postMessage({changed});
        else {
          const geometry = floats(M, M._vx_faces(), M._vx_face_size());
          self.postMessage({changed,geometry}, [geometry.buffer]);
        }
      } catch (err) {
        self.postMessage({artError:err.message});
      }
      return;
    }
    if (cmd.draw) {
      const frame = cmd.draw;
      const start = performance.now();
      M._vx_view(...frame.view);
      const vp = M._vx_bind_poses(), pp = M._vx_bind_particles(frame.particles.length);
      M.HEAPF32.set(frame.poses, vp / 4);
      M.HEAPF32.set(frame.particles, pp / 4);
      M._vx_unpack();
      delete frame.poses;
      delete frame.particles;
      const p = M._vx_pixels(frame.id, +frame.load);
      frame.image = M.HEAPU8.slice(p, p + frame.view[0] * frame.view[1] * 4);
      frame.renderTime = performance.now() - start;
      self.postMessage(frame, [frame.image.buffer,frame.stats.buffer]);
      return;
    }
    if (cmd.save) {
      if (cmd.save==='plan') {
        const p=M._vx_save_plan();
        if (!p) { self.postMessage({planError:'Make a cut first'}); return; }
        const file = M.HEAPU8.slice(p,M.HEAPU8.indexOf(0,p));
        self.postMessage({file,name:'Yard-04.yard',type:'text/plain'},[file.buffer]);
        return;
      }
      const animation = cmd.save==='animation';
      const ptr = M._vx_save(+animation);
      const file = M.HEAPU8.slice(ptr,ptr+M._vx_bytes());
      M._vx_free_model();
      const name = animation?'Yard-04-cut.glb':'Yard-04-model.glb';
      self.postMessage({file,name}, [file.buffer]);
      return;
    }
    if (cmd.reset || cmd.replay || cmd.preset) M._vx_reset(+!!cmd.replay);
    const {view, steps, sound, hover, cut, load} = cmd;
    M._vx_view(...view);
    let edit = cmd.preset ? M._vx_target(cmd.preset) : -1;
    if (cut) edit = M._vx_pick(...cut);
    const n = edit >= 0 ? Math.max(steps, 1) : steps;
    M._vx_step(n, edit, +sound);
    if (cmd.follow) view[7] = M._vx_track();
    const id = hover ? M._vx_pick(...hover) : -1;
    const ptr = M._vx_stats(id) / 8;
    const stats = M.HEAPF64.slice(ptr, ptr + 23);
    const frame = {stats, view, id, load, n, edit, missed:M._vx_missed(), epoch: cmd.epoch};
    const transfer = [stats.buffer];
    if (sound && n) {
      frame.pcm = floats(M, M._vx_audio(), 800 * n);
      transfer.push(frame.pcm.buffer);
    }
    frame.poses = floats(M, M._vx_poses(), stats[14] * 12);
    frame.particles = floats(M, M._vx_particles(), M._vx_particle_size());
    transfer.push(frame.poses.buffer, frame.particles.buffer);
    self.postMessage(frame, transfer);
  } catch (error) {
    self.postMessage({error: error?.message || String(error)});
  }
};
