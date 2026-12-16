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
// Wiring: data D10 to D10, clock D8 to D8, ack D9 to D9;
// grounds joined; 5V to 5V, so one USB cable powers the
// pair and the cable chooses which board talks to the host.
//
// Board selection is the C6's own entry, XIAO_ESP32C6.
//
// Andrew's design, bench code prepared 2026-12-11.

#include <Arduino.h>

// The three handshake lines.
static const int DATA_PIN  = D10;       // out: the bit
static const int CLOCK_PIN = D8;        // out: the offer
static const int ACK_PIN   = D9;        // in:  the taking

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

// Wait for the ack line to reach the wanted level. There
// is no timeout and no way out but the level arriving; a
// wait that outlasts HALT_MS flashes the lamp while it
// runs, and restores it to lit when the wait ends.
static void waitAck(int level) {
  unsigned long start = millis();
  unsigned long lastToggle = start;
  bool flashing = false;
  bool lampLit = true;                  // the byte lamp is lit
  while (digitalRead(ACK_PIN) != level) {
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

// Hand one bit across the four phases.
static void sendBit(int bit) {
  // Phase 1: set the data line, let it settle, raise the
  // clock to offer the bit.
  digitalWrite(DATA_PIN, bit ? HIGH : LOW);
  delayMicroseconds(5);
  digitalWrite(CLOCK_PIN, HIGH);

  // Phase 2: wait for Sullivan to take the bit.
  waitAck(HIGH);

  // Phase 3: lower the clock.
  digitalWrite(CLOCK_PIN, LOW);

  // Phase 4: wait for the acknowledge to fall; the line
  // is free and the next bit may be offered.
  waitAck(LOW);
}

// Hand one byte across, most significant bit first.
static void sendByte(uint8_t c) {
  for (int i = 7; i >= 0; i--) {
    sendBit((c >> i) & 1);
  }
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);          // dark: waiting

  pinMode(DATA_PIN, OUTPUT);
  digitalWrite(DATA_PIN, LOW);          // idle: nothing offered
  pinMode(CLOCK_PIN, OUTPUT);
  digitalWrite(CLOCK_PIN, LOW);
  pinMode(ACK_PIN, INPUT_PULLDOWN);     // absent partner reads LOW
  pinMode(STRAP_PIN, INPUT_PULLDOWN);   // absent strap reads LOW

  // A board booted strapped is bound for JTAG work: the
  // serial port stays closed so the session survives.
  if (digitalRead(STRAP_PIN) != HIGH) {
    Serial.begin(115200);
  }
}

void loop() {
  bool strapped = digitalRead(STRAP_PIN) == HIGH;
  uint8_t c;
  if (strapped) {
    c = 'a';                            // test feed replaces input
  } else if (Serial.available() > 0) {
    c = (uint8_t)Serial.read();
  } else {
    return;                             // nothing to hand across
  }
  digitalWrite(LED_PIN, LOW);           // lit: handing across
  sendByte(c);
  digitalWrite(LED_PIN, HIGH);          // dark: waiting
  if (strapped) {
    delay(TEST_PAUSE_MS);               // a tenth between bytes
  } else {
    Serial.write(c);                    // receipt: she took it
  }
}
