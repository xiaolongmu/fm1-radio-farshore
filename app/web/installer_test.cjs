// SPDX-License-Identifier: MPL-2.0
// Run with Node and Playwright. Web MIDI is replaced before the page loads.
const {chromium} = require('playwright');
const assert = require('node:assert/strict');
const {pathToFileURL} = require('node:url');
const path = require('node:path');
const fs = require('node:fs');
const dir = path.resolve(__dirname, '../build');
const file = path.join(dir, 'Radio-Farshore-Installer.html');

function mockMidi() {
  const midi = {inputs:new Map(), outputs:new Map()};
  window.mock = {midi, requests:0, upgrades:0, devices:[], deny:false};
  Object.defineProperty(navigator, 'requestMIDIAccess', {value:async opts => {
    mock.requests++;
    if (mock.deny || !opts.sysex) throw new DOMException('Denied', 'NotAllowedError');
    return midi;
  }});
  mock.add = (name, id) => {
    const input = {name, state:'connected', open:async()=>{}, id};
    const reply = data => {
      const bytes = [240];
      let bits=0, count=0;
      for (const byte of data) {
        bits |= byte << count; count+=8;
        while(count>=7){bytes.push(bits&127);bits>>>=7;count-=7}
      }
      if(count) bytes.push(bits);
      input.onmidimessage({data:[...bytes,247]});
    };
    const output = {name, state:'connected', open:async()=>{}, send(packet) {
      if(packet[1]===0 && packet[2]===50) {
        const msg=Array(34).fill(0);
        msg.splice(0,3,0,89,17);
        Array.from(input.id).forEach((c,i)=>msg[6+i]=c.charCodeAt(0));
        reply(msg);
      }
      if(packet.length===6 && packet[1]===34) {
        mock.upgrades++;
        const loader=input.id.startsWith('ota-');
        const request=(top,length)=>{
          const bytes=[0,89,48,8,0,0,0,0,0,0,top,length,0,0];
          bytes.push(~(top+length)&255);
          reply(bytes);
        };
        request(0,64);
        request(loader?240:224,0);
        input.id=loader?(document.getElementById('install-view')?.shadowRoot || document).querySelector('#product').textContent:'ota-FM-1_09900';
      }
    }};
    mock.devices.push(input);
    midi.inputs.set(name,input); midi.outputs.set(name,output);
  };
}

