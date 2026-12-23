
#include <SPI.h>
#include <mcp2515.h>
#include <U8g2lib.h>
#include <string.h>

// =====================================
// NODE 2 CONFIGURATION
// =====================================

#define NODE_ID 2
#define CAN_CS 53
#define BUTTON_PIN 3

#define MCP_CLOCK MCP_16MHZ
#define CAN_BITRATE 500000UL

// =====================================
// TIMING
// =====================================

#define HEARTBEAT_INTERVAL 100
#define FAULT_TIMEOUT 2500
#define DEBOUNCE_TIME 50
#define DISPLAY_INTERVAL 250

// =====================================
// LCD CONFIGURATION
// =====================================

U8G2_ST7920_128X64_F_SW_SPI lcd(
  U8G2_R0,
  13,
  11,
  10,
  8
);

// =====================================
// CAN CONFIGURATION
// =====================================

MCP2515 canController(CAN_CS);

struct can_frame txMsg;
struct can_frame rxMsg;

#define MY_HEARTBEAT 0x102
#define PEER_HEARTBEAT 0x101

#define MY_BUTTON_ID 0x202
#define PEER_BUTTON_ID 0x201

// =====================================
// COUNTERS
// =====================================

uint32_t node1Count = 0;
uint32_t node2Count = 0;

// =====================================
// TIMERS
// =====================================

unsigned long lastHeartbeat = 0;
unsigned long lastReceived = 0;
unsigned long lastButtonTime = 0;
unsigned long lastDisplay = 0;
unsigned long busTimer = 0;

// =====================================
// STATUS
// =====================================

bool previousButton = HIGH;
bool canFault = true;
bool sendFault = false;
bool countPending = false;

// =====================================
// BUS LOAD VARIABLES
// =====================================

uint64_t busBits = 0;
float busLoad = 0.0;

// =====================================
// COUNT FRAME BITS
// =====================================

void countFrame(byte dlc) {

  uint32_t frameBits =
    47UL +
    (8UL * dlc) +
    ((33UL + 8UL * dlc) / 4UL);

  busBits += frameBits;
}

// =====================================
// SEND CAN MESSAGE
// =====================================

bool sendCAN(uint16_t id, byte value) {

  txMsg.can_id = id;
  txMsg.can_dlc = 1;
  txMsg.data[0] = value;

  if (canController.sendMessage(&txMsg)
      == MCP2515::ERROR_OK) {

    countFrame(1);
    return true;
  }

  return false;
}

// =====================================
// SEND BUTTON COUNT
// =====================================

bool sendButtonCount() {

  txMsg.can_id = MY_BUTTON_ID;
  txMsg.can_dlc = 4;

  txMsg.data[0] = (node2Count >> 24) & 0xFF;
  txMsg.data[1] = (node2Count >> 16) & 0xFF;
  txMsg.data[2] = (node2Count >> 8) & 0xFF;
  txMsg.data[3] = node2Count & 0xFF;

  if (canController.sendMessage(&txMsg)
      == MCP2515::ERROR_OK) {

    countFrame(4);
    countPending = false;
    return true;
  }

  countPending = true;
  return false;
}

// =====================================
// RECEIVE CAN MESSAGES
// =====================================

void receiveCAN() {

  for (byte i = 0; i < 10; i++) {

    if (canController.readMessage(&rxMsg)
        != MCP2515::ERROR_OK) {
      break;
    }

    unsigned long now = millis();

    countFrame(rxMsg.can_dlc);

    if (rxMsg.can_id == PEER_HEARTBEAT &&
        rxMsg.can_dlc >= 1) {

      lastReceived = now;
    }

    else if (rxMsg.can_id == PEER_BUTTON_ID &&
             rxMsg.can_dlc == 4) {

      lastReceived = now;

      node1Count =
        ((uint32_t)rxMsg.data[0] << 24) |
        ((uint32_t)rxMsg.data[1] << 16) |
        ((uint32_t)rxMsg.data[2] << 8) |
        ((uint32_t)rxMsg.data[3]);
    }
  }
}

// =====================================
// UPDATE BUS LOAD
// =====================================

