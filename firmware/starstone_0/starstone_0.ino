// starstone_0.ino
// Starstone (XIAO ESP32C6): the reference device under
// test, the smallest program that can be knocked,
// broken, walked, and heard from. It is a loop with
// ears, written 2026-12-15 as the seed of the Aldones
// starstone: complexity is added to it layer by layer,
// and at every size it keeps this one's duties.
//
// The ears are the auxiliary handshake, wired exactly as
// Sullivan's end of the pipe: clock on D8, an input;
// data on D10, an input; ack on D9, an output. Keller
// drives the clock and the data from her spare pads.
// The courtesies are the pipe's: one bit in four phases,
// Keller raises the clock on a fresh bit, starstone
// takes it and raises the ack, Keller lowers the clock,
// starstone lowers the ack. Eight bits, most significant
// bit first, make a byte. There is no timeout on either
// side: a slow partner is waited for, never skipped.
//
// The loop's own work, for now, is a counter: loopCount
// climbs once a pass, so a watcher in the IDE can see
// the loop alive and turning. The marked statement is
// in breakpointHere(), below: set the IDE breakpoint on
// that line, and every knock stops the program there.
//
// The knock (Andrew's protocol, 2026-12-15): a received
// byte of 0xA5 is out of band, a command, not data. On
// the knock, starstone first answers 0x5A over the same
// three wires, then goes to the breakpointable
// statement. The answer goes first because after the
// stop nothing runs until the IDE continues the board:
// testimony first, then the halt. Any other byte is
// received, acknowledged, and set aside; starstone has
// no other commands yet.
//
// The answer's mechanics: starstone places the byte's
// first bit on the data line (the pin becomes an output
// for the one transfer) and raises the ack outside any
// transfer as a reply-pending flag. Keller, seeing the
// flag, walks her clock eight times; starstone advances
// the bit while the clock is low, the mirror of the
// forward courtesies. After the eighth bit the flag
// falls and the data pin is an input again.
//
// The user LED (GPIO15, active low) is lit while a byte
// is being received, dark while the loop waits, the
// pair's convention.
//
// Wiring: Keller's D2 to D8, D3 to D10, D9 to Keller's
// D4; grounds joined. This board keeps its own USB
// cable: power, and the IDE's JTAG on the same plug.
//
// Board selection is the C6's own entry, XIAO_ESP32C6.
//
// Andrew's design, bench code prepared 2026-12-15.

#include <Arduino.h>

// The auxiliary handshake lines, Sullivan's arrangement.
static const int CLOCK_PIN = D8;        // in:  the offer
static const int DATA_PIN  = D10;       // in/out: the bit
static const int ACK_PIN   = D9;        // out: the taking

// The user LED: lit while a byte is being received.
static const int LED_PIN = 15;          // GPIO15, active low

// The out-of-band pair, Keller's protocol.
static const uint8_t KNOCK  = 0xA5;     // in:  the command
static const uint8_t ANSWER = 0x5A;     // out: the reply

// The loop's testimony: a watcher in the IDE can read
// both counters at any halt.
static volatile uint32_t loopCount  = 0;
static volatile uint32_t knockCount = 0;

static volatile uint8_t shiftReg = 0;   // the byte so far
static int bitCount = 0;                // bits taken, 0..7

// The breakpointable statement. Set the IDE breakpoint
// on the marked line: a knock lands the program here,
// halted, with knockCount as the evidence.
static void breakpointHere() {
  knockCount = knockCount + 1;          // SET THE BREAKPOINT HERE
}

// Send one byte back to Keller over the three wires:
// place the first bit, raise the ack as the pending
// flag, and advance a bit at each fall of her clock.
static void sendReply(uint8_t value) {
  int bitIndex = 7;
  pinMode(DATA_PIN, OUTPUT);            // the line is ours
  digitalWrite(DATA_PIN, ((value >> bitIndex) & 1) ? HIGH : LOW);
  digitalWrite(ACK_PIN, HIGH);          // reply pending
  while (bitIndex >= 0) {
    while (digitalRead(CLOCK_PIN) == LOW) {
    }                                   // she samples
    while (digitalRead(CLOCK_PIN) == HIGH) {
    }                                   // the bit is taken
    bitIndex--;
    if (bitIndex >= 0) {
      digitalWrite(DATA_PIN, ((value >> bitIndex) & 1) ? HIGH : LOW);
    }
  }
  digitalWrite(ACK_PIN, LOW);           // flag down
  pinMode(DATA_PIN, INPUT_PULLDOWN);    // the line is hers
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);          // dark: waiting

  pinMode(CLOCK_PIN, INPUT_PULLDOWN);
  pinMode(DATA_PIN, INPUT_PULLDOWN);
  pinMode(ACK_PIN, OUTPUT);
  digitalWrite(ACK_PIN, LOW);           // nothing taken yet
}

void loop() {
  loopCount++;                          // the loop turns

  // Phase 1: wait for Keller to raise the clock.
  while (digitalRead(CLOCK_PIN) == LOW) {
  }
  // The data line holds the bit. Take it.
  if (bitCount == 0) {
    digitalWrite(LED_PIN, LOW);         // lit: receiving
  }
  int bit = digitalRead(DATA_PIN);
  shiftReg = (uint8_t)((shiftReg << 1) | (bit & 1));
  bitCount++;

  // Phase 2: raise the acknowledge.
  digitalWrite(ACK_PIN, HIGH);

  // Phase 3: wait for Keller to lower the clock.
  while (digitalRead(CLOCK_PIN) == HIGH) {
  }
  // Phase 4: lower the acknowledge; the line is free.
  digitalWrite(ACK_PIN, LOW);

  if (bitCount == 8) {
    // A whole byte has been received, its last cycle
    // fully closed. Clear the register and act on it.
    uint8_t c = shiftReg;
    shiftReg = 0;
    bitCount = 0;
    digitalWrite(LED_PIN, HIGH);        // dark: waiting
    if (c == KNOCK) {
      sendReply(ANSWER);                // testimony first
      breakpointHere();                 // then the halt
    }
    // Any other byte: received and set aside.
  }
}
