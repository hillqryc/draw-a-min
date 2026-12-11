"""Applies the warm studio UI to draw-a-min-v4/index.html.

Only HTML/CSS and a tiny status styling helper change. Existing website logic,
Web Serial protocol, game, lab, and recording feature code stay intact.
Run from anywhere: python3 apply_design.py (place alongside index.html).
"""
from pathlib import Path
import shutil

folder = Path(__file__).resolve().parent
page = folder / 'index.html'
styles = folder / 'studio.css'
if not page.exists():
    raise SystemExit('Place apply_design.py and studio.css beside the original index.html.')
source = page.read_text(encoding='utf-8')
if 'class="brand-lockup"' in source:
    raise SystemExit('Studio design is already installed; nothing changed.')

changes = {
'''<header>
  <div>
    <h1>Draw-A-Min</h1>
    <p>Hand-controlled synth &middot; RP2350 + ToF distance sensor</p>
  </div>''': '''<header>
  <div class="brand-lockup">
    <div class="brand-mark" aria-hidden="true"></div>
    <div>
      <div class="brand-eyebrow">An instrument you draw &amp; play</div>
      <h1>Draw-A-Min</h1>
      <p>RP2350 / hand-tracked sound / custom waveforms</p>
    </div>
  </div>''',
'''<nav>
  <button class="active" data-tab="live">Play</button>
  <button data-tab="lab">Waveforms</button>
  <button data-tab="recordings">Recordings</button>
  <button data-tab="challenge">Game</button>
</nav>''': '''<nav aria-label="Instrument sections">
  <button class="active" data-tab="live"><span>01</span> Play</button>
  <button data-tab="lab"><span>02</span> Waveforms</button>
  <button data-tab="recordings"><span>03</span> Recordings</button>
  <button data-tab="challenge"><span>04</span> Gesture Hero</button>
</nav>''',
'''<section id="live">
  <div class="readout">''': '''<section id="live">
  <div class="section-head"><div><div class="section-kicker">Live instrument</div><h2>Play by feel.</h2></div><div class="section-note">Move your hand over the distance sensor to change pitch and volume. Draw a waveform on the TFT to change the sound itself.</div></div>
  <div class="readout" aria-label="Live instrument readings">''',
'''<section id="lab" class="hidden">
  <div class="panel">''': '''<section id="lab" class="hidden">
  <div class="section-head"><div><div class="section-kicker">Sound design</div><h2>Make a sound your own.</h2></div><div class="section-note">Draw one cycle, listen in the browser, and study the harmonic content. Board waveform saves arrive over serial.</div></div>
  <div class="panel">''',
'''<section id="recordings" class="hidden">
  <div class="panel">''': '''<section id="recordings" class="hidden">
  <div class="section-head"><div><div class="section-kicker">Performance archive</div><h2>Keep the good takes.</h2></div><div class="section-note">Record live sensor readings, replay a session, or export the measurements for analysis.</div></div>
  <div class="panel">''',
'''<section id="challenge" class="hidden">
  <div class="panel">''': '''<section id="challenge" class="hidden">
  <div class="section-head"><div><div class="section-kicker">Play a melody</div><h2>Gesture Hero.</h2></div><div class="section-note">Match the note with your hand. No buttons or keys required when the real instrument is connected.</div></div>
  <div class="panel">''',
}
for before, after in changes.items():
    if before not in source:
        raise SystemExit('The website structure differs from the GitHub version. Stopped safely; no files changed.\nMissing: ' + before[:75])
    source = source.replace(before, after, 1)

# Use a separate, last-loaded style sheet so original feature code is untouched.
source = source.replace('</head>', '<link rel="stylesheet" href="studio.css">\n</head>', 1)
source = source.replace('function status(s){ $(\'status\').textContent = s; }',
                        '''function status(s){ $('status').textContent = s; $('status').dataset.state = /connected/i.test(s) ? 'connected' : /demo|simulation/i.test(s) ? 'demo' : 'disconnected'; }''', 1)
source = source.replace("const C = {grid:'#e6e0d3', text:'#8a8478', ink:'#23211d', accent:'#c4532d', blue:'#2f5d8a', lane1:'#faf7f0', lane2:'#f1ece1', dim:'#b9b1a0'};",
                        "const C = {grid:'#e4d9c9', text:'#837668', ink:'#26312b', accent:'#b85f3e', blue:'#527869', lane1:'#fcf8f0', lane2:'#f2eadd', dim:'#c6b7a4'};", 1)
source = source.replace('<h2>Hand position</h2>', '<h2>Hand position / distance</h2>', 1)
source = source.replace('<h2>Knobs</h2>', '<h2>Physical controls</h2>', 1)
source = source.replace('<h2>Waveforms from the board</h2>', '<h2>Saved sound library</h2>', 1)
if not styles.exists():
    raise SystemExit('studio.css is missing; no files changed.')
backup = folder / 'index.before-studio.html'
if not backup.exists():
    shutil.copy2(page, backup)
page.write_text(source, encoding='utf-8')
print('Updated index.html. Backup saved as index.before-studio.html')
print('Your original Web Serial connection and embedded firmware are untouched.')
