
#include <WiFi.h>
#include <esp_bt.h>
#include <Arduino.h>
#include <SPI.h>
#include <RadioLib.h>


#define LORA_CS    8
#define LORA_SCK   9
#define LORA_MOSI  10
#define LORA_MISO  11
#define LORA_RST   12
#define LORA_BUSY  13
#define LORA_DIO1  14

SX1262 radio = new Module(LORA_CS, LORA_DIO1, LORA_RST, LORA_BUSY);


struct TelemetryField {
  float         value = 0;
  bool          stale = true; 
};

struct TelemetryFrame {
  TelemetryField ts;
  TelemetryField pa;
  TelemetryField tc;
  TelemetryField alt;
  TelemetryField sv;
  TelemetryField ax;
  TelemetryField ay;
  TelemetryField az;
  TelemetryField gx;
  TelemetryField gy;
  TelemetryField gz;
  TelemetryField it;
} frame;

// special case: ts is uint32, store separately
unsigned long tsValue = 0;
long          paValue = 0;

// Update one field by key
// returns true if key was recognized

bool updateField(String key, String val) {
  if (val.length() == 0) return false;

  if (key == "ts") {
    tsValue      = strtoul(val.c_str(), NULL, 10);
    frame.ts.stale = false;
    return true;
  }
  if (key == "pa") {
    paValue      = atol(val.c_str());
    frame.pa.stale = false;
    return true;
  }
  if (key == "tc")  { frame.tc.value  = atof(val.c_str()); frame.tc.stale  = false; return true; }
  if (key == "alt") { frame.alt.value = atof(val.c_str()); frame.alt.stale = false; return true; }
  if (key == "sv")  { frame.sv.value  = atof(val.c_str()); frame.sv.stale  = false; return true; }
  if (key == "ax")  { frame.ax.value  = atof(val.c_str()); frame.ax.stale  = false; return true; }
  if (key == "ay")  { frame.ay.value  = atof(val.c_str()); frame.ay.stale  = false; return true; }
  if (key == "az")  { frame.az.value  = atof(val.c_str()); frame.az.stale  = false; return true; }
  if (key == "gx")  { frame.gx.value  = atof(val.c_str()); frame.gx.stale  = false; return true; }
  if (key == "gy")  { frame.gy.value  = atof(val.c_str()); frame.gy.stale  = false; return true; }
  if (key == "gz")  { frame.gz.value  = atof(val.c_str()); frame.gz.stale  = false; return true; }
  if (key == "it")  { frame.it.value  = atof(val.c_str()); frame.it.stale  = false; return true; }

  return false;
}


int parsePacket(String payload) {
  payload.trim();
  if (payload.length() == 0) return 0;

  int freshCount = 0;
  int start = 0;

  while (start < (int)payload.length()) {
    int comma = payload.indexOf(',', start);
    String token;

    if (comma == -1) {
      token = payload.substring(start);
      start = payload.length();
    } else {
      token = payload.substring(start, comma);
      start = comma + 1;
    }

    token.trim();

    int colon = token.indexOf(':');
    if (colon == -1) continue;

    String key = token.substring(0, colon);
    String val = token.substring(colon + 1);

    if (updateField(key, val)) freshCount++;
  }

  return freshCount;
}


void printFrame(int freshCount, int heldCount) {
  Serial.print("[Check] Fresh: ");
  Serial.print(freshCount);
  Serial.print("/12 | Held: ");
  Serial.print(heldCount);
  Serial.println("/12");

  if (freshCount == 12) {
    Serial.println("[STATUS]: SUCCESS - All 12 fields received");
  } else if (freshCount > 0) {
    Serial.println("[STATUS]: PARTIAL - Some fields held from last packet");
  } else {
    Serial.println("[STATUS]: WARNING - No valid fields in this packet");
  }

// for testing only
  Serial.print(tsValue);              Serial.print(",");
  Serial.print(paValue);              Serial.print(",");
  Serial.print(frame.tc.value,  2);   Serial.print(",");
  Serial.print(frame.alt.value, 2);   Serial.print(",");
  Serial.print(frame.sv.value,  2);   Serial.print(",");
  Serial.print(frame.ax.value,  3);   Serial.print(",");
  Serial.print(frame.ay.value,  3);   Serial.print(",");
  Serial.print(frame.az.value,  3);   Serial.print(",");
  Serial.print(frame.gx.value,  4);   Serial.print(",");
  Serial.print(frame.gy.value,  4);   Serial.print(",");
  Serial.print(frame.gz.value,  4);   Serial.print(",");
  Serial.println(frame.it.value, 2);
}

//disconnect wifi, no limit range for 
void setup() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  btStop();
  esp_bt_controller_disable();
  Serial.begin(115200);
  delay(3000);
  


  Serial.println("setting yeah");

  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_CS);

  Serial.print("passed lora pin check ---- ");
  int state = radio.begin(915.0, 250.0, 9, 7, 0x12, 22, 12);

  if (state == RADIOLIB_ERR_NONE) {
    Serial.println("Success!");
    radio.setCRC(false); //ปิดการตัดลัญญาณ(no more blocking range)
  } else {
    Serial.print("Failed! Error Code: ");
    Serial.println(state);
    while (true);
  }

  Serial.println("Listening for Telemetry");

}

void loop() {
  
  String receivedPayload;
  int state = radio.receive(receivedPayload);

  if (state == RADIOLIB_ERR_NONE) {

    //fresh = ค่าใหม่ แพคเกจใหม่
    int freshCount = parsePacket(receivedPayload);
    int heldCount  = 12 - freshCount;

    // print raw packet
    Serial.print("[Raw Packet]: ");
    Serial.println(receivedPayload);

    // print honest frame(fresh and held from last packet)
    printFrame(freshCount, heldCount);

    
    Serial.print("[Signal Link]: RSSI = ");
    Serial.print(radio.getRSSI());
    Serial.print(" dBm | SNR = ");
    Serial.print(radio.getSNR());
    Serial.println(" dB\n");

  } else if (state == RADIOLIB_ERR_RX_TIMEOUT) {
  

  } else if (state == RADIOLIB_ERR_CRC_MISMATCH) {
    Serial.println("[WARN] Corrupt packet dropped! (CRC Mismatch)");

  } else {
    Serial.print("[ERROR] Reception failed. Code: ");
    Serial.println(state);
  }
}