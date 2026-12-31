// Render the web dashboard and charts.
#pragma once
static const char site[] PROGMEM=R"DPF(<!doctype html><html lang="pl"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>DPF • CFFB</title><style>
*{box-sizing:border-box}body{background:#0b141a;color:#ecf6fb;font:15px/1.5 system-ui;margin:0 auto;max-width:900px;padding:20px}header{display:flex;align-items:center;justify-content:space-between}h1{font-size:23px;margin:6px 0}h2{font-size:18px;margin:0 0 12px}section{border:1px solid #2c4350;background:#11232c;padding:16px;border-radius:15px;margin:16px 0}p,label,small{color:#b4cad3}b,strong,output{color:#66e8cf}input,button,select{font:inherit;border:1px solid #365563;color:#fff;background:#142f3d;max-width:100%;border-radius:8px;padding:10px}button{background:#6ce4d0;color:#092227;font-weight:650;cursor:pointer;margin:8px 0}button:disabled{opacity:.5}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(125px,1fr));gap:10px}.grid input{display:block;width:100%}.scroll{overflow:auto}table{border-collapse:collapse;white-space:nowrap;width:100%;font-variant-numeric:tabular-nums}th,td{text-align:right;padding:8px;border-bottom:1px solid #2c4350}th{color:#a7c3d1;font-size:12px}canvas{width:100%;height:auto;display:block;margin:10px 0;background:#0a1922;border-radius:10px}output{display:block;overflow-wrap:anywhere}select{width:100%}#msg{color:#ffc579}footer{text-align:center;color:#82a2b3}
</style><header><h1>DPF <b>/</b> CFFB</h1><div>Waveshare 29667 · 0.18</div></header>
<p data-en="Parked mode · OBD readings paused. Tap Resume readings on the device to return.">Tryb postojowy · Odczyty OBD wstrzymane. Dotknij Wróć na urządzeniu, żeby wrócić do pomiarów.</p><output id="msg"></output>
<section><h2 data-en="Recent events">Ostatnie zdarzenia</h2><p id="avg"></p><div class="scroll"><table><thead><tr><th data-en="No.">Nr</th><th data-en="Result">Wynik</th><th>km</th><th>min:s</th><th data-en="Peak g">Maks. g</th><th data-en="Final g">Koniec g</th><th data-en="Peak °C">Maks. °C</th></tr></thead><tbody id="events"></tbody></table></div><small data-en="Averages include only cycles with an observed start and distance reset. Regeneration detection is an estimate.">Średnie obejmują tylko zaobserwowany start i reset licznika. Rozpoznanie regeneracji jest szacunkowe.</small></section>
<section><h2 data-en="microSD logs">Logi microSD</h2><select id="files" aria-label="Log"></select><button id="save" data-en="Download CSV">Pobierz CSV</button> <button id="plot" data-en="Plot chart">Rysuj wykres</button>
<output id="note"></output><select id="metric" aria-label="Parametr"><option value="2211B2" data-en="DPF inlet temperature · °C">Temperatura przed DPF · °C</option><option value="2210F9" data-en="DPF outlet temperature · °C">Temperatura za DPF · °C</option><option value="22114F" data-en="Calculated soot · g">Sadza obliczona · g</option><option value="22114E" data-en="Measured soot · g">Sadza zmierzona · g</option><option value="2214F5" data-en="Differential pressure · hPa">Ciśnienie różnicowe · hPa</option><option value="22163B" data-en="Post-injection 2 · RAW">Dotrysk 2 · RAW</option></select>
<canvas id="chart" width="720" height="320"></canvas><small data-en="Minutes since the first reading. Gaps over 60 seconds and new sessions break the line.">Czas w minutach od pierwszego odczytu. Przerwy powyżej 60 s i nowe sesje rozdzielają linie.</small></section>
<section><h2 data-en="Monitor settings">Ustawienia monitora</h2>
<label for="lang">Język / Language</label>
<select id="lang" disabled><option value="pl">Polski</option><option value="en">English</option></select>
<output id="langError"></output><form id="settings"><div class="grid" id="fields"></div><p data-en="Full scale sets the estimated 100% level and forecast target. The return temperature must be below the hot DPF threshold.">Pełna skala określa szacowane 100% i cel prognozy. To własne ustawienie monitora. Próg powrotu musi być niższy od progu temperatury.</p><label for="csvMode" data-en="microSD logging">Zapis logów na microSD</label><select id="csvMode"><option value="0" data-en="Off (default)">Wyłączony (domyślnie)</option><option value="1" data-en="CSV test logs">Logi testowe CSV</option><option value="2" data-en="CSV test logs + full RAW data (large files)">Logi testowe CSV + pełny RAW (duże pliki)</option></select>
<p data-en="This app is in testing. Logs help the developer improve regeneration detection. They stay on the card until you choose to share them. Event history works with logging off.">Aplikacja jest w fazie testów. Logi pomagają twórcy dopracować wykrywanie wypalania. Pozostają na karcie. Udostępniasz je samodzielnie. Historia zdarzeń działa również bez CSV.</p><label hidden><input id="audio" type="checkbox"> <span data-en="Sound alerts">Sygnały dźwiękowe</span></label><br><button data-en="Save settings">Zapisz ustawienia</button><output id="result"></output></form></section>
<section><h2 data-en="OTA update">Aktualizacja OTA</h2><p id="desc" data-en="Choose a trusted Waveshare 29667 application BIN (APP). Keep power connected. Before confirming, compare the full SHA-256 on the device with the release checksum.">Wybierz zaufany BIN aplikacji dla Waveshare 29667 (APP). Zapewnij stałe zasilanie. Przed zatwierdzeniem porównaj pełną sumę SHA-256 na ekranie z plikiem wydania.</p><input type="file" id="bin" accept=".bin"><button id="upload" data-en="Upload BIN">Prześlij BIN</button><output id="ota"></output></section>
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
 const col=csv.split(/\r?\n/,1)[0].split(';').indexOf(key);
 for(const row of csv.split(/\r?\n/)){
   let [ms,start,,pid,,value,st]=row.split(';');
   if(col>=3){value=row.split(';')[col];if(!value)continue;pid=key;st='OK'}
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
 $('upload').onclick=async()=>{let file=$('bin').files[0];if(!file)return;
 $('upload').disabled=true;$('ota').textContent=tr('Przesyłanie…','Uploading…');let fd=new FormData();fd.append('bin',file);
 try{$('ota').textContent=await(await api('/ota',fd)).text()}catch(e){$('ota').textContent=e.message;$('upload').disabled=false}};
 const namesCSV=(await(await api('/logs')).text()).split('\n').filter(Boolean);
 for(const n of namesCSV)$('files').add(new Option(n,n));
 if(!namesCSV.length)$('note').textContent=tr('Brak logów na karcie','No logs on the card')
}
$('metric').onchange=draw;
$('files').onchange=()=>{csv='';draw()};
for(const id of ['save','plot'])$(id).onclick=async()=>{let name=$('files').value;if(!name)return;
 $('note').textContent=tr('Odczyt…','Reading…');try{let blob=await(await api('/file?name='+encodeURIComponent(name))).blob();
 if(id==='plot'){csv=await blob.text();draw()}else{let a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(a.href),30000);$('note').textContent=tr('Pobrano ','Downloaded ')+name}}
 catch(e){$('note').textContent=e.message}};
init().catch(e=>$('msg').textContent=e.message);
</script></html>)DPF";
