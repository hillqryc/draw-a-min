"""Apply the new transport and visual styling to the existing GitHub index.html."""
from pathlib import Path
import shutil
p = Path(__file__).resolve().parent / 'index.html'
s = p.read_text()
start = s.index("$('connect').onclick = async () => {")
end = s.index('\nfunction parse(s)', start)
replacement = '''$('connect').onclick = () => {
  if (port){ port.close(); port = null; mode = 'idle'; status('Disconnected'); $('connect').textContent = 'Connect board'; return; }
  stopDemo(); stopReplay(); resetLive(); mode = 'hardware';
  status('Connecting to local server');
  port = new EventSource('/events');
  $('connect').textContent = 'Disconnect';
  port.onmessage = e => {
    const msg = JSON.parse(e.data);
    if (msg.type === 'line') parse(msg.value);
    else if (msg.type === 'status') status(msg.value);
  };
  port.onerror = () => status('Server unavailable; reconnecting');
};
'''
s = s[:start] + replacement + s[end:]
# Preserve all existing instruments, game, recordings and waveform tools.
s = s.replace("Demo (fake data)", "Simulation — no hardware")
s = s.replace('115200 baud, read only', 'UART / 115200 baud / read only')
s = s.replace('Hand-controlled synth &middot; RP2350 + ToF distance sensor','Gesture synthesizer / RP2350 instrument')
s = s.replace('<h2>Hand position</h2>', '<h2>Gesture range</h2>')
s = s.replace('<h2>Knobs</h2>', '<h2>Physical controls</h2>')
s = s.replace('The page only reads from the board (115200 baud).','Live telemetry via local serial bridge (115200 baud).')
s = s.replace("v/[100,10,5][i]", "v/[100,10,5][i]")
css = '''
:root{--bg:#eeeae0;--paper:#faf8f1;--ink:#20231f;--muted:#666b62;--line:#c9c9bb;--accent:#b64b2c;--blue:#42685e}
body{font:15px/1.5 -apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif}
main{max-width:1320px;padding:30px 32px 42px}
header{padding:0 0 20px;border-bottom:1px solid var(--ink)}
h1{font:800 clamp(38px,6vw,68px)/.95 -apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif;letter-spacing:-.075em}
header p{font-size:12px;letter-spacing:.08em;text-transform:uppercase;margin-top:12px}
button,select{border-radius:2px;padding:9px 14px;border-color:var(--line)}
button.primary{background:var(--ink);color:var(--paper)}
button:focus-visible,select:focus-visible,input:focus-visible{outline:2px solid var(--accent);outline-offset:3px}
nav{margin:20px 0;gap:18px}nav button{border:0;border-radius:0;padding:10px 0 12px}nav button.active{background:none;border-bottom:3px solid var(--accent);color:var(--ink)}
.panel{border-radius:0;padding:20px;border:1px solid var(--line)}
h2{font-size:11px;text-transform:uppercase;letter-spacing:.13em;margin-bottom:14px}
.readout{background:#202923;color:#f8f4e7;border:0;border-radius:0;margin-bottom:20px;grid-template-columns:1.35fr 1fr 1fr 1fr}
.readout>div{padding:24px 22px;border-color:#46534a}
.readout .label,.readout small{color:#bdc7b9}.readout .label{text-transform:uppercase;letter-spacing:.12em;font-size:10px}
.readout .value{font-size:clamp(24px,4vw,48px);letter-spacing:-.06em;font-weight:500}.readout>div:first-child .value{color:#f4b478;font-size:clamp(38px,6vw,72px)}
#shape{font-size:clamp(18px,2.6vw,34px);overflow-wrap:anywhere}
progress{accent-color:#f4b478;height:8px}.two{gap:20px;margin-bottom:20px}canvas{height:210px}
#hand{height:220px}#wave{background:#f3efe5;border:1px solid var(--line)}
.knobs{gap:36px}.dial{width:64px;height:64px;background:#e5e2d7;border:2px solid #41473e}.dial:before{left:29px;top:5px;height:20px;transform-origin:1px 25px}
.gallery article{border-radius:0}.gameStats{border-bottom:1px solid var(--line);padding-bottom:12px}footer{letter-spacing:.035em}
@media(max-width:700px){main{padding:18px 14px}.readout{grid-template-columns:1fr 1fr}.readout>div{padding:16px}.two{grid-template-columns:1fr}nav{gap:12px}}
'''
s = s.replace('</style>', css+'\n</style>', 1)
s = s.replace("const C = {grid:'#e6e0d3', text:'#8a8478', ink:'#23211d', accent:'#c4532d', blue:'#2f5d8a', lane1:'#faf7f0', lane2:'#f1ece1', dim:'#b9b1a0'};", "const C = {grid:'#d9d9cd', text:'#666b62', ink:'#20231f', accent:'#b64b2c', blue:'#42685e', lane1:'#faf8f1', lane2:'#eae8de', dim:'#b9b9aa'};")
backup = p.with_name('index.original.html')
if not backup.exists(): shutil.copy2(p, backup)
p.write_text(s)
print('Updated index.html; original saved as index.original.html')
