import argparse
import json
import threading
import time
from collections import deque
from pathlib import Path

import serial
from serial.tools import list_ports
from flask import Flask, Response, send_from_directory

app = Flask(__name__, static_folder=None)
ROOT = Path(__file__).resolve().parent
condition = threading.Condition()
events = deque(maxlen=1000)
sequence = 0
connected = False


def publish(kind, value):
    global sequence
    with condition:
        sequence += 1
        events.append((sequence, {'type': kind, 'value': value}))
        condition.notify_all()


def read_serial(port):
    global connected
    while True:
        try:
            with serial.Serial(port, 115200, timeout=0.5) as board:
                connected = True
                publish('status', 'Serial connected')
                print(f'Connected to {port}', flush=True)
                buffer = b''
                while True:
                    buffer += board.read(board.in_waiting or 1)
                    while b'\n' in buffer:
                        raw, buffer = buffer.split(b'\n', 1)
                        line = raw.decode('utf-8', errors='replace').strip()
                        if line:
                            print(line, flush=True)
                            publish('line', line)
                    if len(buffer) > 65536:
                        buffer = b''
        except (serial.SerialException, OSError) as exc:
            connected = False
            print(f'Serial unavailable: {exc}', flush=True)
            publish('status', 'Serial unavailable; retrying')
            time.sleep(2)


@app.get('/')
def index():
    return send_from_directory(ROOT, 'index.html')


@app.get('/events')
def stream():
    def generate():
        with condition:
            cursor = max(0, sequence - 200)
        yield 'data: ' + json.dumps({'type': 'status', 'value': 'Serial connected' if connected else 'Waiting for serial'}) + '\n\n'
        while True:
            with condition:
                condition.wait_for(lambda: sequence > cursor, timeout=10)
                batch = [(n, e) for n, e in events if n > cursor]
            if not batch:
                yield ': heartbeat\n\n'
            for n, event in batch:
                cursor = n
                yield 'data: ' + json.dumps(event) + '\n\n'
    return Response(generate(), mimetype='text/event-stream', headers={'Cache-Control': 'no-cache', 'X-Accel-Buffering': 'no'})


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--port', help='Serial device, e.g. /dev/cu.usbmodem123')
    parser.add_argument('--list', action='store_true', help='List serial devices')
    args = parser.parse_args()
    if args.list or not args.port:
        for p in list_ports.comports():
            print(p.device, p.description)
        if not args.list:
            print('Run again with --port DEVICE')
    else:
        threading.Thread(target=read_serial, args=(args.port,), daemon=True).start()
        app.run(host='127.0.0.1', port=8000, threaded=True, use_reloader=False)
