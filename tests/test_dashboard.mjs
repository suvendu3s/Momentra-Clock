import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {runInNewContext} from 'node:vm';
import {gunzipSync} from 'node:zlib';

const rawHtml = readFileSync(new URL('../main/web/index.html', import.meta.url), 'utf8');
const gzBytes = readFileSync(new URL('../main/web/index.html.gz', import.meta.url));
const gzHtml = gunzipSync(gzBytes).toString('utf8');
assert.ok(gzHtml.length < rawHtml.length, 'gzipped asset should be minified smaller than raw HTML');
assert.ok(gzHtml.includes('night-quiet-pill'), 'gzipped asset must stay in sync with Night Quiet UI');

async function verifyDashboard(label, html) {
  const script = html.match(/<script>([\s\S]*?)<\/script>/)[1];
  const nodes = new Map();
  function element(id) {
    if (!nodes.has(id)) {
      const fields = new Proxy({}, {get(target, key) {
        return target[key] ||= {value: '', disabled: false};
      }});
      nodes.set(id, {
        elements: fields, options: [], value: '', dataset: {},
        classList: {add() {}, remove() {}, toggle() {}},
        add(option) { this.options.push(option); },
        replaceChildren() {},
        querySelector() { return {disabled: false}; },
      });
    }
    return nodes.get(id);
  }
  const requests = [];
  class FormDataStub {
    constructor(form) {
      this.entries = Object.entries(form.elements).map(([name, field]) => [name, field.value]);
    }
    [Symbol.iterator]() { return this.entries[Symbol.iterator](); }
  }
  const context = {
    document: {getElementById: element, createElement: () => element('created'), documentElement: {dataset: {}}},
    localStorage: {getItem: () => null},
    Option: class { constructor(text, value) { this.text = text; this.value = value; } },
    FormData: FormDataStub,
    URLSearchParams, AbortController,
    performance: {now: () => 0},
    setTimeout() {}, clearTimeout() {}, setInterval() {},
    fetch(path, options) {
      if (path === '/api/status') return new Promise(() => {});
      requests.push({path, options});
      return Promise.resolve({ok: true, json: async () => ({ok: true})});
    },
  };
  runInNewContext(script + '\nglobalThis.setStatusForTest = value => { data = value; renderStatus(); }; globalThis.parseGifForTest = parseGifFrames;', context);

  const form = element('second-zone');
  form.elements.timezone_secondary.value = 'America/New_York';
  form.elements.timezone_secondary_enabled.value = '1';
  assert.equal(typeof form.onsubmit, 'function', `${label}: second timezone handler missing`);
  let prevented = false;
  form.onsubmit({currentTarget: form, preventDefault() { prevented = true; }});
  await new Promise(resolve => setImmediate(resolve));
  assert.ok(prevented);
  assert.equal(requests.length, 1);
  assert.equal(requests[0].path, '/api/timezones');
  assert.equal(requests[0].options.method, 'POST');
  assert.equal(requests[0].options.body.get('timezone_secondary'), 'America/New_York');
  assert.equal(requests[0].options.body.get('timezone_secondary_enabled'), '1');

  const status = {
    firmware_version: '1.6.2', timezone_primary: 'Asia/Kolkata', timezone_secondary_enabled: 1,
    format_12h: 1, quiet_enabled: 1, quiet_start_hour: 22, quiet_end_hour: 8, night_quiet_active: true,
    alarm_volume: 85, chime_volume: 25, night_brightness: 5, digit_transition: 1,
    display_mode: 1, gif_scene: 0, custom_gif_frames: 6,
    alarms: [], alarm_next_seconds: [], free_heap_bytes: 0, min_free_heap_bytes: 0,
    stopwatch_state: 0, stopwatch_ms: 0, reminder_state: 0, reminder_ms: 0,
  };
  context.setStatusForTest(status);
  const settings = element('settings');
  assert.equal(element('firmware-version').textContent, '1.6.2');
  assert.equal(settings.elements.format_12h.value, '0');
  assert.equal(settings.elements.format_12h.disabled, true);
  assert.equal(element('night-quiet-pill').textContent, 'Night Quiet: 10 PM–8 AM (Muted)');
  assert.equal(element('volume-pill').textContent, 'Vol: 25% · Alarm 85%');
  assert.match(element('gif-status').textContent, /6 custom GIF/);
  settings.elements.quiet_enabled.value = '1';
  settings.elements.quiet_start_hour.value = '22';
  settings.elements.quiet_end_hour.value = '8';
  settings.elements.chime_volume.value = '15';
  settings.elements.alarm_volume.value = '90';
  settings.elements.night_brightness.value = '4';
  settings.elements.digit_transition.value = '1';
  settings.elements.display_mode.value = '2';
  settings.elements.gif_scene.value = '3';
  settings.onsubmit({currentTarget: settings, preventDefault() {}});
  await new Promise(resolve => setImmediate(resolve));
  assert.equal(requests[1].options.body.get('format_12h'), '1');
  assert.equal(requests[1].options.body.get('quiet_enabled'), '1');
  assert.equal(requests[1].options.body.get('quiet_start_hour'), '22');
  assert.equal(requests[1].options.body.get('quiet_end_hour'), '8');
  assert.equal(requests[1].options.body.get('chime_volume'), '15');
  assert.equal(requests[1].options.body.get('alarm_volume'), '90');
  assert.equal(requests[1].options.body.get('night_brightness'), '4');
  assert.equal(requests[1].options.body.get('display_mode'), '2');
  assert.equal(requests[1].options.body.get('gif_scene'), '3');

  element('gif-clear').onclick();
  await new Promise(resolve => setImmediate(resolve));
  assert.equal(requests[2].path, '/api/gif');
  assert.equal(requests[2].options.body.length, 0);

  status.timezone_secondary_enabled = 0;
  status.quiet_enabled = 0;
  status.night_quiet_active = false;
  status.magic_enabled = 1;
  status.magic_pwm = 1;
  status.magic_playing = 1;
  status.magic_track = 3;
  context.setStatusForTest(status);
  assert.equal(settings.elements.format_12h.disabled, false);
  assert.equal(settings.elements.format_12h.value, '1');
  assert.equal(element('night-quiet-pill').textContent, 'Night Quiet: Off');
  assert.equal(element('magic-auto-pill').textContent, 'Auto Music: On');
  assert.equal(element('magic-pwm-pill').textContent, 'Mode: Passive PWM');
  assert.match(element('magic-now-pill').textContent, /Beethoven/);

  settings.elements.magic_pwm.value = '1';
  element('magic-random').onclick();
  await new Promise(resolve => setImmediate(resolve));
  assert.equal(requests[3].path, '/api/sound/test');
  assert.equal(requests[3].options.body.get('track'), '-1');
  assert.equal(requests[3].options.body.get('pwm'), '1');

  element('magic-stop').onclick();
  await new Promise(resolve => setImmediate(resolve));
  assert.equal(requests[4].path, '/api/sound/test');
  assert.equal(requests[4].options.body.get('stop'), '1');

  // Verify pure-JS GIF89a decoder extracts multiple distinct animated frames cleanly over plain HTTP
  const miniGif = new Uint8Array([
    0x47,0x49,0x46,0x38,0x39,0x61, 2,0, 2,0, 0x80,0,0,
    0,0,0, 255,255,255,
    0x21,0xf9,0x04,0x08, 10,0,0,0, 0x2c, 0,0,0,0, 2,0,2,0, 0, 2, 3, 0x04,0x80,0x02, 0,
    0x21,0xf9,0x04,0x08, 10,0,0,0, 0x2c, 0,0,0,0, 2,0,2,0, 0, 2, 3, 0x4c,0x92,0x02, 0,
    0x3b,
  ]);
  const parsed = context.parseGifForTest(miniGif);
  assert.equal(parsed.length, 2);
  assert.equal(parsed[0][0], 0);
  assert.equal(parsed[1][0], 255);
}

await verifyDashboard('raw index.html', rawHtml);
await verifyDashboard('gzip index.html.gz', gzHtml);
console.log('dashboard timezone, night quiet & jukebox submission tests passed (raw + gzip)');
