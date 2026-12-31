// rsa: single-page web UI served by rsa_web.cc
extern const char kRsaWebPage[];
const char kRsaWebPage[] = R"HTML(<!DOCTYPE html>
<html lang="uk"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Робік</title>
<style>
:root{--bg:#10141a;--card:#1a2029;--fg:#e8edf3;--mut:#8a96a6;--acc:#30d158;--blu:#0a84ff;--red:#ff453a}
*{box-sizing:border-box}body{margin:0;font:15px system-ui,sans-serif;background:var(--bg);color:var(--fg)}
header{padding:14px 16px;font-size:20px;font-weight:600;display:flex;justify-content:space-between;align-items:center}
header small{font-size:12px;color:var(--mut);font-weight:400}
main{max-width:640px;margin:auto;padding:0 10px 30px}
section{background:var(--card);border-radius:12px;padding:12px 14px;margin:10px 0}
h2{font-size:14px;text-transform:uppercase;letter-spacing:.05em;color:var(--mut);margin:0 0 10px}
.g{display:grid;grid-template-columns:auto 1fr;gap:4px 12px}.g span:nth-child(odd){color:var(--mut)}
.row{display:flex;align-items:center;gap:10px;margin:8px 0}.row label{flex:0 0 135px;color:var(--mut)}
.row input[type=range]{flex:1}.row output{width:34px;text-align:right}
input,select,button{font:inherit;color:var(--fg);background:#0d1117;border:1px solid #2c3440;border-radius:8px;padding:6px 8px}
input[type=number]{width:80px}input[type=text],input[type=password]{flex:1;min-width:0}
button{background:var(--blu);border:0;padding:8px 14px;cursor:pointer}button.sec{background:#2c3440}button.red{background:var(--red)}
.btns{display:flex;flex-wrap:wrap;gap:8px;margin-top:10px}
.meter{height:8px;background:#0d1117;border-radius:4px;overflow:hidden;flex:1}.meter div{height:100%;width:0;transition:width .3s}
pre{background:#0d1117;border-radius:8px;padding:8px;height:260px;overflow:auto;font-size:11px;white-space:pre-wrap;margin:0}
.note{font-size:12px;color:var(--mut);margin-top:6px}#msg{position:fixed;bottom:14px;left:50%;transform:translateX(-50%);background:#2c3440;padding:8px 14px;border-radius:8px;display:none}
progress{width:100%}
.eq{display:flex;justify-content:space-between;gap:4px;height:150px}.eq div{display:flex;flex-direction:column;align-items:center;flex:1;font-size:11px;color:var(--mut)}
.eq input{writing-mode:vertical-lr;direction:rtl;height:110px;width:26px}
.li{display:flex;align-items:center;gap:8px;padding:5px 0;border-bottom:1px solid #2c3440}.li span{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis}.li button{padding:4px 9px}
</style></head><body>
<header>🐸 Робік <small id="ver"></small></header>
<main>
<section><h2>Стан</h2><div class="g">
<span>Прошивка</span><span id="fwv">—</span><span>Стан</span><span id="state">—</span><span>Wi-Fi</span><span id="wifi">—</span>
<span>IP</span><span id="ip">—</span><span>Час роботи</span><span id="up">—</span>
<span>Пам'ять</span><span id="mem">—</span></div>
<div class="row"><label>Мікрофон</label><div class="meter"><div id="ml" style="background:var(--acc)"></div></div></div>
<div class="row"><label>Динамік</label><div class="meter"><div id="sl" style="background:var(--blu)"></div></div></div>
<div class="btns"><button onclick="setv('wake',1)">🎙 Розбудити</button></div></section>

<section><h2>Керування</h2>
<div class="row"><label>Гучність</label><input type="range" min="0" max="100" data-k="volume"><output></output></div>
<div class="row"><label>Нічний режим</label><input type="checkbox" id="night_on" onchange="busy.night=Date.now();setv('night_on',this.checked?1:0)"> <span id="night_now" class="note"></span></div>
<div class="row"><label>Ніч з / до</label><input type="time" id="night_from" onchange="busy.night=Date.now();setv('night_from',tmin(this.value))"> — <input type="time" id="night_to" onchange="busy.night=Date.now();setv('night_to',tmin(this.value))"></div>
<div class="row"><label>Гучність вдень</label><input type="range" min="0" max="100" data-k="vday"><output></output></div>
<div class="row"><label>Гучність вночі</label><input type="range" min="0" max="100" data-k="vnight"><output></output></div>
<div class="row"><label>Яскравість</label><input type="range" min="0" max="100" data-k="brightness"><output></output></div>
<div class="row"><label>Контраст</label><input type="range" min="0" max="100" step="5" data-k="contrast"><output></output></div>
<div class="row"><label>VCOM</label><input type="range" min="0" max="63" data-k="vcom"><output></output></div>
<div class="row"><label>Гама-крива</label><input type="range" min="1" max="4" data-k="gamma"><output></output></div>
<div class="row" id="mhzw" style="display:none"><label>Частота екрана</label><select id="mhz" onchange="setMhz(this.value)"><option value="40">40 МГц</option><option value="80">80 МГц</option></select></div>
<div class="row" id="herow" style="display:none"><label>Героїня</label><select id="hero" onchange="setv('heroine',this.value);busy.hero=Date.now()"></select></div>
</section>

<section><h2>Процесор</h2>
<div class="row"><label>Ядро 0</label><div class="meter"><div id="c0b" style="background:var(--acc)"></div></div><output id="c0"></output></div>
<div class="row"><label>Ядро 1</label><div class="meter"><div id="c1b" style="background:var(--acc)"></div></div><output id="c1"></output></div>
<table id="cput" style="width:100%;font-size:13px"></table>
<p class="hint">Відсотки за останні ~3 с. Ядро −1 = будь-яке. «Стек» — скільки слів стеку ще не використано (мало, &lt;200 — ризик).</p></section>

<section><h2>Діагностика ключового слова</h2>
<div class="g"><span>Слухає слово</span><span id="wk_on">—</span><span>Обробка звуку</span><span id="wk_fps">—</span>
<span>Почуто мовлення</span><span id="wk_sp">—</span><span>Впізнано слово</span><span id="wk_det">—</span></div>
<div class="note">Скажи «Alexa» 5 разів і глянь: якщо «Почуто мовлення» росте, а «Впізнано» ні — колонка тебе чує, але не впізнає слово (шум/завада в сигналі). Якщо «Почуто» не росте — звук до обробки не доходить. «Обробка» має бути ~31 кадр/с; 0 — обробка зависла. Також подивись на індикатор мікрофона в тиші: він має стояти майже на нулі.</div></section>

<section><h2>Заїкання звуку</h2>
<div class="g"><span>Розриви: мережа</span><span id="gnet">—</span><span>Розриви: процесор</span><span id="gcpu">—</span></div>
<div class="row"><label>Буфер, мс</label><input type="range" min="0" max="600" step="60" data-k="buf"><output></output></div>
<div class="row"><label>Перебивати «Alexa»</label><input type="checkbox" id="barge" onchange="setv('barge',this.checked?1:0)"></div>
<div class="btns"><button class="sec" onclick="setv('gapreset',1)">Скинути лічильники</button></div>
<div class="note">«Мережа» — звук не встиг прийти з сервера (допоможе більший буфер). «Процесор» — звук прийшов, але колонка не встигла його обробити (допоможе вимкнути «Перебивати», шумодав/АРП, другу модель). Буфер діє одразу; більший буфер = трохи пізніший початок відповіді.</div></section>

<section><h2>Мікрофон</h2>
<div class="row"><label>Чутливість, дБ</label><input type="range" min="0" max="24" data-k="mic_gain"><output></output></div>
<div class="row"><label>Приглушення під час відповіді (макс., від 66% гучності), дБ</label><input type="range" min="0" max="24" step="3" data-k="duck"><output></output></div>
<div class="row"><label>Поріг «Alexa», %</label><input type="range" min="0" max="95" step="5" data-k="wake_thr"><output></output></div>
<div class="row" id="m2w" style="display:none"><label>Другий мікрофон</label><input type="checkbox" id="m2" onchange="setMic2(this.checked?1:0)"></div>
<div class="row" id="hpfw" style="display:none"><label>Зріз низьких частот</label><select id="hpf" onchange="busy.hpf=Date.now();setv('hpf',this.value)"><option value="0">Вимкнено</option><option value="80">80 Гц</option><option value="120">120 Гц</option><option value="150">150 Гц</option><option value="200">200 Гц</option></select></div>
<div class="row"><label>Ехоподавлення</label><select id="aec" onchange="busy.aec=Date.now();setv('aec',this.value)"><option value="0">Вимкнене</option><option value="1">Увімкнене</option><option value="2">Коли Робік говорить</option></select></div>
<div class="row"><label>Шумодав</label><input type="checkbox" id="ns" onchange="setv('ns',this.checked?1:0)"></div>
<div class="row"><label>АРП</label><input type="checkbox" id="agc" onchange="setv('agc',this.checked?1:0)"></div>
<div class="note">Поріг: менше — чутливіше (але більше хибних спрацювань), 0 — стандарт моделі. Поріг і вимкнення діють одразу; увімкнення шумодава чи АРП перезавантажує колонку.</div></section>

<section><h2>Еквалайзер</h2>
<div id="eq" class="eq"></div>
<div class="btns"><button class="sec" onclick="eqPreset([0,0,0,0,0,0,0,0])">Рівно</button>
<button class="sec" onclick="eqPreset([6,5,3,0,0,0,0,0])">Бас</button>
<button class="sec" onclick="eqPreset([-3,-2,-2,0,2,4,3,0])">Голос</button>
<button class="sec" onclick="eqPreset([-6,-4,-2,0,0,0,0,0])">Менше басу</button></div>
<div class="note">Підсилення понад +6 дБ на гучності може хрипіти — краще прибирати зайве.</div></section>

<section><h2>Таймер</h2>
<div class="row"><label>Хвилин</label><input type="number" id="tm" min="1" max="1440" value="10">
<button onclick="feat('timer','s='+($('tm').value*60))">Старт</button><button class="sec" onclick="feat('timer','s=0')">Стоп</button></div>
<div class="note" id="tleft"></div></section>

<section><h2>Нагадування</h2>
<div id="rems"></div>
<div class="row"><label>Текст</label><input type="text" id="r_text" placeholder="вимкнути пральку"></div>
<div class="row"><label>Через, хв</label><input type="number" id="r_min" min="1" max="10080" placeholder="10"> або о <input type="text" id="r_at" placeholder="22:40" style="width:80px"></div>
<div class="btns"><button onclick="remAdd()">Додати</button></div>
<div class="note">Голосом: «Alexa… нагадай через 10 хвилин вимкнути пральку».</div></section>

<section><h2>Новини (RSS)</h2>
<div id="feeds"></div>
<div class="row"><label>Назва</label><input type="text" id="f_name" placeholder="Суспільне"></div>
<div class="row"><label>Адреса RSS</label><input type="text" id="f_url" placeholder="https://…"></div>
<div class="row"><label>Категорія</label><input type="text" id="f_cat" placeholder="новини"></div>
<div class="btns"><button onclick="rssAdd()">Додати стрічку</button></div></section>

<section><h2>Wake-on-LAN</h2>
<div id="pcs"></div>
<div class="row"><label>Назва</label><input type="text" id="w_name" placeholder="Комп'ютер"></div>
<div class="row"><label>MAC</label><input type="text" id="w_mac" placeholder="AA:BB:CC:DD:EE:FF"></div>
<div class="row"><label>Broadcast</label><input type="text" id="w_bc" placeholder="255.255.255.255"></div>
<div class="btns"><button onclick="wolAdd()">Додати комп'ютер</button></div>
<div class="note">Голосом: «Alexa… увімкни комп'ютер».</div></section>

<section><h2>Налаштування</h2>
<div class="row"><label>Денна тема, год</label><input type="number" id="day_from" min="0" max="23"> — <input type="number" id="day_to" min="0" max="24"></div>
<div class="row"><label>Притухання, с</label><input type="number" id="dim" min="5" max="3600"></div>
<div class="row"><label>Вимкнення екрана, с</label><input type="number" id="off" min="-1" max="86400"></div>
<div class="row"><label>Чутливість «Alexa»</label><select id="wake"><option value="90">звичайна</option><option value="95">висока</option></select></div>
<div class="note">Години теми діють одразу; таймери екрана й чутливість — після перезавантаження. −1 = не вимикати.</div>
<div class="btns"><button onclick="savePrefs()">Зберегти</button><button class="sec" onclick="savePrefs(1)">Зберегти і перезавантажити</button></div></section>

<section><h2>Home Assistant (MQTT)</h2>
<div class="row"><label>Увімкнено</label><input type="checkbox" id="m_en"></div>
<div class="row"><label>Сервер</label><input type="text" id="m_host"></div>
<div class="row"><label>Порт</label><input type="number" id="m_port"></div>
<div class="row"><label>Користувач</label><input type="text" id="m_user"></div>
<div class="row"><label>Пароль MQTT</label><input type="password" id="m_pass" placeholder="без змін"></div>
<div class="btns"><button onclick="saveMqtt()">Зберегти (потрібен пароль адміна)</button></div></section>

<section><h2>Мережа</h2>
<div class="row"><label>Статична IP</label><input type="checkbox" id="n_en"></div>
<div class="row"><label>IP-адреса</label><input type="text" id="n_ip" placeholder="192.168.0.112"></div>
<div class="row"><label>Маска</label><input type="text" id="n_mask"></div>
<div class="row"><label>Шлюз</label><input type="text" id="n_gw" placeholder="192.168.0.1"></div>
<div class="row"><label>DNS</label><input type="text" id="n_dns" placeholder="= шлюз"></div>
<div class="note">Якщо помилитися з адресою — довге натискання BOOT відкриє точку доступу, там є ті ж поля.</div>
<div class="btns"><button onclick="saveNet()">Зберегти (потрібен пароль адміна)</button></div></section>

<section><h2>Оновлення прошивки</h2>
<div class="row"><input type="file" id="fw" accept=".bin"></div>
<progress id="pr" value="0" max="100" style="display:none"></progress>
<div class="note">Файл <b>…_app_0x20000.bin</b>. Налаштування не зникнуть.</div>
<div class="btns"><button onclick="ota()">Прошити</button></div></section>

<section><h2>Система</h2>
<div class="row"><label>Пароль адміна</label><input type="password" id="pw" placeholder="за замовч. robik"></div>
<div class="row"><label>Новий пароль</label><input type="password" id="pw2"></div>
<div class="btns"><button class="sec" onclick="chPass()">Змінити пароль</button>
<button class="sec" onclick="post('/api/portal').then(t=>msg(t))">Точка доступу Wi-Fi</button>
<button class="red" onclick="confirm('Перезавантажити?')&&post('/api/reboot').then(t=>msg(t))">Перезавантажити</button></div></section>

<section><h2>Журнал</h2><pre id="log"></pre>
<div class="btns"><button class="sec" onclick="logEl.textContent=''">Очистити</button><label><input type="checkbox" id="lp" checked> оновлювати</label></div></section>
<section><h2>Про прошивку</h2><p class="hint">Робік — модифікація <a href="https://github.com/78/xiaozhi-esp32">xiaozhi-esp32</a> (MIT), гілка rsa-robik.<br>
Героїня «Аніме» — © <a href="https://github.com/ZerGint/aiXiaozhiFNK0104">ZerGint</a>, ліцензія <a href="https://creativecommons.org/licenses/by-nc/4.0/">CC BY-NC 4.0</a> (некомерційне використання, з підписом автора).<br>
Героїні «Сині хвостики» і «Котячі вушка», японський фон — намальовані для Робіка.<br>
Очі Otto — <a href="https://github.com/txp666/otto-emoji-gif-component">txp666/otto-emoji-gif-component</a> (MIT).</p></section>
</main><div id="msg"></div>
<script>
const $=id=>document.getElementById(id),logEl=$('log');let busy={},first=true,logFrom=0,uploading=false;
function msg(t){const m=$('msg');m.textContent=t;m.style.display='block';clearTimeout(m._t);m._t=setTimeout(()=>m.style.display='none',3000)}
function pw(){return $('pw').value||'robik'}
async function post(u,body,pass){const h={};if(pass)h['X-Pass']=pw();if(body)h['Content-Type']='application/x-www-form-urlencoded';
 const r=await fetch(u,{method:'POST',headers:h,body});return r.text()}
function setv(k,v){return post('/api/set?k='+k+'&v='+v)}
function tmin(t){const p=(t||'0:0').split(':');return (+p[0])*60+(+p[1])}
function thm(m){return String(Math.floor(m/60)).padStart(2,'0')+':'+String(m%60).padStart(2,'0')}
async function setMic2(v){busy.m2=Date.now();await setv('mic2',v);msg((v?'Два мікрофони':'Один мікрофон')+' — перезавантажую');setTimeout(()=>post('/api/reboot'),500)}
async function setMhz(v){busy.mhz=Date.now();await setv('lcd_mhz',v);msg('Частота '+v+' МГц — перезавантажую');setTimeout(()=>post('/api/reboot'),500)}
function fmtUp(s){const d=Math.floor(s/86400),h=Math.floor(s%86400/3600),m=Math.floor(s%3600/60);return (d?d+' д ':'')+h+' год '+m+' хв'}
document.querySelectorAll('input[data-k]').forEach(el=>{const o=el.nextElementSibling;
 el.oninput=()=>{o.textContent=el.value;busy[el.dataset.k]=Date.now()};
 el.onchange=()=>{setv(el.dataset.k=='wake_thr'?'thr':el.dataset.k,el.value);busy[el.dataset.k]=Date.now()}});
async function poll(){if(uploading)return;try{const s=await (await fetch('/api/status'+(first?'?full=1':''))).json();
 $('tleft').textContent=s.timer?'Залишилось '+s.timer:'Таймер не запущено';
 $('ver').textContent=s.version;$('fwv').textContent=s.version;$('state').textContent=s.state;$('wifi').textContent=s.ssid+' ('+s.rssi+' dBm)';$('ip').textContent=s.ip;
 $('up').textContent=fmtUp(s.uptime);$('mem').textContent=Math.round(s.heap/1024)+' КБ RAM (мін. '+Math.round(s.heap_min/1024)+', блок '+Math.round(s.heap_blk/1024)+'), '+Math.round(s.psram/1024)+' КБ PSRAM';$('mem').style.color=s.heap_min<20480?'#ff4d4d':(s.heap_min<30720?'#ffcc33':'');
 $('ml').style.width=(s.mic_level||0)+'%';if(!busy.ns)$('ns').checked=!!s.mic_ns;$('gnet').textContent=s.gap_net;$('wk_on').textContent=s.wk_on?'так':'ні';$('wk_sp').textContent=s.wk_speech;$('wk_det').textContent=s.wk_det;if(s.wk_fps>=0)$('wk_fps').textContent=s.wk_fps+' кадр/с';if(s.night_on!==undefined&&!(busy.night&&Date.now()-busy.night<3000)){$('night_on').checked=!!s.night_on;$('night_from').value=thm(s.night_from);$('night_to').value=thm(s.night_to);$('night_now').textContent=s.night_on?(s.night_now==1?'зараз ніч':(s.night_now==0?'зараз день':'')):''}if(s.hpf!==undefined){$('hpfw').style.display='';if(!(busy.hpf&&Date.now()-busy.hpf<3000))$('hpf').value=s.hpf}if(s.aec!==undefined&&!(busy.aec&&Date.now()-busy.aec<3000))$('aec').value=s.aec;$('gcpu').textContent=s.gap_cpu;$('barge').checked=!!s.barge;if(!busy.agc)$('agc').checked=!!s.mic_agc;$('sl').style.width=(s.spk_level||0)+'%';
 document.querySelectorAll('input[data-k]').forEach(el=>{const k=el.dataset.k;if(s[k]===undefined){el.parentElement.style.display='none';return}
  if(s[k+'_max']!==undefined)el.max=s[k+'_max'];if(!busy[k]||Date.now()-busy[k]>3000){el.value=s[k];el.nextElementSibling.textContent=s[k]}});
 if(s.lcd_mhz){$('mhzw').style.display='';if(!busy.mhz)$('mhz').value=s.lcd_mhz}
 if(s.mic2!==undefined){$('m2w').style.display='';if(!busy.m2)$('m2').checked=!!s.mic2}
 if(s.heroine_names){$('herow').style.display='';const h=$('hero');if(h.options.length!=s.heroine_names.length){h.innerHTML=s.heroine_names.map((n,i)=>'<option value="'+(i+1)+'">'+n+'</option>').join('')}
  if(!busy.hero||Date.now()-busy.hero>3000)h.value=s.heroine}
 if(first){first=false;$('day_from').value=s.day_from;$('day_to').value=s.day_to;$('dim').value=s.dim_s;$('off').value=s.off_s;$('wake').value=s.wake_mode;
  $('m_en').checked=s.mqtt_enabled;$('m_host').value=s.mqtt_host;$('m_port').value=s.mqtt_port;$('m_user').value=s.mqtt_user;
  $('n_en').checked=s.sip_en;$('n_ip').value=s.sip_ip||s.ip;$('n_mask').value=s.sip_mask;$('n_gw').value=s.sip_gw;$('n_dns').value=s.sip_dns}
}catch(e){$('state').textContent='немає зв\'язку'}}
async function pollLog(){if(!$('lp').checked||uploading)return;try{const r=await fetch('/api/log?from='+logFrom);const t=await r.text();
 logFrom=+r.headers.get('X-Next')||logFrom;if(t){const atEnd=logEl.scrollTop+logEl.clientHeight>=logEl.scrollHeight-20;
 logEl.textContent=(logEl.textContent+t.replace(/\x1b\[[0-9;]*m/g,'')).slice(-40000);if(atEnd)logEl.scrollTop=logEl.scrollHeight}}catch(e){}}
async function savePrefs(rb){const q=['day_from','day_to','dim','off','wake'].map(k=>k+'='+$(k).value).join('&');
 msg(await post('/api/prefs?'+q)=='ok'?'Збережено':'Помилка');if(rb)setTimeout(()=>post('/api/reboot'),500)}
async function saveMqtt(){const p=new URLSearchParams({enabled:$('m_en').checked?1:0,host:$('m_host').value,port:$('m_port').value,user:$('m_user').value,pass:$('m_pass').value});
 msg(await post('/api/mqtt',p.toString(),1))}
async function saveNet(){const p=new URLSearchParams({en:$('n_en').checked?1:0,ip:$('n_ip').value,mask:$('n_mask').value,gw:$('n_gw').value,dns:$('n_dns').value});
 msg(await post('/api/net',p.toString(),1))}
async function chPass(){msg(await post('/api/pass','new='+encodeURIComponent($('pw2').value),1))}
function ota(){const f=$('fw').files[0];if(!f)return msg('Оберіть файл');if(!/app/.test(f.name)&&!confirm('Назва без "app". Точно app-образ?'))return;
 uploading=true;const x=new XMLHttpRequest(),p=$('pr');p.style.display='block';x.open('POST','/api/ota');x.setRequestHeader('X-Pass',pw());
 x.upload.onprogress=e=>{if(e.lengthComputable)p.value=e.loaded*100/e.total};x.onload=()=>{uploading=false;msg(x.responseText);p.style.display='none'};
 x.onerror=()=>{uploading=false;p.style.display='none';msg('Помилка зв\'язку — оновлення перервано')};x.send(f)}

const EQF=['60','125','250','500','1к','2к','4к','8к'];
function eqBuild(){const e=$('eq');e.innerHTML='';EQF.forEach((f,i)=>{e.insertAdjacentHTML('beforeend','<div><b id="eqv'+i+'">0</b><input type="range" min="-12" max="12" step="1" id="eqs'+i+'"><span>'+f+'</span></div>');
 const sl=$('eqs'+i);sl.oninput=()=>{$('eqv'+i).textContent=sl.value};sl.onchange=eqSend})}
function eqSend(){feat('eq','g='+EQF.map((f,i)=>$('eqs'+i).value).join(','),1)}
function eqPreset(a){a.forEach((v,i)=>{$('eqs'+i).value=v;$('eqv'+i).textContent=v});eqSend()}
const esc=t=>String(t).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
async function feat(a,body,quiet){const t=await post('/api/feat?a='+a,body);if(!quiet||t!='ok')msg(t);loadFeat()}
let eqLoaded=false;
async function loadFeat(){if(uploading)return;try{const f=await (await fetch('/api/feat')).json();
 if(f.eq&&!eqLoaded){eqLoaded=true;f.eq.forEach((v,i)=>{$('eqs'+i).value=v;$('eqv'+i).textContent=v})}
 $('rems').innerHTML=f.reminders.length?f.reminders.map((r,i)=>'<div class="li"><span>'+esc(r.when)+' — '+esc(r.text)+'</span><button class="red" onclick="feat(\'rem_del\',\'i='+i+'\',1)">✕</button></div>').join(''):'<div class="note">Нагадувань немає</div>';
 $('feeds').innerHTML=f.feeds.map(x=>'<div class="li"><span>'+esc(x.name)+(x.category?' ['+esc(x.category)+']':'')+'</span><button class="sec" onclick="feat(\'rss_test\',\'name='+encodeURIComponent(x.name)+'\')">Тест</button><button class="red" onclick="feat(\'rss_del\',\'key='+x.key+'\',1)">✕</button></div>').join('');
 $('pcs').innerHTML=f.computers.length?f.computers.map(c=>'<div class="li"><span>'+esc(c.name)+(c.def?' ★':'')+' <small>'+c.mac+'</small></span><button onclick="feat(\'wol_wake\',\'key='+c.key+'\')">Увімкнути</button>'+(c.def?'':'<button class="sec" onclick="feat(\'wol_def\',\'key='+c.key+'\',1)">★</button>')+'<button class="red" onclick="feat(\'wol_del\',\'key='+c.key+'\',1)">✕</button></div>').join(''):'<div class="note">Комп\'ютерів немає</div>';
}catch(e){}}
function remAdd(){const p=new URLSearchParams({text:$('r_text').value,minutes:$('r_min').value||'',at:$('r_at').value});feat('rem_add',p.toString())}
function rssAdd(){const p=new URLSearchParams({name:$('f_name').value,url:$('f_url').value,category:$('f_cat').value});feat('rss_add',p.toString(),1)}
function wolAdd(){const p=new URLSearchParams({name:$('w_name').value,mac:$('w_mac').value,bc:$('w_bc').value});feat('wol_add',p.toString(),1)}
eqBuild();loadFeat();
async function pollCpu(){if(uploading)return;try{const c=await (await fetch('/api/cpu')).json();if(c.core0===undefined)return;
 for(const k of [0,1]){const v=Math.round(c['core'+k]);$('c'+k).textContent=v+'%';$('c'+k+'b').style.width=v+'%'}
 $('cput').innerHTML='<tr><th align=left>Завдання</th><th>%</th><th>Ядро</th><th>Стек</th></tr>'+c.tasks.map(t=>'<tr><td>'+t.n+'</td><td align=center>'+t.p.toFixed(1)+'</td><td align=center>'+t.c+'</td><td align=center>'+t.s+'</td></tr>').join('')}catch(e){}}
poll();pollLog();pollCpu();setInterval(poll,1500);setInterval(pollLog,2500);setInterval(pollCpu,3000);
</script></body></html>)HTML";
