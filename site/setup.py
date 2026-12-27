"""Builds setup.html, the page for the first installation. Uses the helpers and styles of build.py.
release.json stays null until files without personal keys exist; then {"firmware":{version,url,md5,bytes},"diagnostic":{…}}.
espressif-mac.txt: address prefixes of the manufacturer Espressif, from the nmap list of 27 Dec 2026."""
import json
from pathlib import Path
src=Path('build.py').read_text();exec(src[:src.index("\nhero=f'''")])
RELEASE=json.loads(Path('release.json').read_text())
css=Path('page.css').read_text()+Path('setup.css').read_text()
HELP=json.loads(Path('help.json').read_text()) # addresses per language, for example {"analyse":{"de":"…","en":"…"}}; null = not published yet
# Names of buttons and headings of the web interface, exactly as the firmware shows them.
for l in TR:
    ui=json.loads(Path(f'../esphome/web/b136/lang/{l}.json').read_text())
    for k in ('Technical report','Backup: complete, with your settings','Backup: program only','Use the controls anyway','Running time of this firmware','Permanent','24 hours'):TR[l].setdefault(k,ui[k])
def step(n,c,icon,t,body,cls=''):return f'<section class="group c-{c} {cls}" id="s{n}"><header><b class="no">{n}</b><div><h2>{t}</h2></div>{ic(icon)}</header><div class="part">{body}</div></section>'
tick=lambda d,e:f'<label class="tick"><input type="checkbox"><span>{T(d,e)}</span></label>'
radio=lambda n,v,d,e:f'<label class="tick"><input type="radio" name="{n}" value="{v}"><span>{T(d,e)}</span></label>'
do=lambda *x:'<ol class="do">'+''.join(f'<li>{i}</li>' for i in x)+'</ol>'
go=lambda path,d,e:f'<a class="go off" data-dev="{path}" target="_blank" rel="noopener noreferrer">{T(d,e)}</a>'
helpb=lambda k,d,e:f'<a class="go off" data-help="{k}" target="_blank" rel="noopener noreferrer">{T(d,e)}</a>'
# data-show: the part belongs to these results of steps 1 and 2 only (see the script at the end).
show=lambda when,body,cls='':f'<div data-show="{when}" class="{cls}" hidden>{body}</div>'
answer=lambda when,c,t,x:show(when,f'<b>{T(*t)}</b>{T(*x)}','answer '+c)
field=lambda k,d,e,ph,extra='':f'<div class="addr"><label for="{k}">{T(d,e)}</label><input id="{k}" autocomplete="off" spellcheck="false" placeholder="{ph}" {extra}></div>'
H4=lambda d,e:f'<h3>{T(d,e)}</h3>'

