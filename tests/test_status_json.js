'use strict';

const assert = require('node:assert/strict');

let input = '';
process.stdin.setEncoding('utf8');
process.stdin.on('data', chunk => { input += chunk; });
process.stdin.on('end', () => {
  const rows = input.trim().split('\n').map(JSON.parse);
  assert.equal(rows.length, 2);
  const [disconnected, connected] = rows;
  assert.deepEqual(Object.keys(disconnected).sort(), [
    'alarms', 'alarm_next_seconds', 'brightness', 'buzzer_configured', 'display_ready', 'font', 'chip_id',
    'format_12h', 'firmware_version', 'free_heap_bytes', 'hourly_enabled', 'hourly_pattern', 'feedback_enabled',
    'colon_blink', 'seconds_animation',
    'timezone_primary', 'timezone_secondary', 'timezone_secondary_enabled',
    'timezone_primary_offset', 'timezone_secondary_offset',
    'magic_enabled', 'magic_pwm', 'magic_playing', 'magic_track',
    'quiet_enabled', 'quiet_start_hour', 'quiet_end_hour', 'night_quiet_active',
    'alarm_volume', 'chime_volume',
    'night_brightness', 'digit_transition', 'display_mode', 'gif_scene', 'custom_gif_frames',
    'min_free_heap_bytes', 'ringing', 'ringing_mask', 'setup_ap',
    'stopwatch_state', 'stopwatch_ms', 'reminder_state', 'reminder_ms',
    'sync_age_seconds', 'time_valid', 'unix_time', 'unix_time_ms', 'uptime_seconds',
    'wifi_connected', 'wifi_rssi', 'wifi_mac', 'local_ip',
  ].sort());
  assert.equal(disconnected.wifi_rssi, null);
  assert.equal(disconnected.firmware_version, '1.0.0');
  assert.equal(disconnected.unix_time, null);
  assert.equal(disconnected.local_ip, null);
  assert.equal(disconnected.unix_time_ms, null);
  assert.equal(disconnected.sync_age_seconds, null);
  assert.equal(disconnected.alarms.length, 5);
  assert.equal(disconnected.feedback_enabled, 1);
  assert.equal(disconnected.colon_blink, 0);
  assert.equal(disconnected.seconds_animation, 0);
  assert.equal(disconnected.timezone_primary, 'Asia/Kolkata');
  assert.equal(disconnected.timezone_primary_offset, null);
  assert.equal(disconnected.magic_enabled, 1);
  assert.equal(disconnected.magic_pwm, 0);
  assert.equal(disconnected.magic_playing, false);
  assert.equal(disconnected.magic_track, -1);
  assert.equal(disconnected.quiet_enabled, 1);
  assert.equal(disconnected.quiet_start_hour, 22);
  assert.equal(disconnected.quiet_end_hour, 8);
  assert.equal(disconnected.night_quiet_active, false);
  assert.equal(disconnected.alarm_volume, 85);
  assert.equal(disconnected.chime_volume, 25);
  assert.equal(disconnected.night_brightness, 5);
  assert.equal(disconnected.digit_transition, 1);
  assert.equal(disconnected.display_mode, 1);
  assert.equal(disconnected.gif_scene, 0);
  assert.equal(disconnected.custom_gif_frames, 0);
  assert.equal(connected.wifi_rssi, -67);
  assert.equal(connected.local_ip, '192.168.1.23');
  assert.equal(connected.chip_id, '1200000000AB');
  assert.equal(connected.wifi_mac, '34:00:00:00:00:CD');
  assert.equal(connected.unix_time, 1700000000);
  assert.equal(connected.unix_time_ms, 1700000000123);
  assert.equal(connected.sync_age_seconds, 15);
  assert.equal(connected.ringing, true);
  assert.equal(connected.feedback_enabled, 0);
  assert.equal(connected.colon_blink, 1);
  assert.equal(connected.seconds_animation, 2);
  assert.equal(connected.timezone_primary_offset, 19800);
  assert.equal(connected.timezone_secondary_offset, 0);
  assert.equal(connected.ringing_mask, 4);
  assert.equal(connected.magic_playing, true);
  assert.equal(connected.magic_track, 3);
  assert.equal(connected.night_quiet_active, true);
  assert.equal(connected.stopwatch_state, 1);
  assert.equal(connected.stopwatch_ms, 1234);
  assert.equal(connected.reminder_state, 2);
  assert.equal(connected.reminder_ms, 5000);
  assert.deepEqual(connected.alarms[2], {
    enabled: 1, hour: 7, minute: 30, repeat: 1, duration_seconds: 180,
  });
  console.log('status JSON tests passed');
});
