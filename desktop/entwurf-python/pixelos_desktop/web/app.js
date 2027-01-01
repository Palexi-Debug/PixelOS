'use strict';
/* Fenster der App. Texte von der Karte kommen nur als Text ins Dokument, nie als HTML. */
const $ = id => document.getElementById(id);
const KEY = new URLSearchParams(location.search).get('k') || '';
let stand = { karten: [] }, aktuell = '', seite = 'kamera', laeuft = false, getrennt = false, gemeldet;

async function api(weg, werte = {}, inhalt) {
  const post = inhalt !== undefined;
  let r;
  try {
    r = await fetch('/api/' + weg + '?' + new URLSearchParams(werte), { method: post ? 'POST' : 'GET', headers: { 'X-PixelOS': KEY }, body: post ? inhalt : undefined });
  } catch { throw Object.assign(new Error('Die App läuft nicht mehr. Bitte neu starten.'), { weg: true }); }
  const j = await r.json();
  if (!r.ok) throw new Error(j.fehler || 'Das ging nicht.');
  return j;
}
const post = (weg, werte, inhalt = '') => api(weg, werte, inhalt);

function el(name, eig = {}, ...kinder) {
  const e = Object.assign(document.createElement(name), eig);
  e.append(...kinder);
  return e;
}
function melden(text, schlecht) {
  clearTimeout(gemeldet);
  $('meldung').textContent = text; $('meldung').className = schlecht ? 'schlecht' : ''; $('meldung').hidden = false;
  gemeldet = setTimeout(() => { $('meldung').hidden = true; }, schlecht ? 9000 : 4500);
}
const groesse = b => b >= 1e9 ? (b / 1e9).toFixed(1).replace('.', ',') + ' GB' : b >= 1e6 ? (b / 1e6).toFixed(1).replace('.', ',') + ' MB' : Math.max(1, Math.round(b / 1e3)) + ' KB';
const datum = s => new Date(s * 1000).toLocaleString('de-DE', { day: '2-digit', month: '2-digit', year: 'numeric', hour: '2-digit', minute: '2-digit' });
const mehrzahl = (n, eins, viele) => n + ' ' + (n === 1 ? eins : viele);
const karte = () => stand.karten.find(k => k.id === aktuell);

/* ---------- Schrift und Figuren der Kamera ---------- */
function schrift(c, text, x, y, g, farbe) {
  c.fillStyle = farbe;
  for (const z of text) {
    const gross = { 'Ä': 'A', 'Ö': 'O', 'Ü': 'U' }[z], b = SCHRIFT[(gross || z).codePointAt(0)] || SCHRIFT[63];
    b.forEach((zeile, j) => { for (let i = 0; i < 5; ++i) if (zeile >> (4 - i) & 1) c.fillRect(x + i * g, y + j * g, g, g); });
    if (gross) { c.fillRect(x + g, y - 2 * g, g, g); c.fillRect(x + 3 * g, y - 2 * g, g, g); }
    x += 6 * g;
  }
}
const breite = (t, g) => ([...t].length * 6 - 1) * g;
const figuren = {};
for (const n of ['claude', 'claude-zu', 'claude-froh', 'claude-winkt', 'claude-winkt2', 'claude-geht', 'claude-geht2', 'claude-traurig', 'silicon', 'silicon-froh']) {
  figuren[n] = new Image(); figuren[n].src = n + '.png'; figuren[n].onload = () => zeichnen();
}
for (const c of document.querySelectorAll('canvas[data-text]')) {
  const g = +c.dataset.groesse; c.width = breite(c.dataset.text, g); c.height = 7 * g;
  schrift(c.getContext('2d'), c.dataset.text, 0, 0, g, '#28e66e');
  c.setAttribute('role', 'img'); c.setAttribute('aria-label', c.dataset.text);
}

