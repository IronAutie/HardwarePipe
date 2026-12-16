# HardwarePipe wiring

The link is four wires between the two boards, plus one
strap on each board. All connections are board edge pads,
named by their silkscreen D labels.

## The link: Keller (ESP32-C6) to Sullivan (ESP32-S3)

| Wire | Keller pad | Sullivan pad | Carries |
|------|-----------|--------------|---------|
| 1 | GND | GND | common ground (white) |
| 2 | D8 | D8 | clock, Keller to Sullivan (white) |
| 3 | D9 | D9 | acknowledge, Sullivan to Keller (red) |
| 4 | D10 | D10 | data, Keller to Sullivan (color unrecorded) |

Data and clock run Keller to Sullivan. The acknowledge
runs the other way: Sullivan raises it to say the bit is
taken. One bit crosses per four-phase cycle on these
three lines, MSB first; a byte is complete when the
eighth bit's cycle closes.

```
Keller (C6)                       Sullivan (S3)
  D10  o----------------------------o  D10   data
  D8   o----------------------------o  D8    clock
  D9   o----------------------------o  D9    acknowledge
  GND  o----------------------------o  GND
```

## Straps, on the D1 convention and one addition

Keller carries one logic strap and Sullivan carries
two. Each strap is a short wire that ties a D pad to the
board's own 3.3V pad. In the sketches each strapped pin
is read through the internal pulldown, so the strap is
the whole mechanism: wire in, the pin reads HIGH and the
mode is on; wire out, the pin reads LOW and the board is
in its ordinary mode. No other components. Each wire
carries one duty only.

### Keller (ESP32-C6): the test strap

- Wire: D1 pad to 3.3V-OUT pad. Counting pads from the
  USB end, that is the second pad down the left edge to
  the third pad down the right edge.
- Read every pass through the loop.
- HIGH (strap in): test mode. She bypasses the serial
  input and streams 'a' through the production handshake
  stage, a tenth of a second between bytes. A board
  booted with the strap raised never opens the serial
  port at all, which keeps the mode clear of the
  debugger session it exists for.
- LOW (strap out): serial duty. She takes characters
  from the host on her serial port and echoes each one
  back as its delivery receipt.
- Her GPIOs are not 5V tolerant: the strap goes to
  3.3V, never to the 5V rail.

### Sullivan (ESP32-S3): the debug strap, D1

- Wire: D1 pad to her 3V3 pad. D1 is GPIO2 on this
  board, clear of her USB lines (GPIO 19/20) and her
  JTAG lines (GPIO 39-42).
- Read on every byte, at the moment the byte is typed,
  so the strap can be landed or pulled mid-stream and
  the very next byte obeys it.
- HIGH (strap in): witness mode. With each byte she
  types three witness characters, the byte itself, and
  the byte's value as two hex digits, so a received 'a'
  arrives as kkka61.
- LOW (strap out): production output. The byte alone is
  typed, nothing else.
- The witness strap says nothing about pace; that is
  the pace strap's wire, below.

### Sullivan (ESP32-S3): the pace strap, D0

- Wire: D0 pad to her 3V3 pad. D0 is the first pad on
  her left edge, beside the USB end (GPIO1), a plain
  input clear of the USB lines, the JTAG lines, and the
  strapping pins; D2 stays avoided.
- Read on every byte, with the witness strap.
- HIGH (strap in): the debugging rate. The 100 ms trust
  hold paces the stream to about ten characters a
  second, so every receipt can be witnessed.
- LOW (strap out): full rate. No hold; the stream runs
  at the maximum rate the keyboard channel carries.

## Power

Two arrangements, both proven:

- Live-test arrangement: each board on its own USB
  cable. Uploads are done with only the target board
  cabled; the IDE reacts badly to two processors on USB.
- Jumper arrangement: Keller powered from Sullivan over
  a 5V-to-5V jumper, Keller's VBUS pad to Sullivan's 5V
  pad, so Keller has no USB cable at all and Sullivan is
  the only board on USB.

The 5V jumper only ever moves on a dark bench: cables
out first, everything dark, then the jumper. (Rule set
2026-12-11, after pulling the live jumper shorted the
5V rail to ground and reset the host laptop. The boards
were proven unharmed.)

## Host connections

- Keller on USB presents her serial port to the host
  (ttyACM0 on telesart), 115200 baud.
- Sullivan on USB presents herself as a USB keyboard
  (vendor 2886) and has no serial voice in this sketch.

## The auxiliary link: Keller to the DUT (2026-12-15)

A second three-line handshake runs from Keller to a
device under test running starstone (a third board, a
C6 at first). Same courtesies as the pipe link: four
phases a bit, most significant bit first, no timeouts.

- Keller D2 (clock, out) to DUT D8 (clock, in)
- Keller D3 (data, out) to DUT D10 (data, in)
- DUT D9 (ack, out) to Keller D4 (ack, in)
- Ground to ground

The DUT keeps its own USB cable: it powers the board
and carries its IDE JTAG. No jumper between Keller and
the DUT.

Out of band: a 0xA5 byte in Keller's serial input is
captured and sent over this link instead of to
Sullivan; the DUT branches on it to its breakpointed
statement. The DUT answers 0x5A by raising its ack line
outside any transfer as a reply-pending flag and
placing the byte on the data line; Keller releases her
data pin to an input and clocks the byte in over the
same three wires, then writes it to her serial line
for the host.
