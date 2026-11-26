"""M1 helper: capture the WAV the m1_record app streams over USB serial.

    pip install pyserial
    python tools/serial_wav.py /dev/cu.usbmodem1101 out.wav
    (then type 'r' in this terminal — it is forwarded to the device)

Why base64 over serial: it's text-safe, survives the monitor, and needs no SD
card or extra hardware. 5 s of audio is ~213 KB of base64 — about 20 s at USB-CDC speeds.
"""
import base64
import sys
import threading

import serial


def main():
    port, out = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else "m1.wav"
    s = serial.Serial(port, 115200, timeout=1)
    threading.Thread(target=lambda: [s.write(l.encode()) for l in iter(sys.stdin.readline, "")], daemon=True).start()
    print("connected. type r + Enter to record.")
    buf, inside = [], False
    while True:
        line = s.readline().decode(errors="replace").strip()
        if not line:
            continue
        if line.startswith("[MIC] WAV BEGIN"):
            inside, buf = True, []
            print(line)
        elif line.startswith("[MIC] WAV END"):
            data = base64.b64decode("".join(buf))
            open(out, "wb").write(data)
            print(f"saved {out} ({len(data)} bytes). Gate: play it — does it sound like you?")
            return
        elif inside:
            buf.append(line)
        else:
            print(line)


if __name__ == "__main__":
    main()
