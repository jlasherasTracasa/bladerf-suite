// history.js — «Buscar en el histórico»: consulta el registro de eventos del servidor (GET /api/events).
//
// El servidor guarda cada evento en un fichero JSONL por día (con límite de disco) y lo consulta sin
// cargarlo entero: devuelve una página y un cursor opaco ("next"). Aquí se pide por rango de fechas y se
// reutilizan los filtros de la lista de eventos (protocolo y texto). Las fechas son locales: «hasta»
// incluye el día entero. «Más» pide la página siguiente con el cursor.
import { S, $, h, fmtHz, fmtTime, toast } from './util.js';

const PAGE = 100;
let cursor = null, shown = 0, busy = false;

function query(more) {
  const p = new URLSearchParams();
  const from = $('#ev-h-from').value, to = $('#ev-h-to').value, proto = $('#ev-filter').value, q = $('#ev-search').value.trim();
  if (from) p.set('from', from);
  if (to) p.set('to', to);
  if (proto) p.set('proto', proto);
  if (q) p.set('q', q);
  p.set('limit', String(PAGE));
  if (more && cursor) p.set('cursor', cursor);
  return '/api/events?' + p.toString();
}

function row(ev) {
  const m = ev.msg || {}, d = S.decoders.find((x) => x.id === ev.proto);
  return h('div', { class: 'ev compact', tabindex: 0, title: JSON.stringify(ev, null, 1) },
    h('span', { class: 't', text: new Date(ev.t * 1000).toLocaleString('es-ES', { hour12: false, day: '2-digit', month: '2-digit', hour: '2-digit', minute: '2-digit', second: '2-digit' }) }),
    h('b', { text: d ? d.name : ev.proto }), h('span', { class: 'f', text: fmtHz(ev.freq, 3) }),
    h('span', { class: 'x', text: m.text != null ? m.text : JSON.stringify(m) }));
}

async function run(more) {
  if (busy) return;
  busy = true;
  const info = $('#ev-h-info'), list = $('#ev-h-list');
  info.textContent = 'Buscando…';
  try {
    const r = await fetch(query(more), { cache: 'no-store' });
    const j = await r.json();
    if (!r.ok) { info.textContent = j.error || `Error ${r.status}`; if (!more) list.replaceChildren(); return; }
    if (!more) { list.replaceChildren(); shown = 0; }
    const rows = (j.events || []).map(row);
    list.append(...rows);
    shown += rows.length;
    cursor = j.next || null;
    $('#ev-h-more').hidden = !cursor;
    info.textContent = shown ? `${shown} ${shown === 1 ? 'evento' : 'eventos'}${cursor ? (j.partial ? ' · búsqueda parcial, pulsa «Más» para seguir' : ' · hay más') : ''}` : 'Sin resultados en ese rango.';
    if (!shown) list.replaceChildren(h('p', { class: 'muted', text: 'Ningún evento coincide. Prueba con otro rango o quita los filtros de protocolo y texto.' }));
  } catch {
    info.textContent = 'No se pudo consultar el histórico';
    toast('No se pudo consultar el histórico de eventos', 'err');
  } finally { busy = false; }
}

export function initHistory() {
  const day = (d) => `${d.getFullYear()}-${String(d.getMonth() + 1).padStart(2, '0')}-${String(d.getDate()).padStart(2, '0')}`;
  $('#ev-h-from').value = day(new Date(Date.now() - 6 * 86400000));
  $('#ev-h-to').value = day(new Date());
  $('#ev-h-go').addEventListener('click', () => run(false));
  $('#ev-h-more').addEventListener('click', () => run(true));
  $('#ev-h-clear').addEventListener('click', () => { $('#ev-h-list').replaceChildren(); $('#ev-h-info').textContent = ''; $('#ev-h-more').hidden = true; cursor = null; shown = 0; });
  void fmtTime;
}
