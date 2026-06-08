#include <WiFi.h>
#include <esp_bt.h>
#include <Arduino.h>
#include <SPI.h>
#include <RadioLib.h> // Library for SX1262 LoRa module


#define LORA_CS    8
#define LORA_SCK   9
#define LORA_MOSI  10
#define LORA_MISO  11
#define LORA_RST   12
#define LORA_BUSY  13
#define LORA_DIO1  14


//uart pin

#define RX2_PIN 45
#define TX2_PIN 46
#define UART2_BAUDRATE 115200


SX1262 radio = new Module(LORA_CS, LORA_DIO1, LORA_RST, LORA_BUSY);

// get tele from uart
String telemetryData = "";

void setup() {
  // close wifi and bluetooth
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);

  
  btStop();
  esp_bt_controller_disable();
  
  Serial.begin(115200);

  
  Serial2.begin(UART2_BAUDRATE, SERIAL_8N1, RX2_PIN, TX2_PIN);


  Serial.println("[INFO] Native ESP32-S3 Transmitter Ready");
  
  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_CS);


  // Carrier Frequency: 915.0 MHz
  // Bandwidth: 125.0 kHz
  // Spreading Factor: 9
  // Coding Rate: 7
  // Sync Word: 0x12 (Standard Private Network)
  // Output Power: 20 dBm (Max power for long range)
  Serial.print("📡 Initializing LoRa SX1262... ");
  int state = radio.begin(915.0, 250.0, 9, 7, 0x12, 22, 12); // Fre Mhz,bandwidth (Ghz), sf,coding rate, sync word key id, output pow, open signal
  
  //chatGPT wrote this, hardware failure detecter 
  if (state == RADIOLIB_ERR_NONE) {
    Serial.println("Success!");
    radio.setCRC(false);
  } else {
    Serial.print("Failed! Error Code: ");
    Serial.println(state);
    while (true); 
  }
  Serial.println("====================================\n");
}

void loop() {

  while (Serial2.available() > 0) {
    char c = Serial2.read();
    
    if (c == '\n') { // Check for new line
      telemetryData.trim();
      
      if (telemetryData.length() > 0) {
        Serial.print("[From STM32]: ");
        Serial.println(telemetryData);
        
       
        sendTelemetryViaLoRa(telemetryData);
      }
      telemetryData = "";
    } else {
      telemetryData += c;
    }
  }
}


void sendTelemetryViaLoRa(String payload) {
  Serial.print("[LoRa] Transmitting packet... ");
  

  int state = radio.transmit(payload);
  //chatGPT
  if (state == RADIOLIB_ERR_NONE) {
    Serial.println("Done!");
  } else {
    Serial.print("Error! Code: ");
    Serial.println(state);
  }
}