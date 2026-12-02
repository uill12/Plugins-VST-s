/* RGNES CP67 - source-controlled native, host-automatable cellular knobs.
 * The panel appends once; it never rebuilds Albedo's GUI DOM on parameter changes.
 */
(()=>{'use strict';
 if(window.__ALBEDO_CP67_CONTROLS__)return;
 window.__ALBEDO_CP67_CONTROLS__=true;
 const defs=[
  {id:4004,name:'Wolfram Rule',short:'RULE',min:0,max:255,def:0,step:1},
  {id:4005,name:'Cellular Seed',short:'SEED',min:0,max:255,def:0,step:1},
  {id:4006,name:'Cellular Spectrum',short:'SPECTRUM',min:0,max:100,def:0,step:.1},
  {id:4007,name:'Cellular Glide',short:'GLIDE',min:0,max:100,def:35,step:.1}
 ];
 const elements=new Map(),values=new Map(defs.map(d=>[d.id,d.def]));
 const backend=window.__JUCE__?.backend;
 const emit=(type,id,value)=>{
   const payload=type+'|'+id+(value===undefined?'':'|'+value);
   if(backend?.emitEvent)backend.emitEvent('albedoMessage',{payload});
   else if(window.chrome?.webview?.postMessage)window.chrome.webview.postMessage(payload);
 };
 function target(){
   const node=document.querySelector('#motus,[data-panel="motus"],[data-group="cellular"],[data-group="motus"]');
   if(node)return node;
   const heading=[...document.querySelectorAll('h2,h3,h4,.module-title,.panel-title')]
       .find(h=>/motus|cellular/i.test(h.textContent||''));
   return heading?.closest('section,.module,.panel,.block,article') || document.querySelector('main') || document.body;
 }
 function render(d){
   const e=elements.get(d.id);if(!e)return;
   const v=values.get(d.id)??d.def;
   const t=Math.max(0,Math.min(1,(v-d.min)/(d.max-d.min)));
   e.knob.style.setProperty('--cp67-turn',(t*270-135)+'deg');
   e.knob.style.background='conic-gradient(from -135deg,#c9a66b '+(t*270)+'deg,#645a4b '+(t*270)+'deg 270deg,transparent 270deg)';
   e.knob.setAttribute('aria-valuenow',String(v));
   e.number.textContent=d.step===1?String(Math.round(v)):(v.toFixed(1)+'%');
 }
 function update(d,v,notify=true){
   if(!Number.isFinite(v))return;
   v=Math.max(d.min,Math.min(d.max,Math.round(v/d.step)*d.step));
   values.set(d.id,v);render(d);
   if(notify)emit('param',d.id,v);
 }
 function mount(){
   if(document.getElementById('cp67-cellular-controls'))return;
   const root=document.createElement('div');root.id='cp67-cellular-controls';
   root.className='cp67-cellular-controls';root.setAttribute('role','group');
   root.setAttribute('aria-label','CP67 Wolfram and cellular spectral controls');
   const css=document.createElement('style');css.textContent=`
    .cp67-cellular-controls{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:7px;
      align-items:start;padding:8px;margin:7px 0 2px;border:1px solid rgba(174,142,92,.25);
      border-radius:10px;background:linear-gradient(135deg,rgba(70,57,52,.22),rgba(108,97,92,.08));
      color:inherit;font-family:inherit;width:100%;max-width:100%;}
    .cp67-control{display:flex;flex-direction:column;align-items:center;gap:4px;min-width:0;}
    .cp67-control-name{font-size:10px;line-height:1.1;font-weight:650;text-align:center;letter-spacing:.06em;opacity:.87}
    .cp67-knob{width:42px;height:42px;flex:none;border-radius:50%;border:2px solid rgba(175,145,103,.75);
      box-shadow:0 3px 7px #0005,inset 0 0 0 5px rgba(30,30,35,.65);position:relative;cursor:ns-resize;
      outline-offset:3px;touch-action:none;}
    .cp67-knob:after{content:'';position:absolute;width:3px;height:10px;left:calc(50% - 1.5px);top:7px;
      background:#e2d0a4;border-radius:2px;transform-origin:50% 14px;transform:rotate(var(--cp67-turn));}
    .cp67-knob:focus-visible{outline:2px solid #e2c890;}
    .cp67-value{font:600 10px/1.1 inherit;opacity:.95;font-variant-numeric:tabular-nums;}
    @media(max-width:650px){.cp67-cellular-controls{grid-template-columns:repeat(2,minmax(0,1fr));}.cp67-knob{width:36px;height:36px;}}
   `;document.head.appendChild(css);
   for(const d of defs){
     const wrap=document.createElement('div');wrap.className='cp67-control';
     const name=document.createElement('div');name.className='cp67-control-name';name.textContent=d.short;
     const knob=document.createElement('button');knob.type='button';knob.className='cp67-knob';
     knob.setAttribute('role','slider');knob.setAttribute('aria-label',d.name);
     knob.setAttribute('aria-valuemin',String(d.min));knob.setAttribute('aria-valuemax',String(d.max));
     const number=document.createElement('div');number.className='cp67-value';
     wrap.append(name,knob,number);root.appendChild(wrap);elements.set(d.id,{knob,number});
     let dragging=false,lastY=0,acc=0;
     knob.addEventListener('pointerdown',e=>{
       if(e.button!==0)return;dragging=true;lastY=e.clientY;acc=0;
       emit('begin',d.id);knob.setPointerCapture(e.pointerId);e.preventDefault();
     });
     knob.addEventListener('pointermove',e=>{
       if(!dragging)return;acc+=lastY-e.clientY;lastY=e.clientY;
       const units=d.step===1?Math.trunc(acc/1.5):acc*.24;
       if(units){update(d,(values.get(d.id)??d.def)+units*d.step);acc=0;}
     });
     const finish=()=>{if(dragging){dragging=false;emit('end',d.id);}};
     knob.addEventListener('pointerup',finish);knob.addEventListener('pointercancel',finish);
     knob.addEventListener('wheel',e=>{e.preventDefault();emit('begin',d.id);
       update(d,(values.get(d.id)??d.def)+(e.deltaY<0?d.step:-d.step));emit('end',d.id);},{passive:false});
     knob.addEventListener('keydown',e=>{
       const delta=e.key==='ArrowUp'||e.key==='ArrowRight'?d.step:e.key==='ArrowDown'||e.key==='ArrowLeft'?-d.step:0;
       if(delta){e.preventDefault();emit('begin',d.id);update(d,(values.get(d.id)??d.def)+delta);emit('end',d.id);}
     });
     render(d);
   }
   target().appendChild(root);
   if(backend?.addEventListener)backend.addEventListener('albedoUpdate',message=>{
     if(typeof message!=='string')return;
     for(const pair of message.split(',')){
       const pos=pair.indexOf(':');if(pos<1)continue;
       const id=Number(pair.slice(0,pos)),v=Number(pair.slice(pos+1));
       const def=defs.find(d=>d.id===id);
       if(def&&Number.isFinite(v))update(def,v,false);
     }
   });
 }
 if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',mount,{once:true});else mount();
})();