let takt = 0, froh = 0;
function zeichnen() {
  const c = $('display').getContext('2d'), k = karte();
  const mitte = (t, y, g, f) => schrift(c, t, Math.round((220 - breite(t, g)) / 2), y, g, f);
  c.fillStyle = '#080c10'; c.fillRect(0, 0, 220, 176);
  c.fillStyle = '#1c242c'; c.fillRect(0, 0, 220, 20);
  c.fillStyle = '#28e66e'; c.fillRect(0, 20, 220, 2);
  schrift(c, 'PixelOS', 6, 3, 2, '#f0f4f8');
  let f = takt % 30 === 0 ? 'claude-zu' : 'claude', x = 80;
  if (getrennt) { mitte('APP BEENDET', 60, 2, '#ff6257'); f = 'claude-traurig'; }
  else if (!k) { mitte('KEINE KARTE', 52, 2, '#ffb428'); mitte('ICH WARTE HIER.', 78, 1, '#9aa6b2'); f = 'claude-zu'; schrift(c, 'z'.repeat(takt / 4 % 4 | 0), 136, 118, 1, '#9aa6b2'); }
  else if (laeuft) { mitte('KOPIERE...', 58, 2, '#28e66e'); x = takt * 5 % 270 - 55; f = takt & 1 ? 'claude-geht' : 'claude-geht2'; }
  else if (k.art === 'neu') { mitte('NEUE KARTE', 52, 2, '#28e66e'); mitte('NOCH LEER', 78, 1, '#9aa6b2'); }
  else {
    const p = k.programme.PIXELOS;
    mitte(p && p.version ? p.version : 'KARTE DA', 38, p && p.version ? 4 : 2, '#28e66e');
    mitte(mehrzahl(k.fotos, 'FOTO', 'FOTOS') + ', ' + mehrzahl(k.videos, 'VIDEO', 'VIDEOS'), 82, 1, '#f0f4f8');
    if (froh > 0) f = takt & 2 ? 'claude-winkt' : 'claude-winkt2';
    if (takt % 240 > 180) c.drawImage(figuren[froh > 0 ? 'silicon-froh' : 'silicon'], 140, 116); /* Besuch */
  }
  c.fillStyle = '#33404c'; c.fillRect(0, 164, 220, 1);
  if (figuren[f].complete) c.drawImage(figuren[f], x, 118);
}
if (!matchMedia('(prefers-reduced-motion: reduce)').matches) setInterval(() => { ++takt; if (froh > 0) --froh; if (seite === 'kamera' && !document.hidden) zeichnen(); }, 120);

/* ---------- Seiten ---------- */
function werte(dl, paare) { dl.replaceChildren(...paare.flatMap(([a, b]) => [el('dt', { textContent: a }), el('dd', {}, b)])); }

function kameraZeigen() {
  const k = karte(), w = $('weiter');
  w.hidden = $('auswerfen').hidden = !k;
  $('werte').hidden = !k;
  if (!k) {
    $('lage').textContent = 'Keine Kamera gefunden';
    $('lage-text').textContent = 'Steck die microSD-Karte in den PC. Oder schließ die Kamera an und wähle dort „Lesen und schreiben“.';
    $('display').setAttribute('aria-label', 'Keine Karte');
    return zeichnen();
  }
  const p = k.programme.PIXELOS;
  $('lage').textContent = k.art === 'neu' ? 'Neue Karte „' + k.name + '“' : 'Karte „' + k.name + '“ ist bereit';
  $('lage-text').textContent = k.art === 'neu' ? 'Sie ist noch leer. Leg PixelOS und die Recovery darauf.' : !p ? 'PixelOS liegt noch nicht auf dieser Karte.' : p.fehler ? 'Die PixelOS-Datei auf der Karte ist beschädigt.' : '';
  werte($('werte'), [['Fotos', String(k.fotos)], ['Videos', String(k.videos)], ['Backups', String(k.backups)], ['Freier Platz', groesse(k.frei) + ' von ' + groesse(k.gesamt)],
    ['PixelOS auf der Karte', p ? p.fehler || p.version : 'fehlt']]);
  w.textContent = k.fotos + k.videos && p && !p.fehler ? 'Fotos ansehen' : 'Update auf die Karte legen';
  w.onclick = () => wechseln(k.fotos + k.videos && p && !p.fehler ? 'fotos' : 'update');
  $('display').setAttribute('aria-label', 'Karte ' + k.name + (p && p.version ? ' mit PixelOS ' + p.version : ''));
  zeichnen();
}

