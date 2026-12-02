/* CP69/ RGNES: three new native-automatable bounce controls, not a sequencer.
 * Host ID 5013=amount, 5014=rate, 5015=damping. Zero amount is exact bypass.
 * Existing controls 5002/5003/5008/5009 are reused for a true stereo delay.
 */
(()=>{'use strict';
  if(window.__ALBEDO_CP69_BOUNCE__)return;
  window.__ALBEDO_CP69_BOUNCE__=true;
  const defs=[
    {id:5013,label:'Bounce',min:0,max:100,step:.5,unit:'%',initial:0},
    {id:5014,label:'Bounce Rate',min:2,max:12,step:.1,unit:'Hz',initial:5.5},
    {id:5015,label:'Bounce Damping',min:0,max:100,step:1,unit:'%',initial:65},
  ];
  const state=new Map(defs.map(d=>[d.id,d.initial]));
  const els=new Map();
  const backend=window.__JUCE__?.backend;
  function emit(type,id,value){
    const payload=type+'|'+id+(value===undefined?'':'|'+value);
    if(backend?.emitEvent)backend.emitEvent('albedoMessage',{payload});
    else window.chrome?.webview?.postMessage?.(payload);
  }
  function set(d,n,send){
    if(!Number.isFinite(n))return;
    const v=Math.round(Math.max(d.min,Math.min(d.max,n))/d.step)*d.step;
    state.set(d.id,v);
    const node=els.get(d.id);
    if(node){
      const frac=(v-d.min)/(d.max-d.min);
      node.knob.style.setProperty('--cp69-rot',(frac*270-135)+'deg');
      node.knob.setAttribute('aria-valuenow',String(v));
      node.display.textContent=(d.step<1?v.toFixed(1):Math.round(v))+d.unit;
    }
    if(send)emit('param',d.id,v);
  }
  function mount(){
    if(document.getElementById('cp69-bounce'))return;
    const host=document.querySelector('#envKnobs');
    if(!host)return;
    const panel=document.createElement('div');panel.id='cp69-bounce';
    panel.className='cp69-bounce-panel';panel.setAttribute('role','group');
    panel.setAttribute('aria-label','Pluck spring bounce articulation');
    const caption=document.createElement('span');caption.className='cp69-bounce-caption';
    caption.textContent='SPRING / BOUNCE · note-level articulation';panel.appendChild(caption);
    const bar=document.createElement('div');bar.className='cp69-bounce-bar';panel.appendChild(bar);
    for(const d of defs){
      const cell=document.createElement('div');cell.className='cp69-bounce-cell';
      const label=document.createElement('label');label.className='cp69-bounce-label';label.textContent=d.label;
      const knob=document.createElement('button');knob.className='cp69-bounce-knob';knob.type='button';
      knob.setAttribute('role','slider');knob.setAttribute('aria-label',d.label);
      knob.setAttribute('aria-valuemin',String(d.min));knob.setAttribute('aria-valuemax',String(d.max));
      const display=document.createElement('output');display.className='cp69-bounce-value';
      cell.append(knob,label,display);bar.appendChild(cell);
      els.set(d.id,{knob,display});set(d,state.get(d.id),false);
      let dragging=false,startY=0,startV=0;
      knob.addEventListener('pointerdown',ev=>{
        if(ev.button!==0)return;dragging=true;startY=ev.clientY;startV=state.get(d.id);
        knob.setPointerCapture(ev.pointerId);emit('begin',d.id);ev.preventDefault();
      });
      knob.addEventListener('pointermove',ev=>{
        if(!dragging)return;
        const delta=(startY-ev.clientY)/(d.step<.5?4.0:1.6)*d.step;
        set(d,startV+delta,true);
      });
      const stop=()=>{if(dragging){dragging=false;emit('end',d.id);}};
      knob.addEventListener('pointerup',stop);knob.addEventListener('pointercancel',stop);
      knob.addEventListener('wheel',ev=>{
        ev.preventDefault();emit('begin',d.id);set(d,state.get(d.id)+(ev.deltaY<0?1:-1)*d.step,true);
        emit('end',d.id);
      },{passive:false});
      knob.addEventListener('keydown',ev=>{
        const step=ev.key==='ArrowUp'||ev.key==='ArrowRight'?d.step:
                   ev.key==='ArrowDown'||ev.key==='ArrowLeft'?-d.step:0;
        if(!step)return;ev.preventDefault();emit('begin',d.id);
        set(d,state.get(d.id)+step,true);emit('end',d.id);
      });
    }
    const css=document.createElement('style');css.id='cp69-bounce-style';css.textContent=`
      .cp69-bounce-panel{display:flex;flex-direction:column;gap:7px;margin:8px 0;
       padding:9px;border:1px solid rgba(208,169,104,.22);border-radius:9px;
       background:linear-gradient(140deg,rgba(58,38,67,.16),rgba(122,91,67,.08));font-family:inherit;color:inherit}
      .cp69-bounce-caption{letter-spacing:.07em;opacity:.76;font-size:9px;font-weight:650}
      .cp69-bounce-bar{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:6px}
      .cp69-bounce-cell{display:flex;flex-direction:column;min-width:0;align-items:center;gap:3px}
      .cp69-bounce-label{font-size:10px;text-align:center;line-height:1.12;opacity:.86}
      .cp69-bounce-value{font-size:10px;font-variant-numeric:tabular-nums;opacity:.94}
      .cp69-bounce-knob{border:2px solid rgba(187,155,101,.78);border-radius:50%;width:39px;height:39px;
       position:relative;cursor:ns-resize;touch-action:none;box-shadow:inset 0 0 0 6px rgba(33,28,40,.54),0 3px 8px #0003;
       background:conic-gradient(from -135deg,#bc9877 250deg,#403944 250deg 270deg,transparent 270deg)}
      .cp69-bounce-knob:after{content:'';position:absolute;width:3px;height:9px;top:6px;left:calc(50% - 1.5px);
       background:#f5d8ac;transform-origin:50% 13px;transform:rotate(var(--cp69-rot));border-radius:3px}
      .cp69-bounce-knob:focus-visible{outline:2px solid #e7c799;outline-offset:2px}
      @media(max-width:530px){.cp69-bounce-knob{width:32px;height:32px}.cp69-bounce-bar{gap:3px}}
    `;document.head.appendChild(css);
    host.insertAdjacentElement('afterend',panel);
    if(backend?.addEventListener)backend.addEventListener('albedoUpdate',message=>{
      if(typeof message!=='string')return;
      for(const pair of message.split(',')){
        const pos=pair.indexOf(':');if(pos<1)continue;
        const id=Number(pair.slice(0,pos)),v=Number(pair.slice(pos+1));
        const d=defs.find(x=>x.id===id);if(d)set(d,v,false);
      }
    });
  }
  if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',mount,{once:true});else mount();
})();
