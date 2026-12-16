# HardwarePipe

A hardware pipe from a serial console to a host computer's
keyboard: characters go in one board's serial port and come
out the other board as USB keystrokes.

Two Seeed XIAO boards and a four-wire link (ground, data,
clock, acknowledge) carry bytes through a four-phase
handshake, one bit at a time, MSB first. The receiving
board types each byte only after the eighth bit's cycle
fully closes. There is no buffering on either board: the
wire is the buffer, one byte deep, and the handshake is
the flow control.

## The crew

- Keller (XIAO ESP32-C6) runs `handshake_supply_0`:
  serial in at 115200, handshake out, a receipt echo on
  the serial line after each delivered byte. A strap on
  D1 (to 3.3V) puts her in test mode, streaming 'a'
  through the production handshake stage with no serial
  port opened.
- Sullivan (XIAO ESP32-S3) runs `handshake_echo_0`:
  handshake in, USB HID keyboard out. She carries two
  straps. A strap on D1 selects her witness mode: strap
  high, she types three witness characters and the byte's
  two hex digits with each byte; strap low, the byte
  alone. A second strap on D0 selects her pace: strap
  in, the lamp's 100 ms trust hold paces the stream to
  the debugging rate; strap out, no hold, and the stream
  runs at the maximum rate the keyboard channel carries.

## Host side

`pipe_send.py` sends a string, or a whole file with
`--file`, to Keller's port. It sets the port raw on the
live descriptor, waits out Keller's boot reset, writes
once, and drains before closing, so nothing written has
a path back into the input.

## Status

Certified end to end on the bench, 2026-12-15: framing,
byte values, and the HID path witnessed in one stream
(the kkka61 run), then plain serial sends of marked
strings, each crossing exactly once. The protoboard pair
is kept as a demo jig, a known-good reference for
confirming cables. A soldered set is the next build.

Parked, in order: speed straps at both ends (target at
least 1 KB/s; the HID report rate is the ceiling), then
a later revision giving the receiving board mouse HID,
to find a window's position and click it.

Design: Andrew Jonathan Fine. The pipe is a general
instrument; Keller's braille tiles are its first
passengers, not its charter.