let bilder = [];
async function fotosZeigen() {
  const k = karte();
  $('gitter').replaceChildren();
  $('holen').disabled = true; $('holen').textContent = 'Neue holen';
  if (!k) { bilder = []; $('fotos-text').textContent = 'Steck zuerst die Karte ein.'; return; }
  bilder = await api('aufnahmen', { id: k.id });
  if (aktuell !== k.id) return;
  const neu = bilder.filter(b => !b.da).length;
  $('holen').textContent = neu ? mehrzahl(neu, 'neues holen', 'neue holen') : 'Alles schon geholt'; $('holen').disabled = !neu;
  $('fotos-text').textContent = bilder.length ? 'Sie werden nach ' + stand.bilder + ' kopiert. Auf der Karte wird nichts gelöscht.' : 'Auf dieser Karte sind noch keine Fotos oder Videos.';
  $('gitter').append(...bilder.slice().reverse().map(b => {
    const rahmen = el('div', { className: 'bild' }), bild = el('img', { loading: 'lazy', alt: b.name, src: '/bild?' + new URLSearchParams({ id: k.id, name: b.name, k: KEY }) });
    bild.onerror = () => bild.remove();
    rahmen.append(bild);
    if (b.art === 'video') rahmen.append(el('span', { className: 'film', textContent: 'Video, ' + groesse(b.bytes) }));
    return el('figure', { className: b.da ? '' : 'neu', title: datum(b.zeit) }, rahmen, el('figcaption', {}, el('span', { textContent: b.name }), el('span', { textContent: b.da ? 'geholt' : 'neu' })));
  }));
}
$('holen').onclick = async () => {
  const k = karte(), offen = bilder.filter(b => !b.da), p = $('fotos-lauf'), fehler = [];
  if (!k || laeuft) return;
  laeuft = true; $('holen').disabled = true; p.hidden = false; p.max = offen.length; p.value = 0;
  for (const b of offen) {
    try { await post('holen', { id: k.id, name: b.name }); } catch (e) { fehler.push(e.message); if (e.weg || !karte()) break; }
    ++p.value; $('holen').textContent = p.value + ' von ' + offen.length;
  }
  laeuft = false; p.hidden = true;
  const gut = offen.length - fehler.length;
  if (fehler.length) melden(mehrzahl(gut, 'Datei geholt', 'Dateien geholt') + ', dann: ' + fehler[0], true);
  else { froh = 60; melden(mehrzahl(gut, 'Datei geholt', 'Dateien geholt') + '.'); }
  fotosZeigen().catch(e => melden(e.message, true));
};

function programmeZeigen() {
  const k = karte();
  werte($('programme'), k ? [['PixelOS', 'PIXELOS'], ['Recovery', 'RECOVERY'], ['DOOM', 'DOOM']].map(([n, a]) => { const p = k.programme[a]; return [n, !p ? 'fehlt' : p.fehler || p.version || 'vorhanden']; }) : [['Karte', 'nicht eingesteckt']]);
}
const ANLEITUNG = {
  PixelOS: ['Karte auswerfen und in die Kamera stecken.', 'Beim Einschalten HOCH gedrückt halten.', '„PixelOS-Update“ wählen und mit JA bestätigen.'],
  Recovery: ['Karte auswerfen und in die Kamera stecken.', 'Beim Einschalten HOCH gedrückt halten.', '„Recovery-Update“ wählen und mit JA bestätigen.'],
  DOOM: ['Karte auswerfen und in die Kamera stecken.', 'In SPIELE steht DOOM. Dafür braucht es auch DOOM.WAD auf der Karte.'],
};
async function dateiPruefen(datei) {
  const platz = $('pruefung'), k = karte();
  if (!datei) return;
  if (datei.size > 8 << 20) return platz.replaceChildren(el('p', { className: 'fehler', textContent: datei.name + ': Die Datei ist zu groß.' }));
  try {
    const inhalt = await datei.arrayBuffer(), n = await post('pruefen', k ? { id: k.id } : {}, inhalt);
    const knopf = el('button', { type: 'button', className: 'haupt', textContent: 'Auf die Karte legen', disabled: !k || n.vergleich === 'gleich' });
    const kasten = el('div', { className: 'kasten' }, el('h3', { textContent: n.art + (n.version ? ' ' + n.version : '') }), el('p', { textContent: 'Die Datei ist in Ordnung und passt zu deiner Kamera (' + groesse(n.bytes) + ').' }));
    if (!k) kasten.append(el('p', { className: 'warnung', textContent: 'Steck zuerst die Karte ein und wähle die Datei dann nochmal.' }));
    if (n.vergleich === 'gleich') kasten.append(el('p', { textContent: 'Genau diese Version liegt schon auf der Karte.' }));
    if (n.vergleich === 'aelter') kasten.append(el('p', { className: 'warnung', textContent: 'Achtung: Auf der Karte liegt eine neuere Version.' }));
    kasten.append(knopf); platz.replaceChildren(kasten);
    knopf.onclick = async () => {
      if (laeuft) return;
      laeuft = true; knopf.disabled = true; knopf.textContent = 'Kopiere und prüfe …';
      try {
        const r = await post('installieren', { id: k.id }, inhalt);
        froh = 60;
        platz.replaceChildren(el('div', { className: 'kasten' }, el('h3', { textContent: r.art + (r.version ? ' ' + r.version : '') + ' liegt auf der Karte' }),
          el('p', { textContent: r.reserve ? 'Die alte Version ist als ' + r.reserve + ' noch da.' : '' }), el('ol', {}, ...ANLEITUNG[r.art].map(t => el('li', { textContent: t })))));
      } catch (e) { melden(e.message, true); knopf.disabled = false; knopf.textContent = 'Nochmal versuchen'; }
      laeuft = false; holeStand();
    };
  } catch (e) { platz.replaceChildren(el('p', { className: 'fehler', textContent: datei.name + ': ' + e.message })); }
}
$('datei').onchange = e => { dateiPruefen(e.target.files[0]); e.target.value = ''; };
for (const a of ['dragover', 'dragleave', 'drop']) $('ablage').addEventListener(a, e => { e.preventDefault(); $('ablage').classList.toggle('drueber', a === 'dragover'); if (a === 'drop') dateiPruefen(e.dataTransfer.files[0]); });
for (const a of ['dragover', 'drop']) addEventListener(a, e => e.preventDefault()); /* daneben fallen gelassen: Seite bleibt */

