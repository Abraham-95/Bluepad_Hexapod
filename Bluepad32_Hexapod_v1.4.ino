#include <Bluepad32.h>

#define HEADER1 0xAA
#define HEADER2 0xBB
#define TYPE_CONTROL 0xCC
#define DEBUG_CONTROLLER 0 //1->ON 0->OFF 

ControllerPtr myControllers[BP32_MAX_GAMEPADS];

bool waitingForDone = false;

const uint8_t connected       = 0x3;
const uint8_t buttonsPackage  = 0x5;
const uint8_t miscPackage     = 0x7;
const uint8_t dpadPackage     = 0x9;
const uint8_t analogPackage   = 0xB;
const uint8_t disconnected    = 0xFA;
const uint8_t control         = 0xFB;
const uint8_t settings        = 0xFC;

void onConnectedController(ControllerPtr ctl) {
  bool foundEmptySlot = false;
  for (int i = 0; i < BP32_MAX_GAMEPADS; i++) {
    if (myControllers[i] == nullptr) {
      Serial.printf("CALLBACK: Controller is connected, index=%d\n", i);

      Serial.write(connected); //Send Controller Connected
      //Serial.write(control);          //Send Control Data 
      //Serial.write(settings);         //Send Settings Data

      ControllerProperties properties = ctl->getProperties();
      Serial.printf("Controller model: %s, VID=0x%04x, PID=0x%04x\n", ctl->getModelName().c_str(), properties.vendor_id, properties.product_id);
      myControllers[i] = ctl;
      foundEmptySlot = true;
      break;
      }
    }
    if (!foundEmptySlot) {
      Serial.println("CALLBACK: Controller connected, but could not found empty slot");
    }
}

void onDisconnectedController(ControllerPtr ctl) {
  bool foundController = false;
  for (int i = 0; i < BP32_MAX_GAMEPADS; i++) {
    if (myControllers[i] == ctl) {
      Serial.printf("CALLBACK: Controller disconnected from index=%d\n", i);
      myControllers[i] = nullptr;
      Serial.println(disconnected, HEX); Serial.write(disconnected);
      foundController = true;
      break;
    }
  }
  if (!foundController) {
    Serial.println("CALLBACK: Controller disconnected, but not found in myControllers");
  }
}

// ========= GAME CONTROLLER ACTIONS SECTION ========= //
void processGamepad(ControllerPtr ctl) {
  uint8_t buttons = ctl->buttons();
  uint8_t misc    = ctl->miscButtons();
  uint8_t dpad    = ctl->dpad();
  int16_t lx      = ctl->axisX();
  int16_t ly      = ctl->axisY();
  int16_t rx      = ctl->axisRX();
  int16_t ry      = ctl->axisRY();

  int threshold = 30;

  int8_t lxMapped = applyDeadzone(lx, threshold);
  int8_t lyMapped = applyDeadzone(ly, threshold);
  int8_t rxMapped = applyDeadzone(rx, threshold);
  int8_t ryMapped = applyDeadzone(ry, threshold);

  sendControlPacket(buttons, misc, dpad, lxMapped, lyMapped, rxMapped, ryMapped);
  //debugPrintController(buttons, misc, dpad, lxMapped, lyMapped, rxMapped, ryMapped);
}

void sendControlPacket(uint8_t buttons,uint8_t misc,uint8_t dpad,int8_t lx,int8_t ly,int8_t rx,int8_t ry) {
  uint8_t length = 7;

  uint8_t checksum = TYPE_CONTROL ^ length ^ buttons ^ misc ^ dpad ^ lx ^ ly ^ rx ^ ry;

  Serial.write(HEADER1); Serial.write(HEADER2); Serial.write(TYPE_CONTROL); Serial.write(length);

  Serial.write(buttons); Serial.write(misc); Serial.write(dpad);
  Serial.write(lx); Serial.write(ly);
  Serial.write(rx); Serial.write(ry);

  Serial.write(checksum);
}

int8_t applyDeadzone(int16_t raw, int thresholdMapped) {
  int8_t mapped = constrain(map(raw, -512, 512, -127, 127),-127, 127);

  if (abs(mapped) < thresholdMapped) return 0;

  int sign = (mapped > 0) ? 1 : -1;
  int adjusted = abs(mapped) - thresholdMapped;
  int maxRange = 127 - thresholdMapped;
  int scaled = map(adjusted, 0, maxRange, 0, 127);

  return constrain(sign * scaled, -127, 127);
}

void debugPrintController(uint8_t buttons,uint8_t misc,uint8_t dpad,int8_t lx,int8_t ly,int8_t rx,int8_t ry) {
#if DEBUG_CONTROLLER
  static uint32_t lastPrint = 0;

  // Print max 20x per detik
  if (millis() - lastPrint < 20) return;
  lastPrint = millis();

  Serial.println("");
  Serial.println("====== CONTROLLER DEBUG ======");
  Serial.print("Buttons : 0x"); Serial.println(buttons, HEX);
  Serial.print("Misc    : 0x"); Serial.println(misc, HEX);
  Serial.print("DPad    : 0x"); Serial.println(dpad, HEX);

  Serial.print("LX: "); Serial.print(lx);
  Serial.print("  LY: "); Serial.print(ly);
  Serial.print("  RX: "); Serial.print(rx);
  Serial.print("  RY: "); Serial.println(ry);
  Serial.println("==============================");
#endif
}

void processControllers() {
  for (auto myController : myControllers) {
    if (myController && myController->isConnected() && myController->hasData()) {
      if (myController->isGamepad()) {
         processGamepad(myController);
      } else {Serial.println("Unsupported controller");}
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(32, OUTPUT);
  digitalWrite(32, HIGH);
  //Serial2.begin(115200, SERIAL_8N1, 16, 17);
  Serial.printf("Firmware: %s\n", BP32.firmwareVersion());
  const uint8_t* addr = BP32.localBdAddress();
  Serial.printf("BD Addr: %2X:%2X:%2X:%2X:%2X:%2X\n", addr[0], addr[1], addr[2], addr[3], addr[4], addr[5]);

  BP32.setup(&onConnectedController, &onDisconnectedController);
}

void loop() {
  bool dataUpdated = BP32.update();
  if (dataUpdated)
    processControllers();  
  delay(10);
}