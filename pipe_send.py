#!/usr/bin/env python3
# pipe_send.py: send a string to Keller over her serial
# port, for the Keller/Sullivan hardware pipe.
#
# Usage: python3 pipe_send.py "the string"
#        python3 pipe_send.py --file path
#        either form accepts --pace MS
# Backslash escapes in the string are honored, so a
# trailing \n sends the return as the last keystroke.
# A file is sent as its raw bytes, escapes untouched.
#
# --pace MS sleeps that many milliseconds between bytes
# as they are written. It paces the feed from the host
# side only: the hardware pipe keeps its full potential
# rate, and a run with no --pace, or --pace 0, is the
# stream exactly as before. The knob exists because at
# full rate a character was once seen dropped (the fox
# read "dg" for "dog", 2026-12-15); a few milliseconds a
# byte lets Sullivan finish typing each byte before the
# next one reaches Keller.
#
# The port is opened, set raw on the live descriptor (a
# setting made by a separate stty dies when stty closes
# the port), and held through a five-second wait that
# covers Keller's boot reset after the open and the
# operator's move to the window Sullivan will type into.
# The string is written once and the port closed. Nothing
# is read from the keyboard as data, so Sullivan's output
# has no path back into the input.
#
# Andrew's bench tool, 2026-12-15.

import os
import sys
import termios
import time
import tty

PORT = "/dev/ttyACM0"
BOOT_WAIT_S = 5

USAGE = """usage: pipe_send.py "the string" [--pace MS] [--port PATH]
       pipe_send.py --file path [--pace MS] [--port PATH]
       pipe_send.py --help

Send a string, or a whole file, to Keller over her serial
port. Sullivan types what crosses into the focused window.

  "the string"   text to send; backslash escapes are
                 honored, so a trailing \\n sends the
                 return as the last keystroke
  --file path    send the file's raw bytes, escapes
                 untouched
  --pace MS      sleep MS milliseconds between bytes,
                 host side only; omit, or 0, for the
                 stream at full rate
  --port PATH    Keller's serial port; default
                 /dev/ttyACM0. With several boards
                 cabled the numbers shuffle: check
                 ls /dev/ttyACM* and name hers here.

Opening the port resets Keller; the sender waits five
seconds for her boot and for you to click into the
window Sullivan should type into, then sends, and waits
for the queue to drain into Keller before closing.

Examples:
  python3 pipe_send.py "xyzpdq\\n"
  python3 pipe_send.py --file fox.txt
  python3 pipe_send.py --file fox.txt --pace 5"""


def parse_args(argv):
    pace_ms = 0
    port = PORT
    rest = []
    i = 1
    while i < len(argv):
        if argv[i] == "--pace" and i + 1 < len(argv):
            pace_ms = int(argv[i + 1])
            i += 2
        elif argv[i] == "--port" and i + 1 < len(argv):
            port = argv[i + 1]
            i += 2
        else:
            rest.append(argv[i])
            i += 1
    return pace_ms, port, rest


def load_payload(rest):
    if len(rest) >= 2 and rest[0] == "--file":
        with open(rest[1], "rb") as fh:
            return fh.read()
    if len(rest) < 1:
        return None
    text = " ".join(rest)
    return text.encode("utf-8").decode("unicode_escape").encode("utf-8")


def main(argv):
    if len(argv) < 2 or "--help" in argv or "-h" in argv:
        print(USAGE)
        return 0
    pace_ms, port, rest = parse_args(argv)
    data = load_payload(rest)
    if data is None:
        print('usage: pipe_send.py "the string" | --file path [--pace MS]',
              file=sys.stderr)
        print("try --help for the full usage message", file=sys.stderr)
        return 2
    f = os.open(port, os.O_RDWR)
    try:
        tty.setraw(f)
        time.sleep(BOOT_WAIT_S)
        if pace_ms > 0:
            for i in range(len(data)):
                os.write(f, data[i:i + 1])
                if i + 1 < len(data):
                    time.sleep(pace_ms / 1000.0)
        else:
            sent = 0
            while sent < len(data):
                sent += os.write(f, data[sent:])
        # Wait until the host queue has drained into Keller
        # before closing: closing early could drop whatever
        # the pipe has not yet taken, and at the stream's
        # pace a file takes as long as it takes.
        termios.tcdrain(f)
    finally:
        os.close(f)
    print(f"sent {len(data)} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