void updateBusLoad() {

  unsigned long now = millis();

  unsigned long elapsed = now - busTimer;

  if (elapsed >= 1000) {

    uint64_t measuredBits = busBits;

    busLoad =
      ((double)measuredBits * 100000.0) /
      ((double)CAN_BITRATE * elapsed);

    Serial.print("Node 2 Measured bits: ");
    Serial.println((unsigned long)measuredBits);

    Serial.print("Node 2 Bus Load: ");
    Serial.print(busLoad, 4);
    Serial.println("%");

    busBits = 0;

    busTimer = now;
  }
}

// =====================================
// UPDATE LCD
// =====================================


void updateLCD() {

  char localText[22];
  char remoteText[22];
  char loadText[22];
  char loadValue[12];

  // Local button count
  snprintf(localText, sizeof(localText),
           "NODE %d COUNT: %lu",
           NODE_ID,
           (unsigned long)(NODE_ID == 1 ? node1Count : node2Count));

  // Remote button count
  snprintf(remoteText, sizeof(remoteText),
           "REMOTE COUNT: %lu",
           (unsigned long)(NODE_ID == 1 ? node2Count : node1Count));

  // Convert floating-point bus load into text
  dtostrf(busLoad, 5, 2, loadValue);

  // Create bus load string
  snprintf(loadText, sizeof(loadText),
           "BUS LOAD: %s%%", loadValue);

  // Draw LCD
  lcd.clearBuffer();

  lcd.setFont(u8g2_font_5x8_tf);

  lcd.drawStr(25, 8, "CAN BUS MONITOR");
  lcd.drawHLine(0, 11, 128);

  lcd.drawStr(0, 21, localText);
  lcd.drawStr(0, 31, remoteText);
  lcd.drawStr(0, 41, loadText);
;
  lcd.drawHLine(0, 46, 128);

  if (canFault) {
    lcd.drawStr(0, 57, "COMMUNICATION FAULT");
  }
  else if (sendFault) {
    lcd.drawStr(0, 57, "CAN TX ERROR");
  }
  else {
    lcd.drawStr(0, 57, "COMMUNICATION OK");
  }

  lcd.sendBuffer();
}


// =====================================
// SETUP
// =====================================

void setup() {

  Serial.begin(9600);

  pinMode(BUTTON_PIN, INPUT_PULLUP);

  pinMode(CAN_CS, OUTPUT);
  digitalWrite(CAN_CS, HIGH);

  SPI.begin();

  lcd.begin();

  lcd.clearBuffer();
  lcd.setFont(u8g2_font_5x8_tf);
  lcd.drawStr(25, 30, "NODE 2 STARTING");
  lcd.sendBuffer();

  if (canController.reset() != MCP2515::ERROR_OK) {
    Serial.println("MCP RESET ERROR");
    while (1);
  }

  if (canController.setBitrate(
        CAN_500KBPS, MCP_CLOCK)
      != MCP2515::ERROR_OK) {

    Serial.println("BITRATE ERROR");
    while (1);
  }

  if (canController.setNormalMode()
      != MCP2515::ERROR_OK) {

    Serial.println("CAN MODE ERROR");
    while (1);
  }

  unsigned long now = millis();

  lastHeartbeat = now;
  lastReceived = now;
  lastDisplay = now;
  busTimer = now;

  Serial.println("NODE 2 READY");
}

// =====================================
// MAIN LOOP
// =====================================

void loop() {

  unsigned long now = millis();

  // 1. RECEIVE CAN MESSAGES

  receiveCAN();

  // 2. SEND HEARTBEAT

  if (now - lastHeartbeat >= HEARTBEAT_INTERVAL) {

    lastHeartbeat = now;

    if (!sendCAN(MY_HEARTBEAT, 0x01)) {
      sendFault = true;
    }
  }

  // 3. COMMUNICATION FAULT

  canFault = (now - lastReceived > FAULT_TIMEOUT);

  // 4. BUTTON DETECTION

  bool buttonState = digitalRead(BUTTON_PIN);

  if (buttonState == LOW &&
      previousButton == HIGH &&
      now - lastButtonTime >= DEBOUNCE_TIME) {

    lastButtonTime = now;

    node2Count++;
    countPending = true;
  }

  previousButton = buttonState;

  // 5. SEND PENDING COUNT

  if (countPending) {

    if (sendButtonCount()) {
      sendFault = false;
    }
    else {
      sendFault = true;
    }
  }

  // 6. UPDATE BUS LOAD

  updateBusLoad();

  // 7. UPDATE LCD

  if (now - lastDisplay >= DISPLAY_INTERVAL) {

    lastDisplay = now;
    updateLCD();
  }
}
