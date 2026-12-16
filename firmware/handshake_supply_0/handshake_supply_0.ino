// handshake_supply_0.ino
// Keller (XIAO ESP32C6): serial in, handshake out, one
// character at a time, no buffering.
//
// The supply side of the three-line handshake pair, written
// 2026-12-11 when SPI was set aside: its counting happened
// inside the chip where nobody could watch it, and the
// handshake keeps nothing in the dark. Keller works the
// wires herself, one bit at a time, and every step of a
// transfer is a line level the other board answers.
//
// The lines:
//   Data  on D10, an output: the bit being offered.
//   Clock on D8,  an output: raised when the data line
//         holds a fresh bit.
//   Ack   on D9,  an input: raised by Sullivan when she
//         has taken the bit, lowered when the line is
//         free again. Keller reads it through the chip's
//         pulldown, so an absent or unpowered Sullivan
//         reads as a steady not-taken, never as noise.
//
// One bit crosses in four phases, each phase owned by one
// side: Keller sets the data line and raises the clock;
// Sullivan takes the bit and raises the acknowledge; Keller
// lowers the clock; Sullivan lowers the acknowledge, and
// only then is the next bit offered. Eight bits, most
// significant bit first, make a byte. There is no timeout
// and no skipping: if Sullivan is not there to answer,
// Keller stops inside the first bit's wait, lamp lit, and
// stays there. A halted sender is the protocol telling the
// truth about a missing partner.
//
// A wait that outlasts half a second is a halt, and she
// says so (Andrew's addition, 2026-12-11): the lamp stops
// holding lit and flashes, about three times a second, for
// as long as the wait runs, so a stuck sender can be told
// from a working one across the room. The flash is a
// signal, not an escape: she waits for the same
// acknowledge either way, and when it finally comes the
// lamp goes back to lit and the byte finishes.
//
// The board's user LED (GPIO15, active low) is the state
// tracer: lit while a character is being handed across,
// dark while the board waits.
//
// A character arrives on the USB serial line and is handed
// across at once. The receipt echo on the serial line is
// written only after the eighth bit has been taken and
// released, so the echo certifies delivery in a way the
// old SPI echo never could: this board does not receipt
// what the other board has not taken.
//
// Test mode (Andrew's design, 2026-12-14): a strap wire
// ties D1 to 3V3. The strap is read every pass; while it
// is raised, the serial input statement is bypassed and
// the input character is replaced with 'a', so the
// handshake stage streams 'a's through the production
// code with a tenth of a second between bytes, and
// pulling the strap hands the board back to serial duty.
// Test mode keeps the serial line silent, and a board
// booted with the strap raised never opens the serial
// port at all, so a JTAG session survives the run: the
// lamp and the far end are the witnesses.
//
// The auxiliary link (Andrew's design, 2026-12-15): a
// second link, on Keller's spare pads, to a device under
// test running starstone. Its first form was a second
// three-line bit handshake, clock on D2, data on D3, the
// DUT's ack returning on D4. Andrew simplified it the
// same evening, after the bit form spent a night not
// landing: a knock is a LEVEL, not a byte. The line out
// of Keller's D2 lands on the DUT's D8; Keller raises it
// for the length of one pulse, and the DUT's whole
// receiver is one poll of that line. The return road
// stays reserved: the DUT's D9 lands on Keller's D4, where a raised level
// will be the DUT's testimony, a strap answering a strap.
//
// Out of band (Andrew's protocol, 2026-12-15): one byte
// value is reserved out of the serial stream. A 0xA5
// arriving on the serial line is not text for Sullivan:
// Keller captures it and pulses the knock line to the
// DUT, where the standing level raises the branch to
// the breakpointed statement, just-in-time debugging.
// The pulse is the release as well as the knock: a
// tenth of a second high, then the line falls and rests
// again, so nothing stands open waiting to be cleared.
// No receipt echo is written for the 0xA5: the DUT's
// halt, and in a later layer its reply strap, are the
// receipt. The pulse's one price, named plainly: a DUT
// halted or busy through the whole tenth of a second
// misses the knock, where a standing level could not
// be missed. The DUT of this design runs free awaiting
// the knock, so the trade is Andrew's, and he made it.
//
// Wiring: data D10 to D10, clock D8 to D8, ack D9 to D9;
// grounds joined; 5V to 5V, so one USB cable powers the
// pair and the cable chooses which board talks to the host.
// The auxiliary link: Keller's D2 to the DUT's D8, D3 to
// its D10, its D9 to Keller's D4, grounds joined; the DUT
// keeps its own USB, which powers it and carries its JTAG.
//
// Board selection is the C6's own entry, XIAO_ESP32C6.
//
// Andrew's design, bench code prepared 2026-12-11.