NOHELP='<p class="need" data-nohelp>'+T('Die Anleitungen folgen mit der Veröffentlichung des Projekts.','The guides will follow when the project is published.')+'</p>'
s1=step(1,'net','net',T('Chip ermitteln','Find out the chip'),
 P('Trage die MAC-Adresse und die IP-Adresse ein. Beides steht in der Geräteliste deines Routers unter „Venta“ oder „LWx5-device“. Die Angaben bleiben in diesem Browser.','Enter the MAC address and the IP address. Both are in the device list of your router under “Venta” or “LWx5-device”. The details stay in this browser.')+
 '<div class="cols2 top">'+field('mac','MAC-Adresse','MAC address','24:6F:28:12:34:56','maxlength="17"')+field('ip','IP-Adresse','IP address','192.168.0.50','inputmode="decimal" maxlength="15"')+'</div>'+
 '<p id="bad" class="need" hidden>'+T('Das ist keine Adresse aus einem Heimnetz.','This is not an address from a home network.')+'</p>'+
 answer('esp','yes',('Wahrscheinlich ein ESP32','Probably an ESP32'),('Die MAC-Adresse gehört zum Hersteller Espressif. Den genauen Chip verrät sie nicht, deshalb prüfst du noch die Update-Seite.','The MAC address belongs to the manufacturer Espressif. It does not reveal the exact chip, so check the update page as well.'))+
 answer('foreign','stop',('Kein Chip von Espressif erkannt','No Espressif chip recognised'),('Prüfe, ob die Adresse wirklich zum Venta gehört. Wenn ja, ist hier Schluss: Beide Firmwares laufen nur auf dem ESP32.','Check that the address really belongs to the Venta. If it does, stop here: both firmwares only run on the ESP32.'))+
 show('esp',go('/main.html','Update-Seite des Geräts öffnen','Open the update page of the device')+
 '<fieldset class="kind"><legend>'+T('Was steht dort im Menü „Update“ unter „Current Firmware“?','What does the “Update” menu there show under “Current Firmware”?')+'</legend>'+radio('ver','ok','<b>1.0.0.6</b>','<b>1.0.0.6</b>')+radio('ver','other','Eine andere Version','Another version')+radio('ver','none','Die Seite fehlt oder hat keine zwei Eingabefelder','The page is missing or does not have two input fields')+'</fieldset>')+
 answer('v-ok','yes',('Mit hoher Sicherheit ein ESP32','Almost certainly an ESP32'),('Diese Version kennen wir vom AH510, und sie läuft nur auf diesem Chip.','We know this version from the AH510, and it only runs on this chip.'))+
 answer('v-other','no2',('Ein ESP32 ist wahrscheinlich, aber nicht sicher','An ESP32 is likely but not certain'),('Endgültig zeigt es erst der technische Bericht der Diagnose-Firmware.','Only the technical report of the diagnostic firmware shows it for certain.'))+
 answer('v-none','stop',('Hier ist Schluss','Stop here'),('Ohne diese Seite lässt sich keine Firmware übertragen.','Without this page no firmware can be transferred.')))

form=f"""<div class="dev" aria-hidden="true"><div class="tabs"><span>Configure</span><b>Update</b></div><div class="f"><span class="in"><i>1</i>https://…</span><span class="in"><i>2</i>md5 …</span><span class="bt"><i>3</i>Download &amp; Install</span></div></div>"""
copy=lambda k,n,d,e:f'<div class="copy"><label for="{k}-{n}">{T(d,e)}</label><div><input id="{k}-{n}" readonly spellcheck="false"><button type="button" data-copy="{k}-{n}" disabled>{T("Kopieren","Copy")}</button></div></div>'
def transfer(k):return f'<p class="need" data-none="{k}">'+T("Es gibt noch keine Datei zum Installieren.","There is no file to install yet.")+'</p><div class="cols2"><div>'+copy(k,'url','1. Internetadresse','1. Internet address')+copy(k,'md5','2. Prüfsumme (md5)','2. Checksum (md5)')+'</div>'+form+'</div>'+go('/main.html','Update-Seite des Geräts öffnen','Open the update page of the device')+P('Füge beide Werte dort ein und drücke „Download & Install“ genau einmal. Zieh etwa eine Minute lang nicht den Netzstecker.','Paste both values there and press “Download & Install” exactly once. Do not unplug the device for about one minute.')
row=lambda a,b:f'<li><b>{T(*a)}</b> {T(*b)}</li>'
risk='<details class="more"><summary>'+T('Alle Risiken, auch die theoretischen','All risks, including the theoretical ones')+'</summary><ul class="facts2">'+''.join([
 row(('Anderer Chip der ESP32-Reihe, zum Beispiel S3 oder C3:','Another chip of the ESP32 series, for example S3 or C3:'),('Die Update-Funktion der Version 1.0.0.6 lehnt die Datei ab. Bei anderen Versionen wissen wir es nicht.','The update function of version 1.0.0.6 rejects the file. For other versions we do not know.')),
 row(('ESP8266:','ESP8266:'),('Theoretisch der schlimmste Fall. Das Gerät könnte die Datei annehmen und danach nicht mehr starten.','In theory the worst case. The device could accept the file and then no longer start.')),
 row(('Zu wenig Platz oder nur eine Partition:','Not enough space or only one partition:'),('Die Datei wird normalerweise abgelehnt, und nichts ändert sich.','The file is normally rejected and nothing changes.')),
 row(('Andere Speicheraufteilung:','Different memory layout:'),('Die Diagnose-Firmware sucht die Venta Original Firmware anhand der Partitionstabelle. Findet sie keine vollständige, bleibt sie auf dem Gerät.','The diagnostic firmware looks for the Venta Original Firmware using the partition table. If it finds no complete one, it stays on the device.')),
 row(('Absturz direkt beim Start:','Crash right at the start:'),('Passiert das, bevor der Rückweg gesetzt ist, startet das Gerät immer wieder neu.','If this happens before the way back is set, the device keeps restarting.'))])+'</ul>'+P('In den schlimmsten Fällen hilft nur noch, das Gerät zu öffnen und per Kabel wiederherzustellen. Das wurde noch nicht erprobt.','In the worst cases the only remedy is to open the device and restore it by cable. This has not been tried yet.')+'</details>'
