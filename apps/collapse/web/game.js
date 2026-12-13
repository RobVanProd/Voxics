'use strict';
(() => {
  const $=id=>document.getElementById(id);
  const game=$('game');let canvas=$('view');
  const params=new URLSearchParams(location.search);
  const full=params.get('quality')==='full';
  let worker,paint,soft=false,busy=true,ready=false,failed=false;
  let painter,drawing=true;
  const waiting=[];
  let active=false,paused=false,slow=false,muted=false,load=false,hidden=false;
  let epoch=0,pending=null,dirty=true,step=false,playing=false;
  let cam=home(),follow=true,pointer=null,down=new Map(),dragged=false,pinch=0;
  let debt=0,clock=null,fps=0,physics=0,count=0,frameStart=0,frames=0;
  let quality=1,rich=true,first=true;
  let consecutiveFast=0;
  let sound=null,master=null,audioEnd=0,lastFrame=null;
  let toasts=0,preset=0;
  let importing=false,currentArt=null,newArt=null;
  const edits=[];
  const kind=['Pier joint','Floor slab','Facade','Side panel','Roof trim','Roof unit'];
  const buttons=Array.from(document.querySelectorAll('[data-key]'));
  const touch=matchMedia('(pointer:coarse)').matches;
  const defaultTip=touch?'Tap to cut  ·  Drag to orbit  ·  Pinch to zoom':'Click to cut  ·  Drag to orbit  ·  Scroll to zoom';
  const label=(id,s)=>{if($(id).textContent!==s) $(id).textContent=s;};
  function icon(el,name) {el.querySelector('use').setAttribute('href','#i-'+name);}
  function toggle(id,on) {$(id).setAttribute('aria-pressed',String(on));}
  function home(){return {yaw:.67,pitch:.205,y:6.45,distance:38};}
  function dims(starting=false) {
    const w=game.clientWidth,h=game.clientHeight;
    const ratio=w/h;
    // Keep the whole facade between the HUD and the control deck on phones.
    let fov=2*Math.atan(Math.max(Math.tan(.335),.316/ratio));
    const moving=(active || starting) && !paused || dragged && down.size;
    const max=soft?(!moving || full?1440:768):full?2560:1920;
    const density=Math.min(devicePixelRatio||1,max/Math.max(w,h))*(moving?quality:1);
    return [Math.max(2,Math.round(w*density)),Math.max(2,Math.round(h*density)),
            cam.yaw,cam.pitch,cam.y,cam.distance,fov,follow && lastFrame?lastFrame.view[7]:0];
  }
  function notify(text) {
    clearTimeout(toasts);
    label('alert',text);$('alert').hidden=false;
    toasts=setTimeout(()=>{$('alert').hidden=true;},2300);
  }
  function fail(message) {
    console.error(message);
    failed=true;busy=false;
    $('loading').hidden=false;
    label('boot','The yard could not start. '+message);
  }
  async function loadArt(file) {
    if(importing || !ready || failed) return;
    importing=true;
    clock=null;
    $('import').disabled=$('try').disabled=$('original').disabled=true;
    label('art-info','Reading meshes…');
    try {
      if(file && (!/\.obj$/i.test(file.name) || !file.size || file.size>16*1024*1024))
        throw new Error('Choose a nonempty OBJ up to 16 MiB');
      const bytes=file?new Uint8Array(await file.arrayBuffer()):new Uint8Array();
      newArt={name:file?.name,bytes};
      worker.postMessage({art:bytes});
    } catch(e) {artResult({artError:e.message});}
  }
  function artResult({changed,artError}) {
    if(!artError) {
      currentArt=changed?newArt:null;
      game.dataset.custom=changed;
      if($('export').open) $('export').close();
    }
    const message=artError || (changed?
      currentArt.name+' · '+changed+(changed===1?' piece':' pieces'):'Original meshes restored');
    label('art-info',message);
    if(!$('export').open) notify(message);
    $('import').disabled=$('try').disabled=false;
    $('original').disabled=!currentArt;
    newArt=null;
    importing=false;
    dirty=true;
    clock=null;
  }
  async function loadPlan(file) {
    if(importing || !ready || failed) return;
    importing=true;
    clock=null;
    label('plan-info','Reading cuts…');
    try {
      if(!file.size || file.size>65536) throw new Error('Choose a nonempty plan up to 64 KiB');
      const plan=new Uint8Array(await file.arrayBuffer());
      worker.postMessage({plan},[plan.buffer]);
    } catch(e) {planResult({planError:e.message});}
  }
  function planResult({cuts,planError}) {
    importing=false;
    clock=null;
    label('plan-info',planError || '');
    if(planError) {
      if(!$('export').open) notify(planError);
      return;
    }
    if($('export').open) $('export').close();
    reset(0,true);
    // The simulation worker already reset the player atomically.
    pending=null;
    notify('Playing '+cuts+(cuts===1?' cut':' cuts'));
  }
  $('plan-file').onchange=$('file').onchange=e=>{
    const file=e.target.files[0];
    e.target.value='';
    if(file) (e.target.id==='plan-file'?loadPlan:loadArt)(file);
  };
  game.ondragover=e=>e.preventDefault();
  game.ondrop=e=>{
    e.preventDefault();
    const file=e.dataTransfer.files[0];
    if(file) (/\.yard$/i.test(file.name)?loadPlan:loadArt)(file);
  };
  function beginSound() {
    if(muted || !window.AudioContext) return;
    try {
      if(!sound) {
        sound=new AudioContext();
        master=sound.createGain();
        master.gain.value=.55;
        master.connect(sound.destination);
      }
      if(sound.state==='suspended') sound.resume().catch(()=>{});
    } catch (_) { sound=null; }
  }
  function playPCM(data) {
    if(!sound || !data || !data.length || muted || sound.state!=='running') return;
    const buffer=sound.createBuffer(1,data.length,48000);
    buffer.copyToChannel(data,0);
    const src=sound.createBufferSource();
    src.buffer=buffer;
    src.playbackRate.value=slow?.25:1;
    src.connect(master);
    if(audioEnd>sound.currentTime+.25) return;
    audioEnd=Math.max(audioEnd,sound.currentTime+.018);
    src.start(audioEnd);
    audioEnd+=buffer.duration/src.playbackRate.value;
  }
  function css() {
    $('play').setAttribute('aria-label',paused?'Resume':'Pause');
    $('play').title=paused?'Resume (space)':'Pause (space)';
    icon($('play'),paused?'play':'paused');
    $('step').hidden=!paused;
    label('speed',slow?'¼×':'1×');
    toggle('speed',slow);
    toggle('loads',load);$('overlay-load').hidden=!load;
    $('sound').setAttribute('aria-label',muted?'Enable sound':'Mute sound');
    icon($('sound'),muted?'silent':'sound');
    $('hud').hidden=hidden;$('unhide').hidden=!hidden;
    for(let b of buttons) b.classList.toggle('active',+b.dataset.key===preset && !!preset);
    $('replay').disabled=!lastFrame?.stats[5];
    if(paused || slow) $('dot').classList.add('amber');
    else $('dot').classList.remove('amber');
    if(lastFrame) show(lastFrame);
  }
  function updateMeter(key,n,threshold) {
    label(key,n===null?'—':Math.floor(n*100)+'%');
    const el=$('m-'+key);
    el.style.width=(n||0)*100+'%';
    el.classList.toggle('achieved',n>=threshold);
  }
  function show(frame) {
    const s=frame.stats,has=s[5]>0,active=!!s[9];
    const win=!!s[11],settled=!!s[12],quiet=s[2]===s[1];
    $('mission').classList.toggle('success',win);
    icon($('goal-icon'),win?'check':'aim');
    label('status',win?'Target met':s[20]?'Load shifting':settled?'Settled':
          !s[9] && has && quiet?'Still standing':'Controlled drop');
    updateMeter('drop',s[3],.75);
    updateMeter('inside',s[1]?s[4]:null,.8);
    $('goal-copy').hidden=has;
    $('result').hidden=!has;
    $('replay').disabled=!has;
    label('rest',s[2]+' / '+s[1]+' at rest');
    label('cuts',frame.missed?frame.missed+' missed':s[5]+(s[5]===1?' cut':' cuts'));
    let tip=defaultTip;
    if(paused) tip='Tick '+s[0]+(touch?'  ·  Tap to cut or step':'  ·  Press . to step one tick');
    else if(playing && active) tip='Replaying your cuts';
    else if(win) tip='Target met  ·  Replay or try a different cut';
    else if(settled) tip='Stable  ·  Cut again or reset';
    else if(s[20] && quiet) tip='Load shifting  ·  Watch the joints';
    else if(has && !s[1] && !active) tip='Trim removed  ·  Building still standing';
    else if(active && !touch) tip='Space to pause   ·   S for slow motion   ·   H to hide';
    label('tip',tip);
    if(!first) label('fps',paused?'Paused':!active?(has?'Stable':'Ready'):
      fps>0?Math.round(fps)+' FPS':'Live');
    const id=frame.id;
    const hover=!!pointer && id>=0 && !down.size && !touch && !hidden;
    canvas.classList.toggle('select',hover);
    $('hover').hidden=!hover;
    if(hover) {
      label('hover',kind[s[16]]+'  /  '+(s[19]?'Loose':s[17]===4 && s[16]>=4?'Roof':'Level '+s[17])+
            (load && !s[19]?'  ·  '+Math.round(s[18]*100)+'%':'')+
            (paused || load?'  ·  ID '+id:''));
      $('hover').style.left=Math.min(pointer[0]+16,game.clientWidth-$('hover').offsetWidth-8)+'px';
      $('hover').style.top=Math.max(8,pointer[1]-40)+'px';
    }
    // These readouts also allow black-box tests without private Wasm state.
    game.dataset.tick=s[0];game.dataset.loose=s[1];game.dataset.sleep=s[2];
    game.dataset.impacts=s[8];game.dataset.selected=id;game.dataset.active=+active;
    game.dataset.drop=s[3];game.dataset.zone=s[4];game.dataset.paused=+paused;
    game.dataset.missed=frame.missed;
  }

  function reset(which=0,replay=false) {
    epoch++;preset=which;edits.length=waiting.length=0;
    pending={reset:!replay,replay,preset};
    active=false;playing=replay;paused=false;step=false;debt=0;clock=null;dirty=true;
    fps=count=physics=0;frameStart=0;
    if(master) {
      master.disconnect();
      master=sound.createGain();
      master.gain.value=muted?0:.55;
      master.connect(sound.destination);
      audioEnd=0;
    }
    $('hover').hidden=true;pointer=null;
    css();
  }
  function action(key) {
    if(!ready || failed || importing) return;
    const dialog=document.querySelector('dialog[open]');
    if(dialog) {
      if(key==='close') dialog.close();
      else if(key==='open-plan') $('plan-file').click();
      else if(key==='plan') {dialog.close();worker.postMessage({save:'plan'});}
      else if(key==='load') $('file').click();
      else if(key==='blue') loadArt(new File([$('sample').textContent],'Yard-Blue.obj'));
      else if(key==='original') loadArt(null);
      else if(key==='mesh' || key==='animation') {
        dialog.close();
        worker.postMessage({save:key});
        notify('Preparing model…');
      }
      return;
    }
    beginSound();
    if(/^[1-4]$/.test(key)) {reset(+key);return;}
    switch(key) {
      case 'r': reset();return;
      case 't': if(lastFrame?.stats[5]) reset(0,true);else notify('Make a cut first');return;
      case 'k': if(lastFrame?.stats[5]) worker.postMessage({save:'plan'});else notify('Make a cut first');return;
      case 'p': case ' ': paused=!paused;clock=null;break;
      case '.': step=true;paused=true;break;
      case 's': slow=!slow;break;
      case 'm':
        muted=!muted;if(!muted) beginSound();
        if(master) master.gain.value=muted?0:.55;
        break;
      case 'h':hidden=!hidden;pointer=null;break;
      case 'x':load=!load;break;
      case 'c':follow=false;cam.y=2.65;cam.pitch=.403;cam.distance=31;break;
      case 'z':follow=false;cam={yaw:0,pitch:1.48,y:2.5,distance:32};break;
      case 'f':follow=true;cam=home();break;
      case 'v':follow=!follow;notify(follow?'Following height':'Fixed framing');break;
      case '?':
        if(lastFrame) label('details',(soft?'CPU':'WebGL 2')+' · '+canvas.width+' × '+canvas.height+
            ' · 60 Hz physics\n'+physics.toFixed(2)+' ms / tick · '+lastFrame.stats[8]+' rubble strikes');
        $('help').showModal();return;
      case 'g':
        $('save-plan').disabled=$('animation').disabled=!lastFrame?.stats[5];
        label('plan-info','');
        label('duration',lastFrame?.stats[22]?'First 60 seconds at 60 Hz':
              lastFrame?.stats[5]?(lastFrame.stats[21]/60).toFixed(2)+' seconds recorded at 60 Hz':'Make a cut to start recording');
        $('export').showModal();return;
      case 'fullscreen':
        if(document.fullscreenElement) document.exitFullscreen();
        else document.documentElement.requestFullscreen().catch(()=>notify('Fullscreen unavailable'));
        return;
      default:return;
    }
    dirty=true;
    css();
  }
  for(const button of buttons) button.onclick=()=>{button.blur();action(button.dataset.key);};
  if(!document.fullscreenEnabled) $('fullscreen').hidden=true;
  for(const d of document.querySelectorAll('dialog')) {
    d.onclose=()=>{clock=null;dirty=true;};
    d.onclick=e=>{
      const r=d.getBoundingClientRect();
      if(e.clientX<r.left || e.clientY<r.top || e.clientX>r.right || e.clientY>r.bottom) d.close();
    };
  }
  window.onkeydown=e=>{
    if(e.ctrlKey || e.altKey || e.metaKey || (e.key===' ' && e.target.tagName==='BUTTON')) return;
    if(e.key==='Escape' && document.querySelector('dialog[open]')) return;
    if(e.key===' ') e.preventDefault();
    if(!e.repeat || e.key==='.') action(e.key.toLowerCase());
  };
  const clamp=(x,a,b)=>Math.min(b,Math.max(a,x));
  function zoom(multiplier){cam.distance=clamp(cam.distance*multiplier,15,60);dirty=true;}
  const span=()=>{const [a,b]=down.values();return Math.hypot(a.x-b.x,a.y-b.y);};
  game.addEventListener('pointerdown',e=>{
    if(e.target.id!=='view' || !ready || e.button!==0) return;
    beginSound();
    e.target.setPointerCapture(e.pointerId);
    down.set(e.pointerId,{x:e.clientX,y:e.clientY,x0:e.clientX,y0:e.clientY});
    if(down.size===1) dragged=false;
    else if(down.size===2) {dragged=true;pinch=span();}
    $('hover').hidden=true;
  });
  game.addEventListener('pointermove',e=>{
    const p=down.get(e.pointerId);
    if(!p) {
      const over=e.target.id==='view' && !touch;
      if(over || pointer) dirty=true;
      pointer=over?[e.clientX,e.clientY]:null;
      if(!over) $('hover').hidden=true;
      return;
    }
    if(Math.hypot(e.clientX-p.x0,e.clientY-p.y0)>5) dragged=true;
    const dx=e.clientX-p.x,dy=e.clientY-p.y;
    p.x=e.clientX;p.y=e.clientY;
    if(down.size===2) {
      const newSpan=span();zoom(pinch/Math.max(newSpan,1));pinch=newSpan;
    } else if(dragged) {
      cam.yaw-=dx*.006;
      cam.pitch=clamp(cam.pitch+dy*.005,.035,1.48);
    }
    if(dragged) {pointer=null;dirty=true;$('view').classList.add('drag');}
  });
  game.addEventListener('pointerup',e=>{
    if(!down.delete(e.pointerId)) return;
    if(!dragged) {
      edits.push([e.clientX,e.clientY]);playing=false;preset=0;
      dirty=true;css();
    }
    if(!down.size) $('view').classList.remove('drag');
  });
  function release() {down.clear();$('view').classList.remove('drag');pointer=null;dirty=true;}
  game.addEventListener('pointercancel',release);
  game.addEventListener('pointerleave',()=>{if(!down.size) release();});
  game.addEventListener('wheel',e=>{
    e.preventDefault();
    zoom(Math.exp(clamp(e.deltaY*(e.deltaMode===1?.037:.0012),-.6,.6)));
  },{passive:false});
  window.onresize=()=>{dirty=true;};
  document.addEventListener('visibilitychange',()=>{clock=null;});


  function useSoftware(why) {
    if(why) console.warn('Using the CPU renderer',why);
    soft=true;rich=false;
    const next=canvas.cloneNode(false);
    canvas.replaceWith(next);canvas=next;
    const context=canvas.getContext('2d',{alpha:false});
    paint=frame=>{
      const [w,h]=frame.view;
      if(canvas.width!==w || canvas.height!==h) {canvas.width=w;canvas.height=h;}
      const image=new ImageData(new Uint8ClampedArray(frame.image.buffer),w,h);
      context.putImageData(image,0,0);
    };
    game.dataset.renderer='cpu';
    painter=makeWorker();
    painter.onmessage=({data})=>{
      if(data.error) {fail(data.error);return;}
      if(data.artError) {fail(data.artError);return;}
      if(data.changed!==undefined) {artResult(data);return;}
      drawing=false;
      if(!data.painter && data.epoch===epoch) display(data);
      if(waiting.length) submit(waiting.shift());
    };
    painter.postMessage({painter:true,view:dims(true),art:currentArt?.bytes});
    dirty=true;
  }

  function submit(data) {
    if(!soft) {display(data);return;}
    // Absorb a short display stall without dropping ticks or painting
    // a stale mouse hover. Under sustained load prefer the latest view.
    if(drawing) {
      if(waiting.length && (!data.n || !waiting[waiting.length-1].n)) waiting.pop();
      if(waiting.length>=2) waiting.shift();
      waiting.push(data);
      return;
    }
    drawing=true;
    painter.postMessage({draw:data},[data.poses.buffer,data.particles.buffer]);
  }
  function receive({data}) {
    if(data.error) {fail(data.error);return;}
    if(data.planError || data.cuts!==undefined) {planResult(data);return;}
    if(data.artError) {artResult(data);return;}
    if(data.geometry) {
      epoch++;
      waiting.length=0;
      if(soft) painter.postMessage({painter:true,art:newArt.bytes});
      else {
        paint.replaceGeometry(data.geometry);
        artResult(data);
      }
      return;
    }
    if(data.faces) {
      if(params.get('render')==='cpu') useSoftware();
      else try {
        paint=createYardRenderer(canvas,data.faces,params.get('render')==='gpu');
        if(!paint) useSoftware();
        else {
          game.dataset.renderer='webgl2';
          canvas.addEventListener('webglcontextlost',e=>{
            e.preventDefault();
            useSoftware('WebGL context lost');
          });
        }
      } catch(e) {useSoftware(e);}
      busy=false;
      return;
    }
    if(data.file) {
      const a=document.createElement('a');
      a.href=URL.createObjectURL(new Blob([data.file],{type:data.type||'model/gltf-binary'}));
      a.download=data.name;
      document.body.appendChild(a);a.click();a.remove();
      setTimeout(()=>URL.revokeObjectURL(a.href),10000);
      notify('Saved '+data.name);
      return;
    }
    busy=false;
    if(data.epoch!==epoch) {dirty=true;return;}
    const wasActive=active;
    active=!!data.stats[9];
    if(!active) {debt=0;playing=false;if(wasActive) dirty=true;}
    if(!wasActive && active) clock=performance.now();
    if(data.n) {
      playPCM(data.pcm);
      physics=physics?physics*.86+data.stats[6]*.14:data.stats[6];
    }
    delete data.pcm;
    submit(data);
    // If a slow display callback left a second tick due, start it as
    // soon as the first snapshot has left the simulation worker.
    if(soft && debt>=.5 && !paused && !document.hidden && !document.querySelector('dialog[open]'))
      requestView();
  }
  function display(data) {
    lastFrame=data;
    try {paint(data,rich);}
    catch(e) {
      if(!soft) {useSoftware(e);return;}
      fail(e);return;
    }
    if(first) {
      ready=true;first=false;$('loading').hidden=true;
      css();
    }
    const now=performance.now();
    if(active && !paused && data.n) {
      if(!frameStart) frameStart=now;
      else ++count;
      const dt=now-frameStart;
      if(dt>=650) {
        fps=count*1000/dt;
        frameStart=now;count=0;
        if(!full && !slow) {
          // With the CPU display each resolution has its own sky and
          // ground cache. Resist rapid resizing on small timing changes.
          consecutiveFast=fps>=59?consecutiveFast+1:0;
          if(fps<52) {
            if(rich) rich=false;
            else quality=Math.max(.5,quality*.8125);
          } else if(consecutiveFast>=5 && quality<1) {
            quality=Math.min(1,quality+.125);
            consecutiveFast=0;
          }
        }
      }
    } else if(!active || paused) {frameStart=0;count=0;}
    ++frames;
    game.dataset.frames=frames;
    game.dataset.physics=data.stats[6];
    if(soft) game.dataset.render=data.renderTime;
    show(data);
  }
  function run(now) {
    if(failed) return;
    requestAnimationFrame(run);
    if(importing || document.hidden || document.querySelector('dialog[open]')) {clock=null;return;}
    const dt=clock===null?0:Math.max(0,now-clock);
    clock=now;
    if(!paused && active) debt+=dt*(slow?.25:1)*.06;
    requestView();
  }
  function requestView() {
    if(busy) return;
    const queued=edits.length>0;
    // A browser may round alternating 60 Hz display intervals to 16.6
    // and 16.7 ms. Round at the nearest half tick and carry the signed
    // remainder so a slightly early callback never erases world time.
    const limit=queued || (soft && debt<3.5)?1:5;
    let n=paused?0:Math.min(limit,Math.max(0,Math.floor(debt+.5)));
    debt-=n;
    if(step && !n) n=1;
    if(!dirty && !queued && !pending && !n) return;
    const view=dims(queued || pending?.preset || pending?.replay);
    const scale=xy=>xy?[xy[0]*view[0]/game.clientWidth,xy[1]*view[1]/game.clientHeight]:null;
    const cmd={epoch,view,soft,load,follow,steps:n,sound:!!sound && !muted,
               hover:scale(pointer),cut:scale(edits.shift()),...pending};
    pending=null;step=false;dirty=false;busy=true;
    worker.postMessage(cmd);
  }

  function makeWorker() {
    const url=URL.createObjectURL(new Blob([$('worker').textContent],{type:'text/javascript'}));
    const instance=new Worker(url);
    instance.onerror=e=>fail(e.message||'This browser blocked the simulation worker.');
    URL.revokeObjectURL(url);
    return instance;
  }
  try {
    worker=makeWorker();
    worker.onmessage=receive;
    worker.postMessage({init:true});
    requestAnimationFrame(run);
  } catch(e) {fail(e.message);}
})();