#include <Arduino.h>

// The three handshake lines.
static const int DATA_PIN  = D10;       // out: the bit
static const int CLOCK_PIN = D8;        // out: the offer
static const int ACK_PIN   = D9;        // in:  the taking

// The auxiliary handshake lines, to the DUT. The clock
// and data pins are Keller's spares; the data pin also
// serves as an input during a reply transfer, when the
// DUT drives it.
static const int AUX_CLOCK_PIN = D2;    // out: the offer
static const int AUX_DATA_PIN  = D3;    // out/in: the bit
static const int AUX_ACK_PIN   = D4;    // in:  the taking

// The out-of-band pair. 0xA5 in the serial stream is
// routed to the DUT; 0x5A over the auxiliary link is
// the DUT's answer, routed to the host.
static const uint8_t OOB_TO_DUT   = 0xA5;
static const uint8_t OOB_FROM_DUT = 0x5A;

// The user LED: lit while handing a character across.
static const int LED_PIN = 15;          // GPIO15, active low

// The test strap: D1 tied to 3V3 raises test mode, read
// every pass through the pulldown, so an absent strap
// reads as ordinary serial duty.
static const int STRAP_PIN = D1;        // in: test select

// The test pace: a tenth of a second between streamed
// bytes, slow enough to follow under JTAG.
static const unsigned long TEST_PAUSE_MS = 100;

// The halt signal: a wait longer than HALT_MS is a halt,
// and the lamp flashes every FLASH_MS while it runs.
static const unsigned long HALT_MS  = 500;
static const unsigned long FLASH_MS = 150;

// The knock pulse: how long Keller holds the D2 line
// high to starstone's D8 for one knock. A tenth of a
// second, the bench's own motif: an eternity to a
// polling loop, a blink a meter can catch.
static const unsigned long KNOCK_PULSE_MS = 100;

// Wait for an ack line to reach the wanted level. There
// is no timeout and no way out but the level arriving; a
// wait that outlasts HALT_MS flashes the lamp while it
// runs, and restores it to lit when the wait ends.
static void waitAck(int ackPin, int level) {
  unsigned long start = millis();
  unsigned long lastToggle = start;
  bool flashing = false;
  bool lampLit = true;                  // the byte lamp is lit
  while (digitalRead(ackPin) != level) {
    unsigned long now = millis();
    if (!flashing && now - start >= HALT_MS) {
      flashing = true;
      lastToggle = now;
    }
    if (flashing && now - lastToggle >= FLASH_MS) {
      lastToggle = now;
      lampLit = !lampLit;
      digitalWrite(LED_PIN, lampLit ? LOW : HIGH);
    }
  }
  if (flashing) {
    digitalWrite(LED_PIN, LOW);         // lit again: byte goes on
  }
}

// Hand one bit across the four phases, on a given set of
// lines: Sullivan's set, or the auxiliary set to the DUT.
static void sendBitOn(int dataPin, int clockPin, int ackPin, int bit) {
  // Phase 1: set the data line, let it settle, raise the
  // clock to offer the bit.
  digitalWrite(dataPin, bit ? HIGH : LOW);
  delayMicroseconds(5);
  digitalWrite(clockPin, HIGH);

  // Phase 2: wait for the partner to take the bit.
  waitAck(ackPin, HIGH);

  // Phase 3: lower the clock.
  digitalWrite(clockPin, LOW);

  // Phase 4: wait for the acknowledge to fall; the line
  // is free and the next bit may be offered.
  waitAck(ackPin, LOW);
}

// Hand one byte across, most significant bit first, on a
// given set of lines.
static void sendByteOn(int dataPin, int clockPin, int ackPin, uint8_t c) {
  for (int i = 7; i >= 0; i--) {
    sendBitOn(dataPin, clockPin, ackPin, (c >> i) & 1);
  }
}

