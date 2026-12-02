// tour.js — Recorrido guiado de 6 pasos para el primer uso.
// Por qué no es un <dialog> modal: el recorrido señala controles reales y la persona debe
// poder verlos y usarlos mientras lee; una tarjeta fija abajo a la derecha no tapa el espectro.
// No se abre solo (rompería el foco y las pruebas): la primera vez, el botón «?» lleva un punto
// de aviso, y el recorrido se lanza desde la ayuda, desde la paleta o con #tour en la URL.
import { $, $$ } from './util.js';

/** sel: control que se resalta; tab: pestaña que se muestra antes (o null).
 * El resalte es el atributo data-tour-on y no una clase: status.js reescribe className de las
 * etiquetas de la barra superior en cada mensaje de estado y una clase se perdería al segundo. */
export const STEPS = [
  { sel: '#st-dev', tab: null, title: 'De dónde viene la señal', body: 'Esta etiqueta dice si la fuente es la radio o un fichero grabado. Con un fichero (modo demostración) todo funciona igual, salvo cambiar de banda.' },
  { sel: '#spec-wrap', tab: null, title: 'Espectro y cascada', body: 'Arriba, el nivel de cada frecuencia ahora; abajo, su historia. Haz clic en un pico para sintonizarlo y usa la rueda para moverte paso a paso.' },
  { sel: '#btn-listen', tab: 'receptor', title: 'Escuchar', body: 'Pulsa Escuchar (o la barra espaciadora) para oír la frecuencia sintonizada. El modo (WFM, NFM, AM…) se elige al lado.' },
  { sel: '#tab-protocolos', tab: 'protocolos', title: 'Perfiles por banda', body: 'Un perfil deja preparados el centro, la tasa, el audio y los decodificadores de una banda. Es la forma más rápida de empezar.' },
  { sel: '#tab-decoders', tab: 'decoders', title: 'Decodificadores', body: 'Aquí aparecen los mensajes decodificados. También puedes pulsar una señal marcada en el espectro y elegir «decodificar como…».' },
  { sel: '#btn-help', tab: 'receptor', title: 'Ayuda siempre a mano', body: 'El botón «?» abre los atajos, este recorrido y el glosario de términos. Ctrl+K abre la paleta de órdenes.' },
];

let cur = -1;

function done() { try { return localStorage.getItem('tour-done') === '1'; } catch { return true; } }
function markDone() { try { localStorage.setItem('tour-done', '1'); } catch { /* sin almacenamiento */ } $('#btn-help').classList.remove('hint'); }

function show(i) {
  cur = i;
  const s = STEPS[i];
  if (s.tab) location.hash = s.tab;
  for (const e of $$('[data-tour-on]')) e.removeAttribute('data-tour-on');
  const target = $(s.sel);
  if (target) { target.setAttribute('data-tour-on', ''); target.scrollIntoView({ block: 'nearest' }); }
  $('#tour-n').textContent = `Paso ${i + 1} de ${STEPS.length}`;
  $('#tour-t').textContent = s.title;
  $('#tour-b').textContent = s.body;
  $('#tour-prev').disabled = i === 0;
  $('#tour-next').textContent = i === STEPS.length - 1 ? 'Terminar' : 'Siguiente';
}

export function startTour() {
  const d = $('#help-dlg'); if (d.open) d.close();
  $('#tour').hidden = false;
  show(0);
  $('#tour-next').focus();
}

export function endTour() {
  cur = -1;
  $('#tour').hidden = true;
  for (const e of $$('[data-tour-on]')) e.removeAttribute('data-tour-on');
  markDone();
  $('#btn-help').focus();
}

export function initTour() {
  $('#btn-tour').addEventListener('click', startTour);
  $('#tour-skip').addEventListener('click', endTour);
  $('#tour-prev').addEventListener('click', () => { if (cur > 0) show(cur - 1); });
  $('#tour-next').addEventListener('click', () => { if (cur < STEPS.length - 1) show(cur + 1); else endTour(); });
  $('#tour').addEventListener('keydown', (e) => { if (e.key === 'Escape') { e.stopPropagation(); endTour(); } });
  if (!done()) $('#btn-help').classList.add('hint');
  if (location.hash === '#tour') { location.hash = 'receptor'; startTour(); }
}
