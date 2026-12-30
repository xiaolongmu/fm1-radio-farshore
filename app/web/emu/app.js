// SPDX-License-Identifier: MPL-2.0
const el = id => document.getElementById(id);
let banks, controls, lastBand, band, page, dial;
const tips = [
  'Turn SELECT to tune, press OCT − / + to seek, or choose a preset below.',
  'Use the first white key for the rod or the second for the loop. Press HOME to listen.',
  'Turn KNOB 4 to move the markers. The first two white keys select the antenna.',
  'Turn KNOB 4 to highlight a UTC offset. Press HOME to return to the dial.',
  'Tap REC for a dot or hold for a dash. Pause to finish a letter. HOME clears the text.'
];

export function attach(ctx) {
  controls = ctx;
  el('antenna').onclick = () => ctx.node.port.postMessage({type: 'app', action: 'toggleAntenna'});
  el('back').onclick = () => ctx.turn('PRESETS', -1);
  el('next').onclick = () => ctx.turn('PRESETS', 1);
  el('switch').onclick = () => ctx.turn('ALGORITHM', 1);
}

function drawList() {
  const list = el('list');
  list.replaceChildren();
  el('count').textContent = (band ? 'AM' : 'FM') + ' / 0' + banks[band].length;
  banks[band].forEach(({name,tick}, i) => {
    const button = document.createElement('button');
    const id = document.createElement('i'), value = document.createElement('b');
    id.textContent = '0' + (i+1);
    value.textContent = band ? tick : (tick/20).toFixed(1);
    button.append(id, name, value);
    button.onclick = () => { if (page === 0) controls.tap(i); };
    list.append(button);
  });
}

export function message(m) {
  if (m.banks) { banks = m.banks; lastBand = undefined; return; }
  if (m.state == null || !banks) return;
  dial = m.state & 4095;
  band = (m.state >> 12) & 1;
  const loop = (m.state >> 13) & 1;
  page = m.state >> 14;
  if (band !== lastBand) { drawList(); lastBand = band; }
  el('band').textContent = band ? 'AM' : 'FM';
  el('unit').textContent = band ? 'kHz' : 'MHz';
  el('frequency').textContent = band ? dial : (dial/20).toFixed(2);
  el('needle').hidden = false;
  el('needle').style.left = (100 * (band ? (dial-531)/1071 : (dial-1750)/410)) + '%';
  el('switch').textContent = band ? 'Switch to FM' : 'Switch to AM';
  const mismatch = band !== loop;
  el('antenna').textContent = loop ? 'Use rod antenna' : 'Use loop antenna';
  el('antenna').classList.toggle('suggested', mismatch);
  el('aerial').textContent = loop ? 'Loop antenna' : 'Rod antenna';
  el('aerial').classList.toggle('warning', mismatch);
  for (const button of document.querySelectorAll('#quick button')) button.disabled = false;
  el('guide').textContent = mismatch ?
    (band ? 'AM needs the loop antenna.' : 'FM needs the rod antenna.') +
    ' Switch antennas to hear the station clearly.' : tips[page];
  Array.from(el('list').children).forEach((b, i) => {
    b.disabled = page !== 0;
    const selected = dial === banks[band][i].tick;
    b.classList.toggle('current', selected);
    b.setAttribute('aria-current', String(selected));
  });
}