own=('Ich trage das Risiko. Garantieansprüche können entfallen.','I accept the risk. Warranty claims may be lost.')
ready=('Das Gerät ist ausgeschaltet und zeigt keine Warnung.','The device is switched off and shows no warning.')
s2=step(2,'water','prog',T('Firmware wählen und übertragen','Choose and transfer the firmware'),
 show('wait',P('Beantworte zuerst Schritt 1.','Answer step 1 first.'))+show('end',P('Für dieses Gerät gibt es hier keine Firmware.','There is no firmware for this device here.'))+
 show('known','<fieldset class="kind"><legend>'+T('Welches Modell steht auf dem Typenschild?','Which model is on the label?')+'</legend>'+radio('model','ah510','AH510','AH510')+radio('model','other','Ein anderes Modell','Another model')+'</fieldset>')+
 show('esphome',H4('Dein Gerät wird unterstützt: Venta ESPHome Firmware','Your device is supported: Venta ESPHome Firmware')+
  P('Sie läuft zuerst nur 30 Minuten. Danach oder nach kurzem Ziehen des Netzsteckers startet die Venta Original Firmware wieder.','At first it runs for only 30 minutes. After that, or after unplugging the device briefly, the Venta Original Firmware starts again.')+
  '<div class="ticks">'+tick(*ready)+tick(*own)+'</div>'+transfer('firmware')+H4('Danach','Afterwards')+do(
  T('Mit dem Hotspot „Venta AH510 Setup“ verbinden, Passwort <code>venta-esphome</code>. Öffnet sich keine Seite, <code>http://4.3.2.1</code> eingeben.','Connect to the hotspot “Venta AH510 Setup”, password <code>venta-esphome</code>. If no page opens, enter <code>http://4.3.2.1</code>.'),
  T('Mit demselben Passwort anmelden, das WLAN wählen, das Passwort ändern und das Modell bestätigen.','Sign in with the same password, choose the Wi-Fi, change the password and confirm the model.'),
  T('In den Einstellungen die vollständige Sicherung herunterladen. Sie enthält dein WLAN-Passwort und ist nur für dich.','Download the complete backup in the settings. It contains your Wi-Fi password and is only for you.'),
  T('Tasten, Anzeige und alle Lüfterstufen testen. Der Lüfter muss stoppen, wenn du das Oberteil abnimmst. Stoppt er nicht, zieh den Netzstecker.','Test the keys, the display and all fan speeds. The fan must stop when you remove the upper part. If it does not stop, unplug the device.'),
  T('Vor Ablauf der 30 Minuten unter „Laufzeit dieser Firmware“ 24 Stunden wählen, nach einem Tag ohne Störung „Dauerhaft“.','Before the 30 minutes are over, choose 24 hours under “Running time of this firmware”, and “Permanent” after a day without a fault.'))+
  P('Damit bist du fertig. Home Assistant findet das Gerät von selbst. Die Schritte 3 bis 5 brauchst du nicht.','You are done. Home Assistant finds the device by itself. You do not need steps 3 to 5.'))+
 show('diagnostic',H4('Dein Gerät wird noch nicht unterstützt: Venta Diagnostic Firmware','Your device is not supported yet: Venta Diagnostic Firmware')+
  P('Sie erstellt nur den technischen Bericht und Sicherungen. Sie bedient das Gerät nicht, ändert keine Einstellungen und startet nach spätestens 30 Minuten wieder die Venta Original Firmware, wenn sie diese findet.','It only creates the technical report and backups. It does not operate the device, changes no settings and starts the Venta Original Firmware again after 30 minutes at the latest if it finds it.')+
  '<p class="need">'+T('Sie wurde bisher nur gebaut und simuliert, noch auf keinem Gerät ausprobiert.','So far it has only been built and simulated, not yet tried on any device.')+'</p>'+risk+
  '<div class="ticks">'+tick(*ready)+tick(*own)+'</div>'+transfer('diagnostic')+H4('Danach','Afterwards')+do(
  T('Mit dem Hotspot „Venta Diagnostic“ verbinden, Passwort <code>venta-esphome</code>. Öffnet sich keine Seite, <code>http://4.3.2.1</code> eingeben.','Connect to the hotspot “Venta Diagnostic”, password <code>venta-esphome</code>. If no page opens, enter <code>http://4.3.2.1</code>.'),
  T('Herunterladen, was du brauchst:','Download what you need:')+'<ul class="facts2"><li>'+T('<b>Sicherung ohne WLAN-Daten:</b> für die Analyse. Der technische Bericht ist enthalten.','<b>Backup without Wi-Fi data:</b> for the analysis. The technical report is included.')+'</li><li>'+T('<b>Sicherung mit WLAN-Daten:</b> vollständige Kopie, nur für dich.','<b>Backup with Wi-Fi data:</b> complete copy, only for you.')+'</li></ul>',
  T('„Jetzt starten“ drücken, um zur Venta Original Firmware zurückzukehren.','Press “Start now” to return to the Venta Original Firmware.'))))

