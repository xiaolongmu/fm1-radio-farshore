// SPDX-License-Identifier: MPL-2.0
// Uses the fm1-base transport and package checks inlined by installer.py.
const uiRoot = document.getElementById("install-view")?.shadowRoot || document;
const $ = id => uiRoot.getElementById(id);
let midi, radio, stock, current, pending, busy = false, writing = false;
const log = line => {
  const box = $('log');
  box.textContent += new Date().toLocaleTimeString() + '  ' + line + '\n';
  box.scrollTop = box.scrollHeight;
};
function status(title, message, tone = '') {
  $('state').textContent = title;
  $('state').dataset.tone = tone;
  $('message').textContent = message;
  log(title + ' — ' + message);
}
function progress(value) {
  $('bar').value = Math.round(value);
  $('percent').textContent = $('bar').value + '%';
}
function refresh() {
  document.getElementById("play-tab")?.toggleAttribute("disabled", writing);
  const blocked = busy || !radio || !navigator.requestMIDIAccess;
  $('connect').disabled = blocked;
  $('connect').textContent = current ? 'Check again' : 'Connect FM-1';
  $('install').disabled = blocked || !current || current.open || current.foreign;
  $('stock').disabled = blocked;
  $('stockGo').disabled = blocked || !current || !stock;
  $('install').classList.toggle('primary', !$('install').disabled);
  $('connect').classList.toggle('primary', $('install').disabled);
}
function resetDevice() {
  current = null;
  pending = null;
  $('review').close();
  refresh();
}
async function validate(raw, original) {
  const product = productOf(raw);
  const digest = await sha256hex(raw);
  if (original) {
    if (!IS_STOCK(product) || !stockChecksum(product, raw.length, digest))
      throw new Error('Choose an original FM-1 V15 or V16 package.');
  } else if (digest !== meta.sha256 || raw.length !== meta.size || product !== meta.product) {
    throw new Error('The firmware does not match this installer.');
  }
  const image = logicalImage(raw);
  checkUfw(image);
  return {product, image, digest, original};
}

// Bind discovery to one responding FM-1. Recheck the same two port objects
// and identity after confirmation, before handing off to the updater.
class RadioUpdater extends Updater {
  async identify() {
    const found = [];
    for (const name of this.ports()) {
      if (!this.usual(name)) continue;
      const dev = await super.find(null, name);
      if (!dev) continue;
      dev.link.close();
      if (!['FM-1','ota-FM-1','ota-FM1C'].includes(dev.id.model)) continue;
      const {input, output} = dev.link;
      if (pairs(this.access).filter(p => p.name === name || p.output === output).length !== 1)
        throw new Error('Ambiguous MIDI ports. Connect only one FM-1 and try again.');
      found.push({name, input, output, text: dev.id.text, open: dev.id.open,
        loader: IS_OTA(dev.id), foreign: IS_MVAVE_LOADER(dev.id)});
    }
    if (found.length > 1) throw new Error('More than one FM-1 answered. Leave only the intended device connected.');
    if (!found.length) throw new Error('No FM-1 answered. Check the USB data cable and close other MIDI apps.');
    return found[0];
  }
  async find(filter, only) {
    if (!this.expected) return super.find(filter, only);
    const old = this.expected;
    const dev = await super.find(filter, old.name);
    if (!dev || dev.id.text !== old.text || dev.link.input !== old.input || dev.link.output !== old.output) {
      if (dev) dev.link.close();
      throw new Error('Device changed. Connect again and review the target.');
    }
    this.expected = null; // USB ports may change when the FM-1 reboots.
    return dev;
  }
}
function updater() {
  const up = new RadioUpdater(midi, log);
  up.setNames(['radio farshore','radio-farshore']);
  return up;
}
$('connect').onclick = async () => {
  if (busy || !radio) return;
  busy = true;
  resetDevice();
  progress(0);
  status('Connecting', 'Allow MIDI access to identify your FM-1.', 'busy');
  try {
    midi = await navigator.requestMIDIAccess({sysex:true});
    midi.onstatechange = () => {
      if (!current || writing) return;
      if ([current.input, current.output].some(port => port.state === 'disconnected')) {
        resetDevice();
        status('Device disconnected', 'Reconnect your FM-1 and check again.', 'bad');
      }
    };
    current = await updater().identify();
    const info = current.name + ' · ' + current.text;
    if (current.foreign || current.open)
      status('Restore stock firmware first', info + '. Use the M-VAVE restore option below.', 'bad');
    else status(current.loader ? 'Update mode detected' : 'FM-1 connected', info, 'good');
  } catch (e) {
    status('Unable to connect', e.name === 'NotAllowedError' || e.name === 'SecurityError'
      ? 'Allow MIDI and SysEx access in your browser settings, then try again.' : e.message, 'bad');
  } finally { busy = false; refresh(); }
};
$('stock').onchange = async () => {
  const file = $('stock').files[0];
  stock = null;
  $('stockInfo').textContent = '';
  if (!file) { refresh(); return; }
  busy = true; refresh();
  try {
    if (!Object.values(STOCK_FILES).some(p => p.size === file.size)) throw new Error('Unexpected package size.');
    stock = await validate(new Uint8Array(await file.arrayBuffer()), true);
    $('stockInfo').textContent = stock.product + ' · Original package verified.';
  } catch (e) { $('stockInfo').textContent = 'File rejected. ' + e.message; }
  finally { busy = false; refresh(); }
};
function review(pkg) {
  if (busy || !current || !pkg) return;
  pending = pkg;
  $('reviewTitle').textContent = pkg.original ? 'Restore M-VAVE firmware?' : 'Install Radio Farshore v' + meta.version + '?';
  $('target').textContent = current.name + '\nCurrent   ' + current.text + '\nTarget    ' + pkg.product;
  $('write').textContent = pkg.original ? 'Restore firmware' : current.loader ? 'Resume install' : 'Install firmware';
  $('backup').checked = false;
  $('write').disabled = true;
  $('review').showModal();
}
$('install').onclick = () => review(radio);
$('stockGo').onclick = () => review(stock);
$('backup').onchange = () => { $('write').disabled = !$('backup').checked; };
$('cancel').onclick = () => $('review').close();
$('review').onclose = () => { pending = null; };
window.addEventListener('beforeunload', e => { if (writing) { e.preventDefault(); e.returnValue = ''; } });

