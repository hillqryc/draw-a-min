#!/usr/bin/env python3
"""Add a serial-driven visualizer to Draw-A-Min's Play page.
Usage: python3 apply_audio_visualizer.py --check | (no argument)
Run from repo root or draw-a-min-v4. A timestamped backup is made on apply.
"""
from pathlib import Path
from datetime import datetime
import argparse
import sys

MARKER = 'drawamin-live-visualizer-v2'
STYLE = '''
<!-- drawamin-live-visualizer-v2 -->
<style>
  .dam-viz { margin: 0 0 14px; overflow: hidden; }
  .dam-viz-head { display:flex; align-items:baseline; justify-content:space-between; flex-wrap:wrap; gap:10px; margin-bottom:8px; }
  .dam-viz-title { font:600 21px Georgia,serif; letter-spacing:-.025em; margin:0; }
  .dam-viz-detail { font:12px ui-monospace,Menlo,monospace; color:#777269; }
  #damLiveViz { width:100%; height:156px; display:block; background:#2c4235; border-radius:9px; }
  .dam-viz-foot { display:flex; justify-content:space-between; margin-top:9px; font-size:11px; color:#777269; flex-wrap:wrap; gap:5px; }
</style>
'''
PANEL = '''
  <!-- drawamin-live-visualizer-panel -->
  <div class="panel dam-viz">
    <div class="dam-viz-head"><h2 class="dam-viz-title">Live sound</h2><span id="damVizNote" class="dam-viz-detail">Waiting for a note</span></div>
    <canvas id="damLiveViz" aria-label="Animated equalizer bars based on live pitch and volume readings"></canvas>
    <div class="dam-viz-foot"><span>Equalizer-style animation from pitch + volume</span><span>Not a microphone recording</span></div>
  </div>
'''
SCRIPT = r'''
<!-- drawamin-live-visualizer-script -->
<script>
(() => {
  'use strict';
  const canvas = document.getElementById('damLiveViz');
  const label = document.getElementById('damVizNote');
  if (!canvas || !label) return;

  let incomingHz = 0, incomingLevel = 0, incomingNote = '', lastReading = 0;
  let shownLevel = 0, shownHz = 330, phase = 0, lastFrame = 0;
  function acceptReading(s) {
    if (!s || !Number.isFinite(+s.hz) || !Number.isFinite(+s.volume)) return;
    const hz = +s.hz, volume = +s.volume;
    incomingHz = Math.max(0, hz);
    incomingLevel = Math.max(0, Math.min(1, volume / 100));
    incomingNote = String(s.note || '').trim();
    lastReading = performance.now();
  }

  // The existing website calls sample(s) for both Web Serial and the Flask bridge.
  if (typeof sample === 'function') {
    const earlierSample = sample;
    sample = function(s) {
      earlierSample(s);
      acceptReading(s);
    };
  }
  // Keep the visualization silent when firmware reports that playback stopped.
  if (typeof parse === 'function') {
    const earlierParse = parse;
    parse = function(line) {
      earlierParse(line);
      if (/^Playback stopped\s*$/i.test(String(line))) {
        incomingLevel = 0;
        lastReading = 0;
      }
    };
  }

  function animate(now) {
    requestAnimationFrame(animate);
    if (document.getElementById('live')?.classList.contains('hidden')) {
      lastFrame = now;
      return;
    }
    const dt = Math.min(.05, Math.max(0, (now - (lastFrame || now)) / 1000));
    lastFrame = now;

    const live = lastReading && now - lastReading < 900;
    const goal = live ? Math.pow(incomingLevel, 0.7) : 0;
    // Smooth attack and release without making the display feel sluggish.
    const speed = goal > shownLevel ? 12 : 5;
    shownLevel += (goal - shownLevel) * (1 - Math.exp(-speed * dt));
    if (incomingHz > 0) shownHz += (incomingHz - shownHz) * (1 - Math.exp(-10 * dt));
    // This is an equalizer-style animation driven by serial telemetry,
    // not an FFT or microphone measurement of the speaker's output.
    phase += dt * (3.0 + Math.max(0, shownHz) / 180);

    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const rect = canvas.getBoundingClientRect();
    if (rect.width < 1) return;
    const w = rect.width, h = rect.height;
    const pixelW = Math.round(w * dpr), pixelH = Math.round(h * dpr);
    if (canvas.width !== pixelW || canvas.height !== pixelH) {
      canvas.width = pixelW; canvas.height = pixelH;
    }
    const c = canvas.getContext('2d');
    c.setTransform(dpr, 0, 0, dpr, 0, 0);
    c.clearRect(0, 0, w, h);

    const pad = 17, gap = 5;
    const count = Math.max(16, Math.min(52, Math.floor(w / 17)));
    const bw = (w - 2 * pad - gap * (count - 1)) / count;
    const baseline = h - 19;
    const maximum = h - 40;
    const pitch = Math.max(0, Math.min(1, (shownHz - 240) / 310));
    const peak = (0.17 + pitch * 0.66) * (count - 1);
    const spread = 0.17 * count;
    const gradient = c.createLinearGradient(0, baseline, 0, baseline - maximum);
    gradient.addColorStop(0, '#6d9d85');
    gradient.addColorStop(0.55, '#a6c5a9');
    gradient.addColorStop(1, '#f1b48a');
    c.fillStyle = gradient;
    for (let i = 0; i < count; i++) {
      const x = pad + i * (bw + gap);
      const distance = (i - peak) / spread;
      const shape = 0.15 + 0.85 * Math.exp(-0.5 * distance * distance);
      const ripple = 0.75 + 0.25 * Math.sin(phase * 1.8 + i * 0.65);
      const jitter = 0.88 + 0.12 * Math.sin(phase * 2.7 - i * 1.23);
      const height = 2 + maximum * shownLevel * shape * ripple * jitter;
      c.globalAlpha = shownLevel > 0.008 ? 1 : 0.35;
      c.fillRect(x, baseline - height, Math.max(2, bw), height);
    }
    c.globalAlpha = 1;
    if (live && shownLevel > .01) {
      label.textContent = (incomingNote || 'NOTE') + '  ·  ' + Math.round(shownHz) + ' Hz';
    } else {
      label.textContent = 'Waiting for a note';
    }
  }
  requestAnimationFrame(animate);
})();
</script>
'''