s3=step(3,'care','shield',T('Sicherung privat bereitstellen','Provide the backup privately'),P('Der Knopf legt in deinem GitHub-Konto ein privates Repository aus einer Vorlage an. Nur du kannst es sehen.','The button creates a private repository from a template in your GitHub account. Only you can see it.')+helpb('private','Privates Repository anlegen','Create private repository')+do(
  T('Mit „Create repository“ bestätigen.','Confirm with “Create repository”.'),
  T('Dort „Add file“ und „Upload files“ wählen und <code>venta-backup-without-wifi.zip</code> unverändert hochladen.','Choose “Add file” and “Upload files” there and upload <code>venta-backup-without-wifi.zip</code> unchanged.'))+
  P('Lade die Sicherungen nie öffentlich hoch. Die Datei mit WLAN-Daten bleibt bei dir: Einmal hochgeladen, steht dein Passwort dauerhaft im Verlauf.','Never upload the backups publicly. Keep the file with Wi-Fi data to yourself: once uploaded, your password stays in the history permanently.')+NOHELP,'later')
s4=step(4,'info','info',T('Analyse mit Ghidra','Analysis with Ghidra'),P('Sie startet nach dem Hochladen von selbst. Das Ergebnis liegt danach in deinem Repository: Aufbau der Venta Original Firmware, angeschlossene Bauteile und Unterschiede zum AH510.','It starts by itself after the upload. The result is then in your repository: structure of the Venta Original Firmware, connected parts and differences from the AH510.')+
  P('Auswerten kannst du es selbst mit Claude, oder du bittest privat um Hilfe. Kontaktdaten musst du dafür nicht austauschen.','You can evaluate it yourself with Claude, or ask for help privately. You do not need to exchange contact details.')+helpb('analyse','Anleitung öffnen','Open the guide')+NOHELP,'later')
