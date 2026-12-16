// starstone_1 -- the sample DUT, strap edition: layer zero.
//
// The knock, simplified at Andrew's direction (2026-12-15):
// no three-line bit handshake on the auxiliary link. A knock
// is a LEVEL. The line into D8 is raised and held (by Keller,
// or by a plain wire strapping D8 to the 3V3 pad for the
// solo test), and this program's whole receiver is one poll:
// is the line up?
//
// Layer zero's response is the least there is: count the
// knock and stop on the marked line in the debugger. The
// response builds up from here in later layers (re-arming
// on the line's fall, the reply strap on D9), each proven
// before the next is added.
//
// Solo test: strap D8 to the 3V3 pad (right edge, third pad
// from the USB end). The program should stop on the marked
// line. Continue, and with the strap still on it stops
// again: a level, not an edge, and that is the proof.
//
// Pins (Andrew's wiring of record for the auxiliary link):
//   D8  -- the knock line, in, pulled down: LOW is rest,
//          HIGH is a knock standing
//   D9  -- the reply line, out, held LOW at this layer
//   LED -- lit while a knock stands

const int KNOCK_PIN = D8;
const int REPLY_PIN = D9;
const int LED_PIN = 15;  // GPIO15, active low, as starstone_0

volatile long loopCount = 0;   // climbs every pass of loop()
volatile long knockCount = 0;  // climbs once per knock taken

void breakpointHere() {
  knockCount = knockCount + 1;  // SET THE BREAKPOINT HERE
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);          // dark: no knock
  pinMode(KNOCK_PIN, INPUT_PULLDOWN);   // rest is LOW
  pinMode(REPLY_PIN, OUTPUT);
  digitalWrite(REPLY_PIN, LOW);         // nothing to say yet
}

void loop() {
  loopCount++;

  if (digitalRead(KNOCK_PIN) == HIGH) {
    digitalWrite(LED_PIN, LOW);         // lit: a knock stands
    breakpointHere();
  } else {
    digitalWrite(LED_PIN, HIGH);        // dark: rest
  }
}
