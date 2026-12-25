/* OTRED Pad native input client for documented Control4Free protocol 3.
   Protocol reference: https://github.com/MoHadiShibli/Control4Free/blob/v1.3.1/docs/protocol.md */
(function(){
  'use strict';
  const B=window.NativePad;
  let pc,ctl,input,claimed=false,closed=false,started=false,seq=0,rpcId=0,sent=0,reports=0;
  let current=[0,128,128,128,128,0,0],history=[],lastButtons=0,lastSend=0,interval=null,connectTimeout=null;
  let state='connecting',user='',pending=new Map();
  function report(){
    if(closed)return;
    let label=state==='ready'?'متصل بالسوني'+(user?' • '+user:''):
      state==='select'?'اختر حسابك على شاشة السوني':state==='paused'?'الاتصال متوقف مؤقتًا':
      state==='error'?'السوني رفض الإدخال':'جاري توصيل اليد الافتراضية…';
    B.report(label,Math.min(reports,2147483647),Math.min(sent,2147483647),state==='ready'||state==='select');
  }
  function teardown(){
    clearInterval(interval);clearTimeout(connectTimeout);
    for(const p of pending.values()){clearTimeout(p.timer);p.reject(new Error('Connection closed'));}
    pending.clear();
    try{if(input)input.close();}catch(_){}
    try{if(ctl)ctl.close();}catch(_){}
    try{if(pc)pc.close();}catch(_){}
  }
  function fail(message){if(closed)return;closed=true;teardown();B.fail(String(message).slice(0,180));}
  function rpc(method,params){
    if(!ctl||ctl.readyState!=='open')return Promise.reject(new Error('قناة التحكم غير متصلة'));
    const id=++rpcId;
    return new Promise((resolve,reject)=>{
      const timer=setTimeout(()=>{pending.delete(id);reject(new Error('انتهت مهلة '+method));},method==='claim'?18000:5000);
      pending.set(id,{resolve,reject,timer});
      try{ctl.send(JSON.stringify({id,method,params}));}
      catch(e){clearTimeout(timer);pending.delete(id);reject(e);}
    });
  }
  function status(s){
    if(!s||s.protocol!==3||!Array.isArray(s.pads))return;
    const p=s.pads.find(x=>x.pad===0);
    if(!p)return;
    if(p.mine&&p.open){
      if(!claimed){claimed=true;clearTimeout(connectTimeout);sendState(true);}
      state=p.state||'connecting';user=typeof p.user==='string'?p.user:'';
      reports=Number.isFinite(p.reports)?Math.max(0,p.reports):0;
      if(state==='error'){fail('السوني رفض العينات: '+p.error);return;}
    }else if(claimed){fail('انقطع ارتباط اليد بالسوني. أعد الاتصال.');return;}
    report();
  }
  function onControl(e){
    let m;try{m=JSON.parse(e.data);}catch(_){return;}
    if(m.id!==undefined&&pending.has(m.id)){
      const p=pending.get(m.id);pending.delete(m.id);clearTimeout(p.timer);
      if(m.error)p.reject(new Error(m.error.message||'طلب مرفوض'));else p.resolve(m.result);return;
    }
    if(m.method==='s')status(m.params);
    if(m.method==='error')fail(m.params&&m.params.message||'خطأ من مستقبل السوني');
  }
  function sendState(force){
    if(closed||!claimed||!input||input.readyState!=='open')return;
    if(input.bufferedAmount>8192&&!force)return;
    const n=++seq,b=current[0];
    // Keep the last four button transitions, before the current sequence.
    const old=history.slice(-4);
    const params=[0,n,b,current[1],current[2],current[3],current[4],current[5],current[6],0,old.length];
    for(const item of old)params.push(item[0],item[1]);
    try{input.send(JSON.stringify({method:'i',params}));sent++;lastSend=Date.now();
      if(b!==lastButtons){history.push([n,b]);if(history.length>4)history.shift();lastButtons=b;}
    }catch(e){fail(e.message);}
  }
  window.setPadState=function(b,lx,ly,rx,ry,l2,r2){
    if(closed)return;
    const next=[b,lx,ly,rx,ry,l2,r2];
    if(next.every((v,i)=>v===current[i]))return;
    current=next;sendState(false);
  };
  window.startPad=async function(){
    if(started||closed)return;started=true;
    try{
      if(typeof RTCPeerConnection!=='function')throw new Error('WebRTC غير متاح في Android WebView');
      pc=new RTCPeerConnection({iceServers:[]});
      ctl=pc.createDataChannel('control',{negotiated:true,id:0,ordered:true});
      input=pc.createDataChannel('input',{negotiated:true,id:1,ordered:false,maxRetransmits:0});
      ctl.onmessage=onControl;
      let opened=false;
      const onOpen=async()=>{
        if(opened||closed||ctl.readyState!=='open'||input.readyState!=='open')return;
        opened=true;
        try{
          const info=await rpc('info',[]);
          if(!info||info.protocol!==3||!info.input)throw new Error('إصدار مستقبل Control4Free غير متوافق');
          const response=await rpc('claim',[0]);status(response);
          if(!claimed)throw new Error('لم ينشئ السوني يد التحكم');
          interval=setInterval(()=>{if(Date.now()-lastSend>=650)sendState(false);report();},250);
        }catch(e){fail(e.message);}
      };
      ctl.onopen=input.onopen=onOpen;
      ctl.onclose=input.onclose=()=>{if(!closed)fail('انقطع اتصال WebRTC');};
      pc.onconnectionstatechange=()=>{if(!closed&&(pc.connectionState==='failed'||pc.connectionState==='closed'))fail('فشل اتصال WebRTC');};
      connectTimeout=setTimeout(()=>fail('تعذر إنشاء اليد خلال المهلة. تحقق من Control4Free.'),24000);
      await pc.setLocalDescription(await pc.createOffer());
      const reply=await fetch('/rtc',{method:'POST',headers:{'Content-Type':'text/plain'},body:pc.localDescription.sdp,cache:'no-store'});
      if(!reply.ok)throw new Error('مستقبل Control4Free: HTTP '+reply.status);
      const sdp=await reply.text();
      if(closed)return;
      await pc.setRemoteDescription({type:'answer',sdp});
    }catch(e){fail(e.message);}
  };
  window.stopPad=function(){
    if(closed)return;
    current=[0,128,128,128,128,0,0];history=[];sendState(true);
    if(claimed&&ctl&&ctl.readyState==='open'){try{ctl.send(JSON.stringify({method:'leave',params:[0]}));}catch(_){}}
    closed=true;setTimeout(teardown,100);
  };
})();