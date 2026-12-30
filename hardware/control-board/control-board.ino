/* Rack Suite control board - Teensy 4.1
   8 encoders with 16-LED rings, 6 buttons, 2 footswitches, USB MIDI.

   Arduino IDE: Board "Teensy 4.1", USB Type "Serial + MIDI".
   Libraries Encoder, Bounce2 and WS2812Serial install with Teensyduino.

   MIDI, all on channel 16:
     board -> app   CC 16-23      knob 1-8 turned: 64 + steps (65 = +1, 63 = -1)
                    Note 0-7      knob 1-8 pressed / released
                    Note 8-13     BYPASS, MUTE, PRESET-, PRESET+, PAGE-, PAGE+
                    Note 14-15    footswitch tip, ring
     app -> board   CC 16-23      ring value, 0-127
                    SysEx F0 7D 01 <knob 0-7> <r> <g> <b> F7   ring colour, 0-127 each

   Until the app sends a ring value, the rings follow the knobs by themselves,
   so the board can be tested with nothing else connected. */

#include <Bounce2.h>
#include <Encoder.h>
#include <WS2812Serial.h>

const int KNOBS = 1;            // Phase 1: 1.  Phase 2: 8.
const bool FLIP_KNOBS = false;  // true if turning right counts down

const int LEDS_PER_RING = 16;
const int LED_PIN = 1;
const int NUM_LEDS = 8 * LEDS_PER_RING;
const int BRIGHTNESS = 40;      // 0-255. 40 keeps 128 LEDs near 1.2 A at full white.
const int CHANNEL = 16;
const int CC_FIRST = 16;
const int COUNTS_PER_CLICK = 4;

Encoder knobs[8] = { {2, 3}, {5, 6}, {10, 11}, {24, 25}, {27, 28}, {31, 32}, {34, 35}, {37, 38} };

const int NUM_SWITCHES = 16;    // 0-7 knob presses, 8-13 buttons, 14-15 footswitch
const int SWITCH_PINS[NUM_SWITCHES] = { 4, 9, 12, 26, 30, 33, 36, 39,
                                        14, 15, 16, 17, 18, 19, 22, 23 };
Bounce switches[NUM_SWITCHES];

byte drawingMemory[NUM_LEDS * 3];
DMAMEM byte displayMemory[NUM_LEDS * 12];
WS2812Serial leds(NUM_LEDS, displayMemory, drawingMemory, LED_PIN, WS2812_GRB);

long lastClicks[8];
int ringValue[8];
byte ringColour[8][3];
bool appConnected = false;
bool ringsChanged = true;
elapsedMillis sinceDraw;

void setRing(int knob, int value) {
  ringValue[knob] = constrain(value, 0, 127);
  ringsChanged = true;
}

void onControlChange(byte channel, byte control, byte value) {
  if (channel != CHANNEL || control < CC_FIRST || control >= CC_FIRST + 8) return;
  appConnected = true;
  setRing(control - CC_FIRST, value);
}

void onSysEx(byte *data, unsigned int size) {
  if (size != 8 || data[1] != 0x7D || data[2] != 0x01 || data[3] > 7) return;
  for (int c = 0; c < 3; c++) ringColour[data[3]][c] = data[4 + c] * 2;
  ringsChanged = true;
}

void drawRings() {
  for (int k = 0; k < KNOBS; k++) {
    // Total light in the ring, in 1/256 of an LED, so the last LED fades smoothly.
    const long lit = (long) ringValue[k] * LEDS_PER_RING * 256 / 127;
    for (int i = 0; i < LEDS_PER_RING; i++) {
      const long level = constrain(lit - i * 256L, 0L, 256L);
      int rgb[3];
      for (int c = 0; c < 3; c++) rgb[c] = ringColour[k][c] * level / 256 * BRIGHTNESS / 255;
      leds.setPixel(k * LEDS_PER_RING + i, rgb[0], rgb[1], rgb[2]);
    }
  }
  leds.show();
}

void setup() {
  for (int k = 0; k < 8; k++) {
    ringColour[k][0] = 255; ringColour[k][1] = 120; ringColour[k][2] = 20;  // Rack Suite orange
  }
  for (int s = 0; s < NUM_SWITCHES; s++) {
    switches[s].attach(SWITCH_PINS[s], INPUT_PULLUP);
    switches[s].interval(5);
  }
  usbMIDI.setHandleControlChange(onControlChange);
  usbMIDI.setHandleSystemExclusive(onSysEx);
  leds.begin();
  Serial.begin(115200);
}

void loop() {
  while (usbMIDI.read()) {}

  for (int k = 0; k < KNOBS; k++) {
    const long count = knobs[k].read();
    const long clicks = (count >= 0 ? count + COUNTS_PER_CLICK / 2
                                    : count - COUNTS_PER_CLICK / 2) / COUNTS_PER_CLICK;
    int steps = constrain(clicks - lastClicks[k], -63L, 63L);
    if (steps == 0) continue;
    lastClicks[k] += steps;
    if (FLIP_KNOBS) steps = -steps;
    usbMIDI.sendControlChange(CC_FIRST + k, 64 + steps, CHANNEL);
    if (!appConnected) setRing(k, ringValue[k] + steps * 2);
    Serial.printf("knob %d  %+d\n", k + 1, steps);
  }

  for (int s = 0; s < NUM_SWITCHES; s++) {
    if (!switches[s].update()) continue;
    const bool pressed = !switches[s].read();
    if (pressed) usbMIDI.sendNoteOn(s, 127, CHANNEL);
    else         usbMIDI.sendNoteOff(s, 0, CHANNEL);
    Serial.printf("switch %d  %s\n", s, pressed ? "down" : "up");
  }

  if (ringsChanged && sinceDraw >= 16) {
    ringsChanged = false;
    sinceDraw = 0;
    drawRings();
  }
}