// Clock one byte in over the auxiliary link, the reply
// transfer: the DUT holds its ack raised as the pending
// flag and has placed the first bit on the data line.
// Keller releases her data pin to an input, then walks
// the clock eight times, sampling the data line while
// the clock is high, most significant bit first; the DUT
// advances the bit while the clock is low, the mirror of
// the forward courtesies. Afterwards the data pin is
// Keller's output again, and the DUT lowers its flag.
static uint8_t auxReceiveByte() {
  uint8_t value = 0;
  pinMode(AUX_DATA_PIN, INPUT);         // the line is his
  delayMicroseconds(5);
  for (int i = 0; i < 8; i++) {
    digitalWrite(AUX_CLOCK_PIN, HIGH);
    delayMicroseconds(5);
    value = (uint8_t)((value << 1) |
                      (digitalRead(AUX_DATA_PIN) == HIGH ? 1 : 0));
    digitalWrite(AUX_CLOCK_PIN, LOW);
    delayMicroseconds(5);
  }
  pinMode(AUX_DATA_PIN, OUTPUT);        // the line is hers
  digitalWrite(AUX_DATA_PIN, LOW);      // idle: nothing offered
  return value;
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);          // dark: waiting

  pinMode(DATA_PIN, OUTPUT);
  digitalWrite(DATA_PIN, LOW);          // idle: nothing offered
  pinMode(CLOCK_PIN, OUTPUT);
  digitalWrite(CLOCK_PIN, LOW);
  pinMode(ACK_PIN, INPUT_PULLDOWN);     // absent partner reads LOW
  pinMode(AUX_CLOCK_PIN, OUTPUT);
  digitalWrite(AUX_CLOCK_PIN, LOW);
  pinMode(AUX_DATA_PIN, OUTPUT);
  digitalWrite(AUX_DATA_PIN, LOW);      // idle: nothing offered
  pinMode(AUX_ACK_PIN, INPUT_PULLDOWN); // absent DUT reads LOW
  pinMode(STRAP_PIN, INPUT_PULLDOWN);   // absent strap reads LOW

  // A board booted strapped is bound for JTAG work: the
  // serial port stays closed so the session survives.
  if (digitalRead(STRAP_PIN) != HIGH) {
    Serial.begin(115200);
  }
}

void loop() {
  bool strapped = digitalRead(STRAP_PIN) == HIGH;
  if (strapped) {
    // The test feed replaces the input: the production
    // stage streams 'a's to Sullivan, serial silent.
    digitalWrite(LED_PIN, LOW);         // lit: handing across
    sendByteOn(DATA_PIN, CLOCK_PIN, ACK_PIN, (uint8_t)'a');
    digitalWrite(LED_PIN, HIGH);        // dark: waiting
    delay(TEST_PAUSE_MS);               // a tenth between bytes
    return;
  }
  if (Serial.available() > 0) {
    uint8_t c = (uint8_t)Serial.read();
    digitalWrite(LED_PIN, LOW);         // lit: handing across
    if (c == OOB_TO_DUT) {
      // Capture (strap edition, Andrew 2026-12-15): the
      // out-of-band byte is not text and no byte crosses.
      // Keller pulses the knock line to starstone's D8:
      // high for KNOCK_PULSE_MS, then low and resting.
      // The pulse is its own release. No receipt is
      // echoed.
      digitalWrite(AUX_CLOCK_PIN, HIGH);
      delay(KNOCK_PULSE_MS);
      digitalWrite(AUX_CLOCK_PIN, LOW);
    } else {
      sendByteOn(DATA_PIN, CLOCK_PIN, ACK_PIN, c);
      Serial.write(c);                  // receipt: she took it
    }
    digitalWrite(LED_PIN, HIGH);        // dark: waiting
    return;
  }
  // No serial traffic: the DUT may be holding an answer.
  if (digitalRead(AUX_ACK_PIN) == HIGH) {
    uint8_t r = auxReceiveByte();
    if (r == OOB_FROM_DUT) {
      // Capture: the DUT's answer goes to the host.
      Serial.write(r);
    }
  }
}
