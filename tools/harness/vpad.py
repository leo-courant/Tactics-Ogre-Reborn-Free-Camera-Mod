"""Virtual Xbox 360 gamepad on /dev/uinput, driven by text commands (test harness, ticket 01).

The pad looks to the kernel like a wired Xbox 360 pad (045e:028e, the xpad
driver's button and axis codes), so SDL inside Proton maps it as a standard
controller without any configuration.

  python3 vpad.py serve FIFO      create the pad and read commands from FIFO until "quit"
  python3 vpad.py send FIFO CMD.. send commands (one per argument) to a running pad;
                                  returns once they have all been played

Commands (PlayStation names in brackets, since the design uses them):
  tap BTN [MS]        press and release (default 80 ms)
  down BTN / up BTN   hold / let go
  stick L|R X Y       left or right stick, X and Y from -1.0 to 1.0 (Y +1 is down)
  trig L|R V          trigger from 0.0 to 1.0 (L = LT [L2], R = RT [R2])
  wait MS             pause between commands
  neutral             let go of everything
  quit                destroy the pad and exit

BTN: a [cross] b [circle] x [square] y [triangle] lb [L1] rb [R1] lt [L2]
     rt [R2] back [select] start guide l3 r3 up down left right
"""

import fcntl
import os
import struct
import sys
import time

UI_SET_EVBIT = 0x40045564
UI_SET_KEYBIT = 0x40045565
UI_SET_ABSBIT = 0x40045567
UI_DEV_CREATE = 0x5501
UI_DEV_DESTROY = 0x5502

EV_SYN, EV_KEY, EV_ABS = 0x00, 0x01, 0x03
ABS_X, ABS_Y, ABS_Z, ABS_RX, ABS_RY, ABS_RZ, ABS_HAT0X, ABS_HAT0Y = 0, 1, 2, 3, 4, 5, 0x10, 0x11

BUTTONS = {
    "a": 0x130, "b": 0x131, "x": 0x133, "y": 0x134, "lb": 0x136, "rb": 0x137,
    "back": 0x13A, "start": 0x13B, "guide": 0x13C, "l3": 0x13D, "r3": 0x13E,
}
DPAD = {"up": (ABS_HAT0Y, -1), "down": (ABS_HAT0Y, 1), "left": (ABS_HAT0X, -1), "right": (ABS_HAT0X, 1)}
TRIGGERS = {"lt": ABS_Z, "rt": ABS_RZ}
STICK_AXES = (ABS_X, ABS_Y, ABS_RX, ABS_RY)


class Pad:
    def __init__(self):
        self.fd = os.open("/dev/uinput", os.O_WRONLY | os.O_NONBLOCK)
        for ev in (EV_KEY, EV_ABS):
            fcntl.ioctl(self.fd, UI_SET_EVBIT, ev)
        for code in BUTTONS.values():
            fcntl.ioctl(self.fd, UI_SET_KEYBIT, code)
        absmax, absmin, absflat = [0] * 64, [0] * 64, [0] * 64
        for a in STICK_AXES:
            fcntl.ioctl(self.fd, UI_SET_ABSBIT, a)
            absmin[a], absmax[a], absflat[a] = -32768, 32767, 128
        for a in TRIGGERS.values():
            fcntl.ioctl(self.fd, UI_SET_ABSBIT, a)
            absmin[a], absmax[a] = 0, 255
        for a in (ABS_HAT0X, ABS_HAT0Y):
            fcntl.ioctl(self.fd, UI_SET_ABSBIT, a)
            absmin[a], absmax[a] = -1, 1
        # struct uinput_user_dev: name[80], input_id, ff_effects_max, absmax/absmin/absfuzz/absflat[64]
        dev = struct.pack("80sHHHHi", b"Microsoft X-Box 360 pad", 0x03, 0x045E, 0x028E, 0x0110, 0)
        dev += struct.pack("64i", *absmax) + struct.pack("64i", *absmin)
        dev += struct.pack("64i", *([0] * 64)) + struct.pack("64i", *absflat)
        os.write(self.fd, dev)
        fcntl.ioctl(self.fd, UI_DEV_CREATE)
        self.held = set()

    def emit(self, etype, code, value):
        os.write(self.fd, struct.pack("llHHi", 0, 0, etype, code, value))
        os.write(self.fd, struct.pack("llHHi", 0, 0, EV_SYN, 0, 0))

    def set_button(self, name, pressed):
        if name in BUTTONS:
            self.emit(EV_KEY, BUTTONS[name], int(pressed))
        elif name in DPAD:
            axis, val = DPAD[name]
            self.emit(EV_ABS, axis, val if pressed else 0)
        elif name in TRIGGERS:
            self.emit(EV_ABS, TRIGGERS[name], 255 if pressed else 0)
        else:
            raise ValueError(f"unknown button {name!r}")
        (self.held.add if pressed else self.held.discard)(name)

    def neutral(self):
        for name in list(self.held):
            self.set_button(name, False)
        for a in STICK_AXES:
            self.emit(EV_ABS, a, 0)
        for a in TRIGGERS.values():
            self.emit(EV_ABS, a, 0)

    def close(self):
        self.neutral()
        fcntl.ioctl(self.fd, UI_DEV_DESTROY)
        os.close(self.fd)


