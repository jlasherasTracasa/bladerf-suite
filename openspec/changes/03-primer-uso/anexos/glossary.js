// glossary.js — Glosario emergente: los términos de radio de la interfaz, explicados en una frase.
// Por qué: la interfaz usa palabras de oficio (dBFS, squelch, CFAR…) que una persona sin
// experiencia no conoce. Cada término remite al apartado de la guía (docs/uso/GUIA.md) donde se
// usa. El servidor no sirve docs/, así que la referencia es texto, no un enlace.
import { $, h } from './util.js';

/** id: clave estable (la usan data-term y las pruebas); term: como se ve; def: una o dos frases; guide: apartado de la guía. */
export const TERMS = [
  { id: 'iq', term: 'IQ (muestras)', def: 'Los dos números (I y Q) que describen la señal de radio en cada instante. Con ellos se puede reconstruir cualquier modulación dentro del ancho de banda capturado.', guide: '§10 Grabar' },
  { id: 'dbfs', term: 'dBFS', def: 'Nivel en decibelios respecto al máximo que admite el conversor del equipo (fondo de escala). 0 dBFS es el tope; una señal normal queda entre −80 y −20 dBFS.', guide: '§2 Receptor' },
  { id: 'squelch', term: 'Squelch (silenciador)', def: 'Umbral de nivel: por debajo, el audio se calla para no oír el ruido de fondo. El indicador SQL se enciende cuando la señal lo supera.', guide: '§2 Receptor' },
  { id: 'ganancia', term: 'Ganancia', def: 'Amplificación del receptor antes de digitalizar. Poca ganancia esconde las señales débiles; demasiada satura el equipo con las fuertes.', guide: '§5 Hardware' },
  { id: 'tasa', term: 'Tasa de muestreo', def: 'Muestras por segundo que entrega el equipo. Fija el ancho de banda que se ve de una vez: 2,4 Msps muestran 2,4 MHz alrededor del centro.', guide: '§5 Hardware' },
  { id: 'centro', term: 'Frecuencia central', def: 'Frecuencia a la que está sintonizado el equipo. Todo lo que se escucha o decodifica debe caer dentro de la banda capturada alrededor de ella.', guide: '§4 Fuera de banda' },
  { id: 'cascada', term: 'Cascada', def: 'Historia del espectro: cada línea es un instante y el color es el nivel. Deja ver señales breves que en el espectro pasan inadvertidas.', guide: '§2 Receptor' },
  { id: 'fft', term: 'FFT', def: 'Cálculo que convierte las muestras en espectro. Más puntos dan más detalle en frecuencia a cambio de más trabajo.', guide: '§5 Hardware' },
  { id: 'cfar', term: 'CFAR (detector de señales)', def: 'Método que marca una señal cuando sobresale del ruido de su alrededor una cantidad fija, de modo que el umbral se adapta solo a cada zona del espectro.', guide: '§7 Decodificadores' },
  { id: 'snr', term: 'SNR', def: 'Relación entre la potencia de la señal y la del ruido, en dB. Cuanto mayor, más fácil es decodificar; por debajo de unos 10 dB casi todos los protocolos fallan.', guide: '§7 Decodificadores' },
  { id: 'decodificador', term: 'Decodificador', def: 'Programa que convierte una señal de un protocolo concreto (AIS, ADS-B, RDS…) en mensajes legibles. Solo publica los mensajes que pasan su comprobación de errores.', guide: '§7 Decodificadores' },
  { id: 'perfil', term: 'Perfil', def: 'Ajuste preparado para una banda: frecuencia central, tasa, modo de audio y decodificadores. Es la forma más rápida de empezar.', guide: '§6 Perfiles' },
  { id: 'sigmf', term: 'SigMF', def: 'Formato abierto de grabación: un fichero .sigmf-data con las muestras y un .sigmf-meta con la frecuencia, la tasa y la fecha.', guide: '§10 Grabar' },
  { id: 'replay', term: 'Reproducción (--replay)', def: 'El servidor lee una grabación en bucle en lugar de la radio. Sirve para probar sin equipo; no se puede cambiar la frecuencia ni la ganancia.', guide: '§10 Grabar' },
];

function render(q) {
  const k = (q || '').trim().toLowerCase();
  const list = TERMS.filter((t) => !k || (t.term + ' ' + t.def).toLowerCase().includes(k));
  const out = list.flatMap((t) => [
    h('dt', { id: 'gl-' + t.id, text: t.term }),
    h('dd', {}, t.def + ' ', h('span', { class: 'muted', text: `Guía de uso, ${t.guide}.` })),
  ]);
  if (!out.length) out.push(h('dd', { class: 'muted', text: 'Ningún término coincide con la búsqueda.' }));
  $('#gloss-list').replaceChildren(...out);
}

/** Abre el glosario; con id, resalta ese término y lo deja a la vista. */
export function openGlossary(id) {
  const dlg = $('#gloss-dlg');
  $('#gloss-q').value = '';
  render('');
  if (!dlg.open) dlg.showModal();
  const el = id && document.getElementById('gl-' + id);
  if (el) { el.classList.add('sel'); el.scrollIntoView({ block: 'center' }); }
}

export function initGlossary() {
  $('#gloss-q').addEventListener('input', (e) => render(e.target.value));
  $('#btn-gloss').addEventListener('click', () => { $('#help-dlg').close(); openGlossary(); });
  // Cualquier elemento con data-term="<id>" abre el glosario en ese término.
  document.addEventListener('click', (e) => {
    const t = e.target.closest && e.target.closest('[data-term]');
    if (t) openGlossary(t.dataset.term);
  });
}
