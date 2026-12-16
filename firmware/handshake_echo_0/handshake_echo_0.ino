// handshake_echo_0.ino
// XIAO ESP32S3 Plus (Sullivan): handshake in, USB keyboard
// out, one character at a time.
//
// The receiving side of the three-line handshake pair,
// grown directly out of the acid test of 2026-12-11: the
// same three lines, the same four phases, with the
// keyboard waiting at the end of each byte. Keller sets
// the data line and raises the clock; Sullivan takes the
// bit and raises the acknowledge; Keller lowers the clock;
// Sullivan lowers the acknowledge. Eight bits, most
// significant bit first, make a byte, and the byte is
// typed. The typing happens after the eighth bit's cycle
// has fully closed, so it never stretches a phase: the
// acknowledge timing stays tight, and her typing speed
// simply paces the stream.
//
// The lines:
//   Data  on D10, an input: the bit being offered.
//   Clock on D8,  an input: raised by Keller when the data
//         line holds a fresh bit.
//   Ack   on D9,  an output: raised by Sullivan when she
//         has taken the bit, lowered when the line is
//         free again.
// Both inputs use the chip's internal pulldowns, so an
// untouched line reads LOW and the idle state is both of
// Keller's lines down.
//
// The board's user LED (GPIO21, active low) is the state
// tracer: lit while a character is being typed, dark while
// the board waits. The acid test's lamp-per-bit was a
// hand-driving instrument and is retired here; at
// electronic pace it would be a blur inside the phases.
//
// The lamp is held lit for a minimum of LAMP_HOLD_MS on
// every character typed while the pace strap is in
// (Andrew, 2026-12-11; pace strap, 2026-12-15): at full
// electronic pace the write alone lights it for a few
// milliseconds, too brief to witness, so the hold makes
// each receipt visible to a human eye and paces the
// stream to about ten characters a second. It is a trust
// instrument, governed by its own wire: pace strap in,
// the hold and the debugging rate; pace strap out, no
// hold, and the stream runs at the maximum rate the
// keyboard channel carries.
//
// Synchronization is structural, as designed: one writer
// per line, both lines down as the agreed zero, and the
// phases gating each board by the other's line, so the
// two bit counters cannot drift apart. The known hole
// stands as discussed and is not patched here: a reset of
// this board mid-byte restarts her counter away from
// Keller's, and the idle-gap cure is a separate ruling.
//
// Wiring: data D10 to D10, clock D8 to D8, ack D9 to D9;
// grounds joined. For the live test each board takes its
// own USB cable, hers being the keyboard the host reads,
// so the 5V jumper comes out first.
//
// The debug strap (Andrew's design, 2026-12-15): a wire
// ties D1 to 3V3. The strap is read on every byte. While
// it is raised, each byte is typed with its witnesses: a
// short loop of constant 'k' writes at the same call site
// as the variable write, then the byte, then the byte's
// own value as two hex characters, printf over the
// keyboard for the nights when no debugger will stay up.
// A byte that reads 00 convicts the data line in place; a
// byte that reads 61 acquits the value and convicts the
// raw write instead. While the strap is down, only the
// byte itself is typed: ordinary characters, no witnesses.
// D1 is the test strap on both boards of the pair, by the
// same convention as Keller's.
//
// The pace strap (Andrew's design, 2026-12-15): a second
// wire, D0 tied to 3V3, pace only. Read on every byte.
// In, the trust hold applies and the stream runs at the
// debugging rate; out, no hold, and the stream runs at
// the maximum rate. It shares no duty with the witness
// strap: D1 testifies, D0 paces, and either can be landed
// or pulled without moving the other's meaning. D0 is
// the first pad on the left edge, beside the USB end,
// and a plain input, clear of the USB lines, the JTAG
// lines, and the strapping pins; D2 stays avoided.
//
// Board selection is the Plus's own entry, XIAO_ESP32S3_PLUS,
// with Flash Size "16MB" and PSRAM "OPI PSRAM". USB Mode must
// be "USB-OTG (TinyUSB)".
//
// Andrew's design, bench code prepared 2026-12-11.