def axis_value(text):
    return max(-32768, min(32767, int(float(text) * 32767)))


def run(pad, line):
    """Run one command line; returns False on quit."""
    words = line.split()
    if not words:
        return True
    cmd, args = words[0], words[1:]
    if cmd == "tap":
        pad.set_button(args[0], True)
        time.sleep((int(args[1]) if len(args) > 1 else 80) / 1000)
        pad.set_button(args[0], False)
        time.sleep(0.05)
    elif cmd in ("down", "up"):
        pad.set_button(args[0], cmd == "down")
    elif cmd == "stick":
        ax, ay = (ABS_X, ABS_Y) if args[0].lower() == "l" else (ABS_RX, ABS_RY)
        pad.emit(EV_ABS, ax, axis_value(args[1]))
        pad.emit(EV_ABS, ay, axis_value(args[2]))
    elif cmd == "trig":
        axis = ABS_Z if args[0].lower() == "l" else ABS_RZ
        pad.emit(EV_ABS, axis, max(0, min(255, int(float(args[1]) * 255))))
    elif cmd == "wait":
        time.sleep(int(args[0]) / 1000)
    elif cmd == "neutral":
        pad.neutral()
    elif cmd == "quit":
        return False
    else:
        raise ValueError(f"unknown command {cmd!r}")
    return True


def serve(fifo):
    if not os.path.exists(fifo):
        os.mkfifo(fifo)
    pad = Pad()
    batches = 0
    print(f"pad ready, reading {fifo}", flush=True)
    try:
        while True:
            with open(fifo) as f:  # blocks until a sender opens it; EOF when it closes
                for line in f:
                    try:
                        if not run(pad, line):
                            return
                    except (ValueError, IndexError) as e:
                        print(f"bad command {line.strip()!r}: {e}", flush=True)
            batches += 1
            with open(fifo + ".ack", "w") as a:  # tells send() the batch has been played
                a.write(str(batches))
    finally:
        pad.close()
        for path in (fifo, fifo + ".ack"):
            if os.path.exists(path):
                os.unlink(path)
        print("pad destroyed", flush=True)


def read_ack(fifo):
    try:
        with open(fifo + ".ack") as a:
            return a.read()
    except FileNotFoundError:
        return ""


def send(fifo, commands):
    """Send commands and return once the pad has played them all."""
    if not os.path.exists(fifo):
        sys.exit(f"no pad running at {fifo}")
    before = read_ack(fifo)
    with open(fifo, "w") as f:
        f.write("\n".join(commands) + "\n")
    if "quit" in commands:
        return
    while read_ack(fifo) == before:
        time.sleep(0.02)


if __name__ == "__main__":
    if len(sys.argv) >= 3 and sys.argv[1] == "serve":
        serve(sys.argv[2])
    elif len(sys.argv) >= 4 and sys.argv[1] == "send":
        send(sys.argv[2], sys.argv[3:])
    else:
        sys.exit(__doc__)