const INHALT = { Original: 'Original-Firmware', PixelOS: 'PixelOS', Unbekannt: 'unbekannter Inhalt', '': 'nicht vollständig oder beschädigt' };
async function backupsZeigen() {
  const k = karte(), b = await api('backups', k ? { id: k.id } : {});
  const zeile = (e, ...rest) => el('li', { className: 'b' }, el('div', {}, el('b', { textContent: e.name }), el('br'), el('span', { className: e.inhalt ? 'leise' : 'fehler', textContent: INHALT[e.inhalt] + ', ' + datum(e.zeit) })), ...rest);
  $('backups-karte').replaceChildren(...b.karte.map(e => {
    const knopf = el('button', { type: 'button', textContent: e.da ? 'Schon am PC' : 'An den PC kopieren', disabled: e.da || !e.inhalt });
    knopf.onclick = async () => {
      if (laeuft) return;
      laeuft = true; knopf.disabled = true; knopf.textContent = 'Kopiere …';
      try { const r = await post('backup', { id: k.id, name: e.name }); melden('Gesichert als ' + r.name); } catch (f) { melden(f.message, true); }
      laeuft = false; backupsZeigen().catch(f => melden(f.message, true));
    };
    return zeile(e, knopf);
  }));
  if (!b.karte.length) $('backups-karte').append(el('li', { className: 'leise', textContent: k ? 'Auf der Karte ist kein Backup.' : 'Steck zuerst die Karte ein.' }));
  $('backups-pc').replaceChildren(...b.pc.map(e => zeile(e)));
  if (!b.pc.length) $('backups-pc').append(el('li', { className: 'leise', textContent: 'Noch keins.' }));
}

function zeigen() {
  kameraZeigen(); programmeZeigen();
  (seite === 'fotos' ? fotosZeigen() : seite === 'backups' ? backupsZeigen() : Promise.resolve()).catch(e => melden(e.message, true));
}
function wechseln(s) {
  seite = s;
  for (const e of document.querySelectorAll('main > section')) e.hidden = e.id !== s;
  for (const b of document.querySelectorAll('nav button')) b.dataset.seite === s ? b.setAttribute('aria-current', 'page') : b.removeAttribute('aria-current');
  scrollTo(0, 0); zeigen();
}
for (const b of document.querySelectorAll('nav button')) b.onclick = () => wechseln(b.dataset.seite);
$('ordner-bilder').onclick = () => post('ordner', { art: 'bilder' }).catch(e => melden(e.message, true));
$('ordner-backups').onclick = () => post('ordner', { art: 'backups' }).catch(e => melden(e.message, true));
$('auswerfen').onclick = async () => {
  if (laeuft) return melden('Erst fertig kopieren lassen.', true);
  $('auswerfen').disabled = true;
  try { await post('auswerfen', { id: aktuell }); melden('Du kannst die Karte jetzt herausziehen.'); } catch (e) { melden(e.message, true); }
  $('auswerfen').disabled = false; holeStand();
};
$('karten').onchange = e => { aktuell = e.target.value; zeigen(); };

let zuletzt = '', holtGerade = false;
async function holeStand() {
  if (holtGerade) return;
  holtGerade = true;
  try {
    const n = await api('stand');
    getrennt = false;
    if (!n.karten.some(k => k.id === aktuell)) aktuell = n.karten.length ? n.karten[0].id : '';
    const text = JSON.stringify(n.karten) + aktuell;
    stand = n;
    if (text !== zuletzt && !laeuft) {
      zuletzt = text;
      $('karten').hidden = n.karten.length < 2;
      $('karten').replaceChildren(...n.karten.map(k => el('option', { value: k.id, textContent: k.name, selected: k.id === aktuell })));
      zeigen();
    }
  } catch (e) { if (!getrennt) { getrennt = true; stand.karten = []; aktuell = zuletzt = ''; kameraZeigen(); $('lage').textContent = 'Keine Verbindung zur App'; $('lage-text').textContent = e.message; } }
  holtGerade = false;
}
holeStand();
setInterval(holeStand, 3000);
