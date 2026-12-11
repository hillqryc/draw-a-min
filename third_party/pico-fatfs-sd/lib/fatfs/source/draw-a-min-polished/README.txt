DRAW-A-MIN / STUDIO DESIGN

1. In your GitHub repo, open draw-a-min-v4.
2. Copy studio.css and apply_design.py into that folder alongside index.html.
3. Run: python3 apply_design.py
4. Open the site as you used to:
       python3 -m http.server 8000
       http://localhost:8000
   Chrome or Edge required for the original Web Serial interface.

You can revert by replacing index.html with index.before-studio.html.

Only the website is changed: no RP2350 hardware, firmware, GPIO, serial
protocol or I2C commands are altered. The site still uses the ORIGINAL Web
Serial direct connection; do not run PlatformIO's serial monitor at the same
time as the website. The separate optional serial-server workflow has not
been integrated into this package.
