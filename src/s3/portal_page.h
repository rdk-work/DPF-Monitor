// Render the web dashboard and charts.
#pragma once
static const char site[] PROGMEM=R"DPF(<!doctype html><html lang="pl"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>DPF Monitor · Wi-Fi</title>
<style>
*{box-sizing:border-box}
:root{color-scheme:dark;--mint:#71ead0;--muted:#a9bfcc;--edge:#29404c}
body{background:#09141c;color:#edf6fb;font:15px/1.5 system-ui;margin:0 auto;max-width:900px;padding:24px 16px}
header,.row{display:flex;align-items:center;justify-content:space-between;gap:12px}
h1,h2,p{margin:0}h1{font-size:23px;letter-spacing:-.7px}h2{font-size:19px}
header small{font-variant-numeric:tabular-nums}b,output,#avg{color:var(--mint)}
p,small,label,footer{color:var(--muted)}small,footer{font-size:13px}
.status{margin:12px 0 18px;font-size:14px}.status:before{content:"";display:inline-block;width:8px;height:8px;border-radius:50%;background:#ffc579;margin-right:8px}
nav{display:flex;overflow:auto;gap:6px;padding:4px;background:#10232e;border-radius:14px}
nav button{background:transparent;color:var(--muted);flex:1;white-space:nowrap;border:none}
nav button[aria-pressed=true]{color:#052c28;background:var(--mint)}
section{border:1px solid var(--edge);background:#10212c;padding:clamp(14px,3vw,24px);border-radius:16px;margin:16px 0}
section>*+*,form>*+*{margin-top:14px}small,output,select,canvas,label{display:block}
input,button,select{font:inherit;border:1px solid #385464;color:#fff;background:#0c1a23;max-width:100%;border-radius:10px;padding:10px}
button{background:var(--mint);color:#082129;font-weight:650;cursor:pointer;min-height:44px}
button:disabled{opacity:.5;cursor:default}button:focus-visible,select:focus-visible,input:focus-visible{outline:2px solid #ffd08b}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(130px,1fr));gap:14px}
.grid input,select{width:100%}.grid input{margin-top:5px}
.scroll{overflow:auto}table{border-collapse:collapse;white-space:nowrap;width:100%;font-variant-numeric:tabular-nums}
th,td{text-align:right;padding:8px;border-bottom:1px solid var(--edge)}th{color:var(--muted);font-size:12px}
canvas{width:100%;height:auto;background:#091921;border-radius:10px}
output{overflow-wrap:anywhere}#msg,.warn{color:#ffc579}footer{text-align:center}
.row{padding:10px 0;border-bottom:1px solid var(--edge)}.row span:last-child{text-align:right;overflow-wrap:anywhere;max-width:60%;font-variant-numeric:tabular-nums}
#avg{font-size:17px;font-weight:600}#plot,#latest{background:#183846;color:var(--mint)}
[hidden],output:empty{display:none}
@media(max-width:480px){body{padding:16px 10px}nav{gap:0}nav button{font-size:13px;padding:8px 4px}h1{font-size:20px}header small{font-size:12px}}
</style>
<header><h1>DPF <b>Monitor</b></h1><small>Waveshare · 0.31 TEST</small></header>
<p class="status" data-en="OBD paused. Tap Resume on the display to continue.">Odczyty OBD wstrzymane. Aby wznowić, dotknij „Wróć” na urządzeniu.</p>
<nav>
<button data-page="main" aria-pressed="true" data-en="Overview">Przegląd</button>
<button data-page="logs" aria-pressed="false" data-en="Files">Pliki</button>
<button data-page="settings" aria-pressed="false" data-en="Settings">Ustawienia</button>
<button data-page="ota" aria-pressed="false" data-en="Update">Aktualizacja</button>
</nav>
<output id="msg" role="alert"></output>
<section data-panel="main"><h2 data-en="Last scan">Ostatni skan</h2>
<p id="scanInfo" data-en="No saved report">Brak zapisanego raportu</p>
<div id="codes"></div>
<button id="latest" hidden data-en="Download scan CSV">Pobierz raport CSV</button><output id="downloadNote"></output></section>
<section data-panel="main"><h2 data-en="Regeneration history">Historia regeneracji</h2><p id="avg"></p><div class="scroll"><table><thead><tr><th data-en="No.">Nr</th><th data-en="Result">Wynik</th><th>km</th><th>min:s</th><th data-en="Peak g">Maks. g</th><th data-en="Final g">Koniec g</th><th data-en="Peak °C">Maks. °C</th></tr></thead><tbody id="events"></tbody></table></div><small data-en="Averages include only cycles with an observed start and distance reset. Regeneration detection is an estimate.">Średnie obejmują tylko zaobserwowany start i reset licznika. Rozpoznanie regeneracji jest szacunkowe.</small></section>
<section hidden data-panel="logs"><h2 data-en="Logs and reports">Logi i raporty</h2><small data-en="Newest file numbers first. Legacy files follow in unknown order.">Najnowsze numery na górze. Starsze pliki bez ustalonej kolejności są na końcu.</small>
<select id="type" aria-label="Filtr / Filter"><option value="" data-en="All types">Wszystkie typy</option><option>REG</option><option>DPF</option><option>ECU</option><option>TRP</option><option>DTC</option></select>
<select disabled id="files" aria-label="Log"></select><button disabled id="save" data-en="Download CSV">Pobierz CSV</button> <button disabled id="plot" data-en="Plot chart">Rysuj wykres</button>
<button id="preview" hidden data-en="Preview report">Pokaż raport</button>
<output id="reportInfo"></output><div id="archive" hidden></div>
<output id="note"></output><div id="graph" hidden><select id="metric" aria-label="Parametr"><option value="2211B2" data-en="DPF inlet temperature · °C">Temperatura przed DPF · °C</option><option value="2210F9" data-en="DPF outlet temperature · °C">Temperatura za DPF · °C</option><option value="22114F" data-en="Calculated soot · g">Sadza obliczona · g</option><option value="22114E" data-en="Measured soot · g">Sadza zmierzona · g</option><option value="2214F5" data-en="Differential pressure · hPa">Ciśnienie różnicowe · hPa</option><option value="22163B" data-en="Post-injection 2 · RAW">Dotrysk 2 · RAW</option><option value="0104" data-en="Engine load · %">Obciążenie silnika · %</option>
<option value="010C" data-en="Engine speed · rpm">Obroty silnika · obr/min</option>
<option value="0105" data-en="Coolant temperature · °C">Temperatura płynu · °C</option>
<option value="2211BE" data-en="Oil temperature · °C">Temperatura oleju · °C</option>
<option value="22105E" data-en="Battery voltage · V">Napięcie akumulatora · V</option></select>
<canvas id="chart" width="720" height="320"></canvas><small data-en="Minutes since the first reading. Gaps over 60 seconds and new sessions break the line.">Czas w minutach od pierwszego odczytu. Przerwy powyżej 60 s i nowe sesje rozdzielają linie.</small></div></section>
<section hidden data-panel="settings"><h2 data-en="Monitor settings">Ustawienia monitora</h2>
<label for="lang">Język / Language</label>
<select id="lang" disabled><option value="pl">Polski</option><option value="en">English</option></select>
<output id="langError"></output><form id="settings"><div class="grid" id="fields"></div><p data-en="Full scale sets the estimated 100% level and forecast target. The return temperature must be below the hot DPF threshold.">Pełna skala określa szacowane 100% i cel prognozy. To własne ustawienie monitora. Próg powrotu musi być niższy od progu temperatury.</p><label for="csvMode" data-en="microSD logging">Zapis logów na microSD</label><select id="csvMode"><option value="0" data-en="Off (default)">Wyłączony (domyślnie)</option><option value="1" data-en="CSV test logs">Logi testowe CSV</option><option value="2" data-en="CSV test logs + full RAW data (large files)">Logi testowe CSV + pełny RAW (duże pliki)</option></select>
<p data-en="This app is in testing. Logs help the developer improve regeneration detection. They stay on the card until you choose to share them. Event history works with logging off.">Aplikacja jest w fazie testów. Logi pomagają twórcy dopracować wykrywanie wypalania. Pozostają na karcie. Udostępniasz je samodzielnie. Historia zdarzeń działa również bez CSV.</p><label hidden><input id="audio" type="checkbox"> <span data-en="Sound alerts">Sygnały dźwiękowe</span></label><br><button data-en="Save settings">Zapisz ustawienia</button><output id="result"></output></form></section>
<section hidden data-panel="ota"><h2 data-en="OTA update">Aktualizacja OTA</h2><p id="desc" data-en="Choose a trusted Waveshare 29667 application BIN (APP). Keep power connected. Before confirming, compare the full SHA-256 on the device with the release checksum.">Wybierz zaufany BIN aplikacji dla Waveshare 29667 (APP). Zapewnij stałe zasilanie. Przed zatwierdzeniem porównaj pełną sumę SHA-256 na ekranie z plikiem wydania.</p><input type="file" id="bin" accept=".bin"><button disabled id="upload" data-en="Upload BIN">Prześlij BIN</button><output id="ota"></output></section>
<footer data-en="DPF Monitor · Local connection">DPF Monitor · Połączenie lokalne</footer><script>
const $=id=>document.getElementById(id);
let token='',csv='',english=false;
const tr=(pl,en)=>english?en:pl;
async function api(url,body){
 const r=await fetch(url,{headers:{'X-DPF':token},method:body?'POST':'GET',body});
 if(!r.ok)throw Error(await r.text());return r
}
function draw(){
 const ctx=$('chart').getContext('2d'),key=$('metric').value,arr=[];
 ctx.clearRect(0,0,720,320);
 let lo=Infinity,hi=-Infinity;
 const lines=csv.split(/\r?\n/),col=lines[0].split(';').indexOf(key);
 for(const row of lines){
   const fields=row.split(';');
   let [ms,start,,pid,,value,st]=fields;
   if(col>=3){value=fields[col];if(!value)continue;pid=key;st='OK'}
   if(st!=='OK'||pid!==key)continue;
   let y=parseFloat(value.replace(/^U /,'').replace(',','.'));
   if(!Number.isFinite(y)||!Number.isFinite(+ms))continue;
   arr.push([+ms,y,start]);lo=Math.min(lo,y);hi=Math.max(hi,y)
 }
 if(!arr.length){$('note').textContent=tr('Brak próbek','No samples');return}
 $('note').textContent=arr.length+tr(' próbek · min ',' samples · min ')+lo+tr(' · maks. ',' · max ')+hi;
 let t0=arr[0][0],span=Math.max(1,arr[arr.length-1][0]-t0);
 if(hi===lo){lo--;hi++}
 ctx.font='19px system-ui';ctx.fillStyle='#bad0db';ctx.strokeStyle='#28414e';ctx.lineWidth=1;
 for(let i=0;i<5;i++){let y=20+i*62;ctx.fillText(+(hi-(hi-lo)*i/4).toFixed(2),6,y+6);ctx.beginPath();ctx.moveTo(84,y);ctx.lineTo(696,y);ctx.stroke();ctx.fillText(Math.round(span*i/240000),80+i*147,303)}
 ctx.strokeStyle='#73ebd5';ctx.fillStyle='#73ebd5';ctx.lineWidth=2;ctx.beginPath();
 arr.forEach(([t,y,s],i)=>{let x=84+(t-t0)*612/span,h=20+(hi-y)*248/(hi-lo);
 if(!i||s!==arr[i-1][2]||t-arr[i-1][0]>60000)ctx.moveTo(x,h);else ctx.lineTo(x,h);
 ctx.fillRect(x-1,h-1,3,3)});ctx.stroke()
}
for(const tab of document.querySelectorAll('nav button')){
 tab.onclick=()=>{
  for(const other of document.querySelectorAll('nav button'))other.setAttribute('aria-pressed',String(other===tab));
  for(const panel of document.querySelectorAll('[data-panel]'))panel.hidden=panel.dataset.panel!==tab.dataset.page;
 };
}
function showReport(text,archive=false){
 const target=$(archive?'archive':'codes');
 target.replaceChildren();
 target.hidden=false;
 const lines=text.trim().split(/\r?\n/);
 if(lines.shift().replace(/;session$/,'')!=='uptime_ms;service;result;rx;code;flags;nrc;value')throw Error(tr('Nieznany format raportu','Unknown report format'));
 const rows=lines.map(line=>line.split(';'));
 const groups={stored:tr('Zapisane','Stored'),pending:tr('Oczekujące','Pending'),permanent:tr('Permanentne','Permanent'),
  uds_engine:tr('Silnik UDS','Engine UDS')+' · 7E0',uds_gear:tr('Skrzynia UDS','Gearbox UDS')+' · 7E1'};
 const incomplete=rows.some(r=>r[1]==='scan_failure'&&r[2]!=='none');
 $(archive?'reportInfo':'scanInfo').textContent=incomplete?tr('Skan przerwany · wyniki częściowe','Scan interrupted · partial results'):tr('Zapisany raport OBD-II + UDS','Saved OBD-II + UDS report');
 function item(name,value,warn=false){
  const row=document.createElement('div');row.className='row';
  for(const text of [name,value]){const span=document.createElement('span');span.textContent=text;row.append(span)}
  if(warn)row.lastChild.className='warn';
  target.append(row)
 }
 const mil=rows.find(r=>r[1]==='mil_byte'&&r[2]==='OK');
 item('Check Engine',mil?(+mil[7]&128?'ON':'OFF'):'N/D',mil&&(+mil[7]&128));
 for(const [key,name] of Object.entries(groups)){
  const entries=rows.filter(r=>r[1]===key),ok=entries.length&&entries.every(r=>r[2]==='OK');
  const codes=entries.filter(r=>r[4]).map(r=>r[4].replace(/^0x/,'')+(r[5]?' · 0x'+r[5]:' · '+r[3]));
  item(name,ok?(codes.join(', ')||'0'):entries[0]?.[2]==='SKIPPED'?'—':'N/D',ok&&codes.length);
 }
}
async function init(){
 const info=await (await api('/info')).json();token=info.token;
 english=info.english;
 if(english){
   document.documentElement.lang='en';
   document.querySelectorAll('[data-en]').forEach(el=>el.textContent=el.dataset.en);
   $('metric').setAttribute('aria-label','Metric');
 }
 const lang=$('lang');
 lang.value=english?'en':'pl';lang.disabled=false;
 lang.onchange=async()=>{
   lang.disabled=true;
   try{await api('/language',new URLSearchParams({lang:lang.value}));location.reload()}
   catch(e){lang.value=english?'en':'pl';lang.disabled=false;$('langError').textContent=e.message}
 };
 const results={'Reset km':'Distance reset','W toku':'In progress','Przerwa?':'Interrupted?','Brak danych':'No data','Fragment':'Partial'};
 const done=info.events.filter(e=>e[1]==='Reset km');
 const avg=i=>Math.round(done.reduce((v,e)=>v+e[i],0)/done.length);
 $('avg').textContent=!info.events.length?tr('Brak zdarzeń','No events'):done.length?tr('Średnio ','Average ')+avg(2)+tr(' km i ',' km and ')+(avg(3)/60).toFixed(1)+tr(' min · cykle ',' min · cycles ')+done.length:tr('Brak pełnych obserwacji','No complete cycles');
 for(const e of info.events){let tr=$('events').insertRow();e.forEach((v,i)=>tr.insertCell().textContent=i===1&&english?(results[v]||v):v<0?'—':i===3?Math.floor(v/60)+':'+String(v%60).padStart(2,'0'):i===4||i===5?(v/100).toFixed(2):v)}
 const names=[tr('Ostrzeżenie (g)','Warning (g)'),tr('Pełna skala (g)','Full scale (g)'),tr('Gorący DPF (°C)','Hot DPF (°C)'),tr('Powrót (°C)','Return (°C)'),tr('Jasność (%)','Brightness (%)')];
 names.forEach((v,i)=>{const label=document.createElement('label'),x=document.createElement('input');label.textContent=v;
 Object.assign(x,{type:'number',id:'v'+i,required:true,min:[5,5.1,201,200,10][i],max:[49.9,50,800,799,100][i],step:i<2?0.1:1,value:info.values[i]/(i<2?10:1)});
 label.append(x);$('fields').append(label)});
 $('csvMode').value=[1,2].includes(info.values[6])?info.values[6]:0;
 $('audio').checked=!!info.values[5];
 $('settings').onsubmit=async ev=>{ev.preventDefault();const p=new URLSearchParams();
 names.forEach((_,i)=>p.set(i,Math.round($('v'+i).value*(i<2?10:1))));p.set(5,+$('audio').checked);p.set(6,$('csvMode').value);
 try{$('result').textContent=await(await api('/settings',p)).text()}catch(e){$('result').textContent=e.message}};
 if(!info.ota){$('desc').textContent=tr('Brak zgodnej partycji OTA. Użyj USB.','No compatible OTA partition. Use USB.');$('upload').disabled=true}
 $('bin').disabled=!info.ota;
 $('bin').onchange=()=>{$('upload').disabled=!info.ota||!$('bin').files.length};
 $('upload').onclick=async()=>{let file=$('bin').files[0];if(!file)return;
 $('upload').disabled=true;$('ota').textContent=tr('Przesyłanie…','Uploading…');let fd=new FormData();fd.append('bin',file);
 try{$('ota').textContent=await(await api('/ota',fd)).text()}catch(e){$('ota').textContent=e.message;$('upload').disabled=false}};
 let listing;
 try{listing=(await(await api('/logs')).text()).split(/\r?\n/).filter(Boolean)}
 catch(e){$('note').textContent=$('scanInfo').textContent=e.message;return}
 const files=listing.map(line=>{
   const [name,size,serial]=line.split(';'),base=name.split('/').pop();
   return {name,base,size:+size,serial:+serial||0}
 }).sort((a,b)=>b.serial-a.serial);
 function refresh(){
   const picker=$('files'),type=$('type').value;
   picker.replaceChildren();
   for(const f of files){
     if(type&&!f.base.startsWith(type+'_'))continue;
     const label=f.name==='DTC_LAST.csv'?tr('Ostatni skan','Last scan'):f.name;
     const size=f.size>=1048576?(f.size/1048576).toFixed(2)+' MiB':f.size>=1024?(f.size/1024).toFixed(1)+' KiB':f.size+' B';
     picker.add(new Option(label+' · '+size,f.name))
   }
   picker.disabled=$('save').disabled=!picker.options.length;
   picker.onchange();
   if(picker.disabled)$('note').textContent=tr('Brak plików','No files')
 }
 $('type').onchange=refresh;
 refresh();
 if(files.some(f=>f.name==='DTC_LAST.csv')){
  $('latest').hidden=false;
  $('latest').onclick=()=>download('DTC_LAST.csv','downloadNote',false);
  try{showReport(await(await api('/file?name=DTC_LAST.csv')).text())}
  catch(e){$('scanInfo').textContent=e.message}
 }
}
$('metric').onchange=draw;
$('files').onchange=()=>{
 const name=$('files').value;
 $('archive').hidden=true;$('reportInfo').textContent='';
 $('preview').hidden=!name.split('/').pop().startsWith('DTC_');
 $('graph').hidden=$('plot').hidden=$('plot').disabled=!name||name.split('/').pop().startsWith('DTC_');
 csv='';$('chart').getContext('2d').clearRect(0,0,720,320);$('note').textContent=''
};
$('preview').onclick=async()=>{
 const name=$('files').value;
 $('reportInfo').textContent=tr('Odczyt…','Reading…');
 try{
   const text=await(await api('/file?name='+encodeURIComponent(name))).text();
   if(name===$('files').value)showReport(text,true)
 }catch(e){if(name===$('files').value)$('reportInfo').textContent=e.message}
};
for(const id of ['save','plot'])$(id).onclick=()=>download($('files').value,'note',id==='plot');
async function download(name,status,plot){
 if(!name)return;
 $(status).textContent=tr('Odczyt…','Reading…');try{let blob=await(await api('/file?name='+encodeURIComponent(name))).blob();
 if(plot){const data=await blob.text();if($('files').value===name){csv=data;draw()}}else{let a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download=name.split("/").pop();a.click();setTimeout(()=>URL.revokeObjectURL(a.href),30000);$(status).textContent=tr('Pobrano ','Downloaded ')+name}}
 catch(e){$(status).textContent=e.message}};
init().catch(e=>$('msg').textContent=e.message);
</script></html>)DPF";
