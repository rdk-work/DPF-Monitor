// Interfejs przeglądarkowy panelu i wykresów.
#pragma once
static const char site[] PROGMEM=R"DPF(<!doctype html><html lang="pl"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>DPF • CFFB</title><style>
*{box-sizing:border-box}body{background:#0b141a;color:#ecf6fb;font:15px/1.5 system-ui;margin:0 auto;max-width:900px;padding:20px}header{display:flex;align-items:center;justify-content:space-between}h1{font-size:23px;margin:6px 0}h2{font-size:18px;margin:0 0 12px}section{border:1px solid #2c4350;background:#11232c;padding:16px;border-radius:15px;margin:16px 0}p,label,small{color:#b4cad3}b,strong,output{color:#66e8cf}input,button,select{font:inherit;border:1px solid #365563;color:#fff;background:#142f3d;max-width:100%;border-radius:8px;padding:10px}button{background:#6ce4d0;color:#092227;font-weight:650;cursor:pointer;margin:8px 0}button:disabled{opacity:.5}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(125px,1fr));gap:10px}.grid input{display:block;width:100%}.scroll{overflow:auto}table{border-collapse:collapse;white-space:nowrap;width:100%;font-variant-numeric:tabular-nums}th,td{text-align:right;padding:8px;border-bottom:1px solid #2c4350}th{color:#a7c3d1;font-size:12px}canvas{width:100%;height:auto;display:block;margin:10px 0;background:#0a1922;border-radius:10px}output{display:block;overflow-wrap:anywhere}select{width:100%}#msg{color:#ffc579}footer{text-align:center;color:#82a2b3}
</style><header><h1>DPF <b>/</b> CFFB</h1><small>Waveshare 29667 · 0.17</small></header>
<p>Tryb postojowy · Odczyty OBD wstrzymane. Dotknij Wróć na urządzeniu, żeby wrócić do pomiarów.</p><output id="msg"></output>
<section><h2>Ostatnie zdarzenia</h2><p id="avg"></p><div class="scroll"><table><thead><tr><th>Nr</th><th>Wynik</th><th>km</th><th>min:s</th><th>Maks. g</th><th>Koniec g</th><th>Maks. °C</th></tr></thead><tbody id="events"></tbody></table></div><small>Średnie obejmują tylko zaobserwowany start i reset licznika. Rozpoznanie regeneracji jest szacunkowe.</small></section>
<section><h2>Logi microSD</h2><select id="files" aria-label="Log"></select><button id="save">Pobierz CSV</button> <button id="plot">Rysuj wykres</button>
<output id="note"></output><select id="metric" aria-label="Parametr"><option value="2211B2">Temperatura przed DPF · °C</option><option value="2210F9">Temperatura za DPF · °C</option><option value="22114F">Sadza obliczona · g</option><option value="22114E">Sadza zmierzona · g</option><option value="2214F5">Ciśnienie różnicowe · hPa</option><option value="22163B">Dotrysk 2 · RAW</option></select>
<canvas id="chart" width="720" height="320"></canvas><small>Czas w minutach od pierwszego odczytu. Przerwy powyżej 60 s i nowe sesje rozdzielają linie.</small></section>
<section><h2>Ustawienia monitora</h2>
<form id="settings"><div class="grid" id="fields"></div><p>Pełna skala określa szacowane 100% i cel prognozy. To własne ustawienie monitora. Próg powrotu musi być niższy od progu temperatury.</p><label for="csvMode">Zapis logów na microSD</label><select id="csvMode"><option value="0">Wyłączony (domyślnie)</option><option value="1">Logi testowe CSV</option><option value="2">Logi testowe CSV + pełny RAW (duże pliki)</option></select>
<p>Aplikacja jest w fazie testów. Logi pomagają twórcy dopracować wykrywanie wypalania. Pozostają na karcie. Udostępniasz je samodzielnie. Historia zdarzeń działa również bez CSV.</p><label hidden><input id="audio" type="checkbox"> Sygnały dźwiękowe</label><br><button>Zapisz ustawienia</button><output id="result"></output></form></section>
<section><h2>Aktualizacja OTA</h2><p id="desc">Wybierz zaufany BIN aplikacji dla Waveshare 29667 (APP). Zapewnij stałe zasilanie. Przed zatwierdzeniem porównaj pełną sumę SHA-256 na ekranie z plikiem wydania.</p><input type="file" id="bin" accept=".bin"><button id="upload">Prześlij BIN</button><output id="ota"></output></section>
<footer>DPF Monitor · Połączenie lokalne</footer><script>
const $=id=>document.getElementById(id);
let token='',csv='';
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
 if(!arr.length){$('note').textContent='Brak próbek';return}
 $('note').textContent=arr.length+' próbek · min '+lo+' · maks. '+hi;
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
 const done=info.events.filter(e=>e[1]==='Reset km');
 const avg=i=>Math.round(done.reduce((v,e)=>v+e[i],0)/done.length);
 $('avg').textContent=!info.events.length?'Brak zdarzeń':done.length?'Średnio '+avg(2)+' km i '+(avg(3)/60).toFixed(1)+' min · cykle '+done.length:'Brak pełnych obserwacji';
 for(const e of info.events){let tr=$('events').insertRow();e.forEach((v,i)=>tr.insertCell().textContent=v<0?'—':i===3?Math.floor(v/60)+':'+String(v%60).padStart(2,'0'):i===4||i===5?(v/100).toFixed(2):v)}
 const names=['Ostrzeżenie (g)','Pełna skala (g)','Gorący DPF (°C)','Powrót (°C)','Jasność (%)'];
 names.forEach((v,i)=>{const label=document.createElement('label'),x=document.createElement('input');label.textContent=v;
 Object.assign(x,{type:'number',id:'v'+i,required:true,min:[5,5.1,201,200,10][i],max:[49.9,50,800,799,100][i],step:i<2?0.1:1,value:info.values[i]/(i<2?10:1)});
 label.append(x);$('fields').append(label)});
 $('csvMode').value=[1,2].includes(info.values[6])?info.values[6]:0;
 $('audio').checked=!!info.values[5];
 $('settings').onsubmit=async ev=>{ev.preventDefault();const p=new URLSearchParams();
 names.forEach((_,i)=>p.set(i,Math.round($('v'+i).value*(i<2?10:1))));p.set(5,+$('audio').checked);p.set(6,$('csvMode').value);
 try{$('result').textContent=await(await api('/settings',p)).text()}catch(e){$('result').textContent=e.message}};
 if(!info.ota){$('desc').textContent='Brak zgodnej partycji OTA. Użyj USB.';$('upload').disabled=true}
 $('upload').onclick=async()=>{let file=$('bin').files[0];if(!file)return;
 $('upload').disabled=true;$('ota').textContent='Przesyłanie…';let fd=new FormData();fd.append('bin',file);
 try{$('ota').textContent=await(await api('/ota',fd)).text()}catch(e){$('ota').textContent=e.message;$('upload').disabled=false}};
 const namesCSV=(await(await api('/logs')).text()).split('\n').filter(Boolean);
 for(const n of namesCSV)$('files').add(new Option(n,n));
 if(!namesCSV.length)$('note').textContent='Brak logów na karcie'
}
$('metric').onchange=draw;
$('files').onchange=()=>{csv='';draw()};
for(const id of ['save','plot'])$(id).onclick=async()=>{let name=$('files').value;if(!name)return;
 $('note').textContent='Odczyt…';try{let blob=await(await api('/file?name='+encodeURIComponent(name))).blob();
 if(id==='plot'){csv=await blob.text();draw()}else{let a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(a.href),30000);$('note').textContent='Pobrano '+name}}
 catch(e){$('note').textContent=e.message}};
init().catch(e=>$('msg').textContent=e.message);
</script></html>)DPF";