s5=step(5,'fan','fan',T('Dein Modell aufnehmen','Add your model'),P('Die Analyse entscheidet über den Weg:','The analysis decides the way:')+'<ul class="facts2"><li>'+T('<b>Ähnlich aufgebaut wie der AH510:</b> Die Venta ESPHome Firmware wird um dein Modell erweitert.','<b>Built like the AH510:</b> the Venta ESPHome Firmware is extended to include your model.')+'</li><li>'+T('<b>Anders aufgebaut:</b> Es entsteht eine eigene Firmware für dein Modell.','<b>Built differently:</b> your model gets its own firmware.')+'</li></ul>'+P('Du testest sie zuerst an deinem Gerät. Danach steht dein Modell in Schritt 2 als unterstützt. Ob und wann das gelingt, lässt sich nicht versprechen.','You are the first to test it on your device. After that, step 2 lists your model as supported. Whether and when this works cannot be promised.'),'later')
rows=[('Das Gerät zeigt weiter die Venta Original Firmware.','The device still shows the Venta Original Firmware.','Es wurde nichts verändert. Beide Werte genau prüfen und den Vorgang einmal wiederholen.','Nothing was changed. Check both values carefully and repeat the process once.'),
 ('Die Seite des Geräts ist nach fünf Minuten nicht erreichbar.','The page of the device cannot be reached after five minutes.','Den Netzstecker kurz ziehen. Danach startet normalerweise die Venta Original Firmware.','Unplug the device briefly. After that the Venta Original Firmware normally starts.'),
 ('Du willst aus dem Dauerbetrieb zurück.','You want to go back from permanent operation.','Das Gerät ausschalten und in den Einstellungen zurückkehren oder Power 10 Sekunden lang halten. Den Netzstecker zu ziehen genügt dann nicht mehr.','Switch the device off and go back in the settings, or hold Power for 10 seconds. Unplugging is then no longer enough.')]