function steps(image) {
  // Same two transfer estimates as fm1-base's web installer.
  const parts = ufwEntries(image), loader = parts[100], flash = parts[0];
  const check = 0x800 + (loader ? loader.len - 0x20 : 0);
  const transfer = flash && flash.len > 0x4000 && flash.len <= 0x100000
    ? 0x420 + 2*flash.len - 0x4000 : image.length;
  const total = check + transfer;
  let last;
  return (stage, count, bytes, percent) => {
    if (stage === 'done') return; // Verify the returned identity first.
    const title = {start:'Starting', verify:'Checking device', loader:'Waiting for update mode',
      write:'Writing firmware', reboot:'Verifying restart'}[stage];
    if (stage !== last && title) status(title, 'Keep the FM-1 powered on and connected by USB.', 'busy');
    last = stage;
    if (stage === 'verify') progress(100*Math.min(bytes,check)/total);
    if (stage === 'write') progress(Math.min(99, 100*(check+(percent == null ? bytes : percent*transfer/100))/total));
    if (stage === 'reboot') progress(99);
  };
}
$('write').onclick = async () => {
  if (busy || !pending || !current || !$('backup').checked || !$('review').open) return;
  const pkg = pending, target = current;
  writing = busy = true;
  $('review').close();
  refresh(); progress(0);
  status('Rechecking FM-1', target.name + ' · ' + target.text, 'busy');
  try {
    const up = updater(), check = await up.identify();
    if (check.text !== target.text || check.input !== target.input || check.output !== target.output)
      throw new Error('Device changed. Connect again to review the target.');
    up.expected = target;
    const step = steps(pkg.image);
    if (target.loader) {
      if (!await up.resume(pkg.image, step, pkg.product)) throw new Error('Update did not finish. Check the connection.');
    } else {
      const result = await up.install(pkg.image, pkg.product, step, pkg.digest);
      if (result !== pkg.product) throw new Error('Could not verify the installed firmware.');
    }
    progress(100);
    status('Installation complete', 'Your FM-1 restarted and reported ' + pkg.product + '.', 'good');
  } catch (e) {
    const message = {noreturn:'Restart not confirmed. Check the FM-1 display and reconnect to verify its firmware ID.',
      mismatch:'Unexpected firmware ID after restart. Reconnect to check the device.',
      foreign:'This loader requires M-VAVE firmware. Restore the original firmware first.'};
    status('Installation not confirmed', message[e.code] || e.message, 'bad');
  } finally { writing = busy = false; resetDevice(); }
};

$('product').textContent = meta.product;
$('size').textContent = meta.size.toLocaleString('en-US') + ' bytes';
$('hash').textContent = meta.sha256;
refresh();
try {
  if (!window.isSecureContext || !crypto.subtle) throw new Error('Use HTTPS, localhost or the offline installer in Chrome or Edge.');
  const bytes = Uint8Array.from(atob(embedded), c => c.charCodeAt(0));
  radio = await validate(bytes, false);
  const download = document.getElementById('download-package');
  if (download) {
    download.href = URL.createObjectURL(new Blob([bytes], {type:'application/octet-stream'}));
    download.removeAttribute('aria-disabled');
  }
  $('integrity').textContent = 'Verified';
  if (!navigator.requestMIDIAccess) status('Web MIDI unavailable', 'Open this installer in desktop Chrome or Edge.', 'bad');
  else status('Ready to connect', 'Connect one FM-1 by USB, then check the device.', 'good');
} catch (e) {
  $('integrity').textContent = 'Unavailable';
  status('Package unavailable', e.message, 'bad');
}
refresh();
