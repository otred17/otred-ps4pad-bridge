const assert=require('node:assert/strict'),vm=require('node:vm'),fs=require('node:fs');
let channels=[],states=[],failures=[],offers=[],intervalFn;
const pad=(state='select')=>({protocol:3,pads:[{pad:0,mine:true,open:true,state,reports:state==='ready'?88:0,user:state==='ready'?'Test':''}]});
class Channel{
  constructor(name,opts){this.name=name;this.opts=opts;this.readyState='connecting';this.bufferedAmount=0;this.sent=[];}
  send(raw){
    let m=JSON.parse(raw);this.sent.push(m);
    if(m.id!=null){
      const result=m.method==='info'?{protocol:3,input:true,pads:4}:pad();
      Promise.resolve().then(()=>this.onmessage({data:JSON.stringify({id:m.id,result})}));
    }
  }
  close(){this.readyState='closed';}
}
class Peer{
  constructor(config){assert.deepEqual(config.iceServers.length,0);this.connectionState='connected';}
  createDataChannel(name,opts){let c=new Channel(name,opts);channels.push(c);return c;}
  async createOffer(){return {type:'offer',sdp:'test-offer'};}
  async setLocalDescription(d){this.localDescription=d;}
  async setRemoteDescription(d){assert.equal(d.sdp,'test-answer');for(const c of channels){c.readyState='open';c.onopen();}}
  close(){}
}
const sandbox={RTCPeerConnection:Peer,console,Date,Map,Error,Number,JSON,Array,setTimeout,clearTimeout,
  setInterval:fn=>{intervalFn=fn;return 1;},clearInterval:()=>{},
  fetch:async (url,opt)=>{offers.push({url,opt});return {ok:true,text:async()=>'test-answer'};},
  NativePad:{report:(...a)=>states.push(a),fail:m=>failures.push(m)}
};sandbox.window=sandbox;
vm.createContext(sandbox);vm.runInContext(fs.readFileSync('android/app/src/main/assets/c4f.js','utf8'),sandbox);
(async()=>{
 await sandbox.startPad();await new Promise(resolve=>setImmediate(resolve));
 assert.equal(offers[0].url,'/rtc');assert.equal(offers[0].opt.body,'test-offer');
 assert.equal(channels[0].opts.id,0);assert.equal(channels[1].opts.id,1);assert.equal(channels[1].opts.maxRetransmits,0);
 assert.deepEqual(channels[0].sent.map(x=>x.method),['info','claim']);assert.deepEqual(channels[0].sent[1].params,[0]);
 assert.ok(states.some(s=>s[0].includes('اختر حسابك')));
 sandbox.setPadState(0x4000,100,128,128,128,0,0);
 sandbox.setPadState(0,128,128,128,128,0,0);
 const frames=channels[1].sent;
 assert.equal(frames[0].params[0],0);assert.equal(frames[1].params[2],0x4000);
 assert.equal(frames[2].params[2],0);assert.ok(frames[2].params.includes(0x4000));
 channels[0].onmessage({data:JSON.stringify({method:'s',params:pad('ready')})});
 assert.ok(states.some(s=>s[1]===88&&s[3]));
 sandbox.stopPad();assert.equal(channels[0].sent.at(-1).method,'leave');assert.equal(failures.length,0);
 console.log('Control4Free protocol: handshake, claim, status, buttons, release PASS');
})().catch(e=>{console.error(e);process.exit(1);});