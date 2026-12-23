async function nativeSession(work){
 const port=browser.runtime.connectNative('ru.labft.autoprint');
 let pending=null;
 port.onMessage.addListener(msg=>{if(pending){const p=pending;pending=null;msg.ok?p.resolve(msg):p.reject(new Error(msg.error||'Native error'));}});
 port.onDisconnect.addListener(()=>{if(pending){const p=pending;pending=null;p.reject(new Error('Native host disconnected'));}});
 async function send(msg){return new Promise((resolve,reject)=>{const timer=setTimeout(()=>{pending=null;reject(new Error('Native timeout'));},30000);pending={resolve:v=>{clearTimeout(timer);resolve(v);},reject:e=>{clearTimeout(timer);reject(e);}};try{port.postMessage(msg);}catch(e){pending.reject(e);pending=null;}});}
 try{return await work(send);}finally{port.disconnect();}
}
async function transfer(bytes,hash,name){return nativeSession(async send=>{
 await send({op:'begin',name,hash,size:bytes.length});
 for(let i=0;i<bytes.length;i+=65536){const chunk=bytes.subarray(i,i+65536);let binary='';for(const b of chunk)binary+=String.fromCharCode(b);await send({op:'chunk',data:btoa(binary)});}
 return await send({op:'commit'});
});}
async function drainQueue(){return nativeSession(send=>send({op:'drain'}));}
