#!/usr/bin/env python3
# keller_send.py: send a string to Keller over her serial
# port, for the Keller/Sullivan hardware pipe.
#
# Usage: python3 keller_send.py "the string"
#        python3 keller_send.py --file path
# Backslash escapes in the string are honored, so a
# trailing \n sends the return as the last keystroke.
# A file is sent as its raw bytes, escapes untouched.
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


def load_payload(argv):
    if len(argv) >= 3 and argv[1] == "--file":
        with open(argv[2], "rb") as fh:
            return fh.read()
    if len(argv) < 2:
        return None
    text = " ".join(argv[1:])
    return text.encode("utf-8").decode("unicode_escape").encode("utf-8")


def main(argv):
    data = load_payload(argv)
    if data is None:
        print('usage: keller_send.py "the string" | --file path',
              file=sys.stderr)
        return 2
    f = os.open(PORT, os.O_RDWR)
    try:
        tty.setraw(f)
        time.sleep(BOOT_WAIT_S)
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