s11=f'<section class="group c-risk"><header>{ic("warn")}<div><h2>{T("Wenn etwas nicht klappt","If something does not work")}</h2></div></header>'+''.join(f'<div class="part"><h3>{T(a,b)}</h3>{P(c,d)}</div>' for a,b,c,d in rows)+'</section>'
over='<ol class="over">'+''.join(f'<li><a href="#s{n}">{T(d,e)}</a></li>' for n,d,e in [(1,'Chip','Chip'),(2,'Firmware','Firmware'),(3,'Sicherung','Backup'),(4,'Analyse','Analysis'),(5,'Unterstützung','Support')])+'</ol>'
top=f'''<div class="state"><div class="wrap">{ic("warn")}<div><p><b>{T("Frühe Fassung.","Early version.") if RELEASE else T("Entwurf.","Draft.")}</b> {T("Die Installation wurde nur mit dem AH510 und Version 1.0.0.6 getestet.","The installation has only been tested with the AH510 and version 1.0.0.6.") if RELEASE else T("Es gibt noch keine Datei zum Installieren. Die Update-Funktion des Geräts ist erprobt, dieser Weg über den Browser aber noch nicht.","There is no file to install yet. The update function of the device has been tested, but not yet this way through the browser.")}</p></div></div></div>'''
doc=f'''<!DOCTYPE html>
<html lang="de"><head><meta charset="utf-8"><title>Venta ESPHome Firmware – Setup</title><meta name="viewport" content="width=device-width,initial-scale=1"><style>{css}</style></head><body class="setup">
<header class="top"><div class="wrap bar"><a href="index.html" class="name">Venta ESPHome Firmware</a><label class="lang">{ic("globe")}<select id="lang" aria-label="Sprache / Language">{"".join(f'<option value="{l}">{n}</option>' for l,n in LANG)}</select></label></div></header>
<main><div class="hero"><div class="wrap"><h1>{T("Installation","Installation")}</h1><p class="lead">{T("Fünf Schritte im Browser. Für einen AH510 mit Version 1.0.0.6 reichen die ersten beiden.","Five steps in the browser. For an AH510 with version 1.0.0.6 the first two are enough.")}</p>{over}</div></div>{top}<div class="wrap chapters">{s1}{s2}{s3}{s4}{s5}{s11}</div></main>
<script>const W=@@W@@,R=@@R@@;{{const r=document.documentElement,$=i=>document.getElementById(i),L=$('lang'),q=(s,f)=>document.querySelectorAll(s).forEach(f),set=l=>{{const w=W[l];r.lang=L.value=l;q('[data-t]',e=>e.innerHTML=w[e.dataset.t])}};
let l=(navigator.languages||[navigator.language||'en']).map(x=>x.slice(0,2)).find(x=>W[x])||'en';try{{l=localStorage.getItem('lang')||l}}catch(e){{}}set(W[l]?l:'en');L.onchange=()=>{{set(L.value);try{{localStorage.setItem('lang',L.value)}}catch(e){{}}}};
const F=['mac','ip'].map($),K=[...document.querySelectorAll('[type=radio]')],home=/^(10\\.\\d+|172\\.(1[6-9]|2\\d|3[01])|192\\.168)\\.\\d+\\.\\d+$/,H=@@H@@,M=new Set('@@M@@'.match(/.{{6}}/g));
const pick=n=>(K.find(x=>x.name==n&&x.checked)||{{}}).value;
// Steps 1 and 2 decide what is shown: the finished firmware, the diagnostic firmware or the end.
const show=()=>{{const mac=F[0].value.replace(/[^0-9a-f]/gi,'').toUpperCase(),v=F[1].value.trim(),good=home.test(v)&&v.split('.').every(x=>x<256&&String(+x)===x),on=new Set();
 if(mac.length==12)on.add(M.has(mac.slice(0,6))?'esp':'foreign');const ver=on.has('esp')&&pick('ver'),model=pick('model');if(ver)on.add('v-'+ver);
 if(on.has('foreign')||ver=='none')on.add('end');else if(!ver)on.add('wait');else if(ver=='ok')on.add('known');
 if(ver=='ok'&&model=='ah510')on.add('esphome');if(ver=='other'||ver=='ok'&&model=='other')on.add('diagnostic');
 q('[data-show]',e=>e.hidden=!on.has(e.dataset.show));q('.later',e=>e.hidden=on.has('esphome')||on.has('end'));$('bad').hidden=!v||good||v.split('.').length<4;
 const ready=e=>{{const b=e.closest('[data-show]');return !b||[...b.querySelectorAll('.ticks input')].every(x=>x.checked)}};
 q('[data-dev]',a=>{{const ok=good&&ready(a);a.classList.toggle('off',!ok);if(ok)a.href='http://'+v+a.dataset.dev;else a.removeAttribute('href')}});
 q('[data-help]',a=>{{const u=H[a.dataset.help];a.classList.toggle('off',!u);if(u)a.href=u[L.value]||u.en}});q('[data-nohelp]',e=>e.hidden=!!(H.analyse&&H.private));
 q('[data-none]',e=>e.hidden=!!(R&&R[e.dataset.none]));q('[data-copy]',b=>{{const [k,n]=b.dataset.copy.split('-'),f=R&&R[k];if(f)$(b.dataset.copy).value=f[n];b.disabled=!f||!ready(b)}});
 $('s1').classList.toggle('done',!!ver&&ver!='none')}};
F.forEach(f=>{{const k='venta-'+f.id;try{{f.value=localStorage.getItem(k)||''}}catch(e){{}}f.oninput=()=>{{show();try{{localStorage.setItem(k,f.value.trim())}}catch(e){{}}}}}});q('[type=radio],.tick input',x=>x.onchange=show);L.addEventListener('change',show);
q('[data-copy]',b=>b.onclick=async()=>{{const f=$(b.dataset.copy);let ok=true;try{{await navigator.clipboard.writeText(f.value)}}catch(e){{f.select();ok=document.execCommand('copy')}}b.classList.toggle('ok',ok);setTimeout(()=>b.classList.remove('ok'),1500)}});show()}}</script></body></html>'''
doc=doc.replace('@@M@@',''.join(Path('espressif-mac.txt').read_text().split())).replace('@@R@@',json.dumps(RELEASE)).replace('@@H@@',json.dumps(HELP)).replace('@@W@@',json.dumps({l:words(l) for l,_ in LANG},ensure_ascii=False,separators=(',',':')).replace('</','<\\/'))
for l,e in sorted(missing):print('missing',l,e)
Path('setup.html').write_text(doc);print(len(doc))
