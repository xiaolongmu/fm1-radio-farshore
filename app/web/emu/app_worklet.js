// SPDX-License-Identifier: MPL-2.0
// Exchange only changed receiver state, outside the sample loop.
globalThis.fm1App = {
  load(fm) {
    const {ex, mem} = fm;
    ex.radio_seed_session(Math.floor(Math.random() * 0x100000000));
    const view = new DataView(mem.buffer);
    const banks = [0, 1].map(band => Array.from({length: ex.radio_count(band)}, (_, i) => {
      const ptr = ex.radio_preset(band, i);
      // wasm32 Station { int tick, voice; const char *name; }
      let addr = view.getUint32(ptr + 8, true), name = '';
      for (let c; (c = view.getUint8(addr++));) name += String.fromCharCode(c);
      return { tick: view.getInt32(ptr, true), name };
    }));
    fm.port.postMessage({type: 'app', banks});
  },
  message(fm, msg) {
    if (msg.action === 'toggleAntenna') fm.ex.radio_toggle_antenna();
  },
  process(fm) {
    const state = fm.ex.radio_state();
    if (state === fm.lastDial) return;
    fm.lastDial = state;
    fm.port.postMessage({type: 'app', state});
  }
};