#include "USB.h"
#include "USBHIDKeyboard.h"

USBHIDKeyboard Keyboard;

// The three handshake lines.
static const int DATA_PIN  = D10;       // in:  the bit
static const int CLOCK_PIN = D8;        // in:  the offer
static const int ACK_PIN   = D9;        // out: the taking

// The user LED: lit while typing, dark while waiting.
static const int LED_PIN = 21;          // GPIO21, active low

// The debug strap: D1 tied to 3V3 raises the witnesses,
// read on every byte through the pulldown, so an absent
// strap reads as ordinary output.
static const int STRAP_PIN = D1;        // in: debug select

// The pace strap: D0 tied to 3V3 raises the trust hold,
// read on every byte through the pulldown, so an absent
// strap reads as full rate.
static const int PACE_PIN  = D0;        // in: pace select

// The trust hold: while the pace strap is in, the lamp
// stays lit at least this long per character, so every
// receipt can be witnessed. It paces the stream only
// then; out, the stream runs free.
static const unsigned long LAMP_HOLD_MS = 100;

static volatile uint8_t shiftReg = 0;   // the byte so far
static int     bitCount = 0;            // bits taken, 0..7

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);          // dark: waiting

  pinMode(DATA_PIN, INPUT_PULLDOWN);
  pinMode(CLOCK_PIN, INPUT_PULLDOWN);
  pinMode(ACK_PIN, OUTPUT);
  digitalWrite(ACK_PIN, LOW);           // nothing taken yet
  pinMode(STRAP_PIN, INPUT_PULLDOWN);   // absent strap reads LOW
  pinMode(PACE_PIN, INPUT_PULLDOWN);    // absent strap reads LOW

  // Present this board to the host as a USB keyboard.
  Keyboard.begin();
  USB.begin();

  // No mount wait (removed 2026-12-15, Andrew's ruling):
  // the wait served the retired startup tracer, and a
  // bare reset could sit in it forever, enumerated and
  // silent, never reaching the bit loop. Nothing is typed
  // in setup now; the first byte cannot complete until
  // long after the host has mounted the device, so the
  // loop is entered at once.
}

void loop() {
  // Phase 1: wait for Keller to raise the clock.
  while (digitalRead(CLOCK_PIN) == LOW) {
  }
  // The data line holds the bit. Take it.
  int bit = digitalRead(DATA_PIN);
  shiftReg = (uint8_t)((shiftReg << 1) | (bit & 1));
  bitCount++;

  // Phase 2: raise the acknowledge.
  digitalWrite(ACK_PIN, HIGH);

  // Phase 3: wait for Keller to lower the clock.
  while (digitalRead(CLOCK_PIN) == HIGH) {
  }
  // Phase 4: lower the acknowledge; the line is free and
  // the next rise of the clock is a fresh bit.
  digitalWrite(ACK_PIN, LOW);

  if (bitCount == 8) {
    // A whole byte has been received, its last cycle fully
    // closed. Type it under the lamp, and clear the
    // register for the next byte.
    uint8_t c = shiftReg;
    shiftReg = 0;
    bitCount = 0;
    digitalWrite(LED_PIN, LOW);         // lit: typing
    bool debug = digitalRead(STRAP_PIN) == HIGH;
    if (debug) {
      // The constant witnesses, at the same call site as
      // the variable write.
      for (int i = 0; i < 3; i++) {
        Keyboard.write('k');
      }
    }
    Keyboard.write(c);
    if (debug) {
      // The hex witness: the byte's value as two characters.
      static const char HEXDIGITS[] = "0123456789ABCDEF";
      Keyboard.write(HEXDIGITS[(c >> 4) & 0xF]);
      Keyboard.write(HEXDIGITS[c & 0xF]);
    }
    if (digitalRead(PACE_PIN) == HIGH) {
      delay(LAMP_HOLD_MS);              // the trust hold, debugging rate
    }
    digitalWrite(LED_PIN, HIGH);        // dark: waiting
  }
}