def get_target():
    cwd = Path.cwd()
    candidates = [cwd / 'draw-a-min-v4' / 'index.html', cwd / 'index.html', cwd.parent / 'draw-a-min-v4' / 'index.html']
    return next((p for p in candidates if p.is_file()), candidates[0])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='Check compatibility without editing')
    args = parser.parse_args()
    target = get_target()
    if not target.exists():
        print(f'ERROR: Cannot find {target}. Run from draw-a-min or draw-a-min-v4.', file=sys.stderr)
        return 1
    old = target.read_text(encoding='utf-8')
    if 'drawamin-live-visualizer-v1' in old:
        print('ERROR: The earlier waveform visualizer is installed. Restore the backup made by that script first, then rerun this version.', file=sys.stderr)
        return 1
    if MARKER in old:
        print('Already installed. No changes made.')
        return 0
    checks = {
        'Play section': '<section id="live">' in old,
        'Existing live sensor readout': 'id="distanceChart"' in old,
        'Existing note handler': 'function sample(s)' in old,
        'Website script': '</body>' in old,
        'HTML head': '</head>' in old,
    }
    for name, passed in checks.items():
        print(('OK' if passed else 'MISSING') + ': ' + name)
    if not all(checks.values()):
        print('ERROR: Website structure differs. No changes made.', file=sys.stderr)
        return 1
    if args.check:
        print('Compatibility check passed. Run again without --check to install.')
        return 0
    new = old.replace('</head>', STYLE + '</head>', 1)
    new = new.replace('  <div class="two">\n    <div class="panel"><h2>Pitch (Hz)', PANEL + '\n  <div class="two">\n    <div class="panel"><h2>Pitch (Hz)', 1)
    if PANEL not in new:
        # Compatible with variations of the layout as long as live section is present.
        new = new.replace('<section id="live">', '<section id="live">\n' + PANEL, 1)
    new = new.replace('</body>', SCRIPT + '\n</body>', 1)
    backup = target.with_name('index.html.backup-' + datetime.now().strftime('%Y%m%d-%H%M%S'))
    backup.write_text(old, encoding='utf-8')
    target.write_text(new, encoding='utf-8')
    print(f'Updated: {target}\nBackup: {backup}\nRefresh your site with Cmd+Shift+R. No firmware upload required.')
    return 0

if __name__ == '__main__':
    sys.exit(main())
