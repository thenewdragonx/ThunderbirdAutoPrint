const defaults = {enabled:true, accountId:'', senders:[], formats:["pdf", "jpeg", "png", "tiff", "txt", "bmp", "rtf", "doc", "docx", "xls", "xlsx", "ppt", "pptx", "odt", "ods", "odp", "csv"], deduplicate:true,retry:true,ignoreInline:true,maxBytes:10*1024*1024};
function senderAddress(s){const m=String(s||'').trim().match(/<([^<>]+)>$/);return (m?m[1]:String(s||'')).trim().toLowerCase();}
function eligible(a,s){const ext=(a.name||'').includes('.')?(a.name||'').split('.').pop().toLowerCase():'';const type=({jpg:'jpeg',tif:'tiff'})[ext]||ext;return s.formats.includes(type)&&a.size>0&&a.size<=s.maxBytes&&(!s.ignoreInline||(!a.contentId&&!/^inline/i.test(a.contentDisposition||'')));}
function allowed(folder,m,s){return s.enabled&&!!s.accountId&&folder.accountId===s.accountId&&(folder.specialUse||[]).includes('inbox')&&s.senders.includes(senderAddress(m.author));}
if(typeof module!=='undefined')module.exports={defaults,eligible,allowed,senderAddress};
