// SPDX-License-Identifier: MPL-2.0
const el = id => document.getElementById(id);
let banks, controls, lastBand, band, page, dial;
const tips = [
  '转动 SELECT 微调频率，按 OCT − / + 搜台。点击下方电台可直接收听。',
  '按左起第一枚白键选择拉杆，第二枚选择环形天线。按 HOME 返回。',
  '转动第四个旋钮移动测量点，前两枚白键切换天线。按 HOME 返回。',
  '转动第四个旋钮，在地图上查看不同时区。按 HOME 返回。',
  '短按 REC 输入点，长按输入划。停顿后自动识别字母。按 HOME 返回。'
];

export function attach(ctx) {
  controls = ctx;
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
  el('switch').textContent = band ? '切换 FM' : '切换 AM';
  for (const button of document.querySelectorAll('#quick button')) button.disabled = false;
  el('guide').textContent = band !== loop && page <= 1 ?
    (band ? 'AM 需要环形天线。' : 'FM 需要拉杆天线。') +
    (page ? '' : '按 ENV，') + (band ? '按第二枚白键' : '按第一枚白键') + '，再按 HOME 返回。' : tips[page];
  Array.from(el('list').children).forEach((b, i) => {
    b.disabled = page !== 0;
    const selected = dial === banks[band][i].tick;
    b.classList.toggle('current', selected);
    b.setAttribute('aria-current', String(selected));
  });
}
