// bookmarks.js — marcadores de frecuencia con nombre (persisten en el servidor: bookmarks.json).
//
// El servidor es la fuente de verdad: la lista llega en el mensaje «bookmarks» (al conectar y tras cada
// alta o baja, a todos los clientes) y se guarda en S.bookmarks. Aquí están:
//   - la tarjeta «Marcadores» del panel Receptor (alta con la frecuencia, el modo y la anchura del canal
//     actual; lista agrupada por etiqueta; ir y quitar);
//   - goToBookmark(): sintoniza el canal (y, si hace falta, el hardware) — la usan la lista, la paleta
//     de órdenes (Ctrl+K, «Ir al marcador») y el banderín dibujado sobre el espectro (spectrum.js);
//   - el aviso «session» del servidor, que restaura el canal de la sesión anterior en el primer cliente.
import { S, bus, $, h, fmtHz, toast } from './util.js';
import { send } from './ws.js';
import { setChannel } from './receiver.js';

const MODE_NAME = { wfm: 'WFM', nfm: 'NFM', am: 'AM', usb: 'USB', lsb: 'LSB', cw: 'CW' };

/** Sintoniza un marcador: frecuencia, modo y, si lo tiene, anchura. */
export function goToBookmark(b) {
  setChannel({ freq: b.freq, ...(b.mode ? { mode: b.mode } : {}), ...(b.bw ? { bw: b.bw } : {}) }, { user: true });
}

function render() {
  const list = S.bookmarks || [], box = $('#bm-list');
  $('#bm-count').textContent = String(list.length);
  const dl = $('#bm-groups');
  if (dl) dl.replaceChildren(...[...new Set(list.map((b) => b.group).filter(Boolean))].sort().map((g) => h('option', { value: g })));
  if (!list.length) { box.replaceChildren(h('p', { class: 'muted', text: 'Sin marcadores. Sintoniza algo y pulsa «Guardar frecuencia actual».' })); return; }
  const groups = new Map();
  for (const b of list) { const g = b.group || ''; if (!groups.has(g)) groups.set(g, []); groups.get(g).push(b); }
  const out = [];
  for (const [g, items] of [...groups].sort((a, b) => (a[0] === '' ? 1 : b[0] === '' ? -1 : a[0].localeCompare(b[0], 'es')))) {
    out.push(h('div', { class: 'bm-group muted', text: g || 'Sin grupo' }));
    for (const b of items) {
      out.push(h('div', { class: 'bm-item', 'data-id': b.id },
        h('button', { class: 'btn small bm-go', type: 'button', title: b.notes || 'Sintonizar', onclick: () => goToBookmark(b) },
          h('b', { text: b.name }), h('span', { class: 'mono muted', text: ` ${fmtHz(b.freq, 4)}${b.mode ? ' · ' + (MODE_NAME[b.mode] || b.mode) : ''}` })),
        h('button', { class: 'btn small bm-del', type: 'button', 'aria-label': `Quitar el marcador ${b.name}`, title: 'Quitar', text: '×', onclick: () => send({ cmd: 'bookmark_remove', id: b.id }) })));
    }
  }
  box.replaceChildren(...out);
}

function add() {
  const c = S.chan, name = $('#bm-name').value.trim() || fmtHz(c.freq, 4);
  if (!send({ cmd: 'bookmark_add', name, freq: Math.round(c.freq), mode: c.mode, bw: Math.round(c.bw), group: $('#bm-group').value.trim(), notes: $('#bm-notes').value.trim() })) { toast('Sin conexión con el servidor', 'err'); return; }
  $('#bm-name').value = ''; $('#bm-notes').value = '';
  toast(`Marcador «${name}» guardado`, 'ok');
}

export function initBookmarks() {
  $('#bm-add').addEventListener('click', add);
  $('#bm-name').addEventListener('keydown', (e) => { if (e.key === 'Enter') add(); });
  bus.on('msg:bookmarks', render);
  bus.on('bookmark-go', goToBookmark);
  // Canal restaurado de la sesión anterior (solo el primer cliente tras arrancar el servidor)
  bus.on('msg:session', (m) => { if (m.channel && m.channel.freq && m.channel.mode) setChannel({ freq: m.channel.freq, mode: m.channel.mode, ...(m.channel.bw ? { bw: m.channel.bw } : {}), squelch: m.channel.squelch ?? null }); });
  render();
}
