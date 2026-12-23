// Stage 0.6: durable pending transfers.
let chain=Promise.resolve();
async function processMail(folder,list){
 const s={...defaults,...(await browser.storage.local.get('settings')).settings};
 let journal=(await browser.storage.local.get('journal')).journal||[];
 do {
  for(const m of list.messages){
   if(!allowed(folder,m,s))continue;
   try{
    for(const a of await browser.messages.listAttachments(m.id)){
     if(!eligible(a,s))continue;
     const f=await browser.messages.getAttachmentFile(m.id,a.partName);
     if(f.size>s.maxBytes||!f.size)continue;
     const bytes=new Uint8Array(await f.arrayBuffer());
     const hash=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',bytes)),x=>x.toString(16).padStart(2,'0')).join('');
     const key=JSON.stringify([s.accountId,m.headerMessageId||m.id,a.partName,hash]);
     if(s.deduplicate&&journal.some(x=>x.key===key&&['submitted'].includes(x.status)))continue;
     let status='uncertain';
     const entry={key,name:a.name,size:f.size,hash,date:new Date().toISOString(),status};
     journal.push(entry);journal=journal.slice(-500);await browser.storage.local.set({journal});
     try{const pending=(await browser.storage.local.get("pending")).pending||{};pending[key]={messageId:m.id,partName:a.partName,hash,name:a.name};await browser.storage.local.set({pending});const result=await transfer(bytes,hash,a.name);delete pending[key];await browser.storage.local.set({pending});status=result.status||'uncertain';}catch(e){status='uncertain';console.error(e);}
     entry.status=status;
     journal=journal.slice(-500);await browser.storage.local.set({journal});
    }
   }catch(e){console.error('AutoPrint attachment processing failed',e);}
  }
  list=list.id?await browser.messages.continueList(list.id):null;
 }while(list);
}
browser.messages.onNewMailReceived.addListener((folder,list)=>{chain=chain.then(()=>processMail(folder,list)).catch(console.error);});

async function recover(s){
 const pending=(await browser.storage.local.get('pending')).pending||{};
 for(const [key,p] of Object.entries(pending).slice(0,20)){
  try{const m=await browser.messages.get(p.messageId);if(!m.folder||!allowed(m.folder,m,s))continue;
   const a=(await browser.messages.listAttachments(m.id)).find(x=>x.partName===p.partName);if(!a||!eligible(a,s))continue;
   const f=await browser.messages.getAttachmentFile(m.id,p.partName);if(!f.size||f.size>s.maxBytes)continue;
   const bytes=new Uint8Array(await f.arrayBuffer());const hash=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',bytes)),x=>x.toString(16).padStart(2,'0')).join('');if(hash!==p.hash)continue;
   await transfer(bytes,hash,p.name);delete pending[key];await browser.storage.local.set({pending});
  }catch(e){console.error('Recovery:',e);}
 }
}
async function pump(){const s={...defaults,...(await browser.storage.local.get('settings')).settings};if(!s.enabled)return;if(s.accountId&&s.senders.length)await recover(s);await drainPending();}
async function drainPending(){for(let i=0;i<20;i++){const r=await drainQueue();if(!['submitted','uncertain','failed'].includes(r.status))break;}}
browser.alarms.create('queue',{periodInMinutes:1});
browser.alarms.onAlarm.addListener(a=>{if(a.name==='queue')chain=chain.then(pump).catch(console.error);});

browser.runtime.onMessage.addListener(msg=>{if(!['inspect','requeue','configure','test-print','process-queue'].includes(msg?.op))return;const task=chain.then(()=>msg.op==='process-queue'?drainQueue():nativeSession(send=>send({op:msg.op,id:msg.id,storageMiB:msg.storageMiB,retentionDays:msg.retentionDays,dispatch:msg.op==='test-print'})));chain=task.catch(console.error);return task;});