(async()=>{
  const browser = await chromium.launch({channel:'msedge',headless:true});
  try {
    const p = await browser.newPage({viewport:{width:1300,height:900}});
    const errors=[];
    p.on('pageerror',e=>{console.error(e.message);errors.push(e.message)});
    await p.addInitScript(mockMidi);
    p.setDefaultTimeout(4000);
    if (process.argv.includes('--tabs')) {
      await p.goto(pathToFileURL(path.join(dir,'Radio-Farshore.html')).href);
      const state = (name, timeout=5000) => p.waitForFunction(n =>
        document.getElementById('install-view').shadowRoot.getElementById('state').textContent === n, name, {timeout});
      await state('Ready to connect');
      assert(await p.evaluate(()=>{
        const ids = [...document.querySelectorAll('[id]')].map(el=>el.id);
        return ids.length===new Set(ids).size && document.documentElement.scrollWidth<=innerWidth;
      }));
      const [download] = await Promise.all([p.waitForEvent('download'), p.click('#download-package')]);
      assert.deepEqual(fs.readFileSync(await download.path()), fs.readFileSync(path.join(dir,download.suggestedFilename())));
      await p.click('#open-guide');
      await p.click('#manual-dialog a[href="#manual-world-time-zones"]');
      assert(await p.evaluate(()=>document.querySelector('#manual-dialog article').scrollTop > 0));
      await p.keyboard.press('Escape');
      await p.click('#go');
      await p.waitForSelector('body.live');
      await p.click('#list button:nth-child(6)');
      await p.waitForFunction(()=>document.getElementById('frequency').textContent.includes('101.4'));
      const freq = await p.innerText('#frequency');
      await p.screenshot({path:path.join(dir,'tabs-play.png'),fullPage:true});
      await p.click('#zoom');
      await p.click('#install-tab');
      await p.waitForFunction(()=>node.context.state==='suspended');
      assert(!await p.isVisible('#scope'));
      assert.equal(await p.evaluate(()=>mock.requests),0);
      await p.screenshot({path:path.join(dir,'tabs-install.png'),fullPage:true});
      await p.evaluate(()=>mock.add('Felucca 3','FM-1_09900'));
      await p.click('#connect');
      await state('FM-1 connected');
      await p.click('#install');
      await p.click('#cancel');
      await p.click('#play-tab');
      await p.waitForFunction(()=>node.context.state==='running');
      assert.equal(await p.innerText('#frequency'),freq);
      assert(await p.isVisible('#scope'));
      await p.keyboard.press('ArrowRight');
      await p.click('#install');
      await p.click('#backup');
      await p.click('#write');
      assert(await p.isDisabled('#play-tab'));
      await state('Installation complete',20000);
      assert(await p.isEnabled('#play-tab'));
      await p.setViewportSize({width:390,height:844});
      await p.reload();
      await state('Ready to connect');
      assert(await p.isVisible('#connect'));
      assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      await p.click('#play-tab');
      assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      await p.goto(pathToFileURL(path.join(dir,'site/index.html')).href+'#manual');
      await p.waitForSelector('#manual-dialog[open]');
      await p.waitForFunction(()=>[...document.querySelectorAll('#manual-dialog img')].every(i=>i.naturalWidth>0));
      assert.equal(await p.locator('#manual-dialog img').count(),9);
      assert(await p.evaluate(()=>document.querySelector('#manual-dialog article').scrollWidth<=document.querySelector('#manual-dialog article').clientWidth));
      await p.screenshot({path:path.join(dir,'manual-mobile.png')});
      await p.click('#close-guide');
      assert.deepEqual(errors,[]);
      console.log('PASS: tabs, audio, preset, LCD, mock install lock, mobile, deep link');
      return;
    }
    const open = async () => {
      await p.goto(pathToFileURL(file).href);
      await p.waitForFunction(()=>document.querySelector('#state').textContent==='Ready to connect');
      assert.equal(await p.evaluate(()=>mock.requests),0);
    };
    const click = id=>p.click('#'+id);
    const wait = (state,timeout=4000)=>p.waitForFunction(s=>document.querySelector('#state').textContent===s,state,{timeout});
    await open();
    await p.screenshot({path:path.join(dir,'installer.png'),fullPage:true});
    assert(await p.isDisabled('#install'));
    await click('connect');await wait('Unable to connect');
    await p.evaluate(()=>mock.deny=true);
    await click('connect');await wait('Unable to connect');
    assert.match(await p.innerText('#message'),/SysEx/);
    await p.evaluate(()=>{mock.deny=false;mock.add('Felucca 3','FM-1_09900');mock.add('Felucca 4','FM-1_728')});
    await click('connect');await wait('Unable to connect');
    assert.match(await p.innerText('#message'),/More than one/);
    await open();
    await p.evaluate(()=>mock.add('Felucca 3','FM-1_09900'));
    await click('connect');await wait('FM-1 connected');
    await click('install');assert(await p.isDisabled('#write'));
    await click('backup');await click('cancel');
    assert.equal(await p.evaluate(()=>mock.upgrades),0);
    await click('install');assert(await p.isDisabled('#write'));
    await p.evaluate(()=>{mock.devices[0].state='disconnected';mock.midi.onstatechange()});
    assert(await p.isHidden('#review'));assert(await p.isDisabled('#install'));
    await open();
    await p.evaluate(()=>mock.add('Felucca 3','FM-1_09900'));
    await click('connect');await click('install');await click('backup');
    await p.evaluate(()=>mock.devices[0].id='FM-1_12345');
    await click('write');await wait('Installation not confirmed');
    assert.equal(await p.evaluate(()=>mock.upgrades),0);
    await click('connect');await click('install');await click('backup');await click('write');
    await wait('Installation complete',20000);
    assert.equal(await p.evaluate(()=>mock.upgrades),2);
    assert.equal(await p.innerText('#percent'),'100%');
    await p.locator('#restore summary').click();
    await p.setInputFiles('#stock',{name:'bad.fwsc',mimeType:'application/octet-stream',buffer:Buffer.alloc(512)});
    assert(await p.isDisabled('#stockGo'));
    assert.match(await p.innerText('#stockInfo'),/rejected/);
    await p.setViewportSize({width:390,height:844});
    assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
    const bad=fs.readFileSync(file,'utf8').replace(/(const embedded = ")(.{4})/,'$1AAAA');
    await p.setContent(bad.replace('type="module"','type="module" id="corrupt"'));
    await wait('Package unavailable');
    assert(await p.isDisabled('#connect'));
    assert.deepEqual(errors,[]);
    console.log('PASS: offline verification, permissions, device selection, cancellation, disconnect, identity change, mock transfer, restart, invalid stock, mobile, corrupt package');
  } finally { await browser.close() }
})().catch(e=>{console.error(e);process.exitCode=1});
