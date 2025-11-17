#include <ModbusMaster.h>
#include <SPI.h>
#include <SD.h>

// RS485 PINS
#define RS485_DE_RE_PIN 4
#define RS485_RX_PIN    16
#define RS485_TX_PIN    17

// SD CARD PINS
#define SD_CS_PIN       5
#define SD_SCK_PIN      18
#define SD_MISO_PIN     19
#define SD_MOSI_PIN     23

HardwareSerial RS485Serial(1);
ModbusMaster node;

const uint8_t  SCANNER_SLAVE_ID = 2;
const uint32_t MODBUS_BAUD      = 9600;

const uint16_t START_ADDRESS    = 1102;
const uint8_t  NUM_REGS_TO_READ = 10;

const char *LOG_FILE = "/scanner_log.csv";

// choose delimiter for Excel (semicolon works better in many locales)
const char CSV_DELIM = ';';

void preTransmission() {
  digitalWrite(RS485_DE_RE_PIN, HIGH);
  delayMicroseconds(100);
}

void postTransmission() {
  delayMicroseconds(100);
  digitalWrite(RS485_DE_RE_PIN, LOW);
}


void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== ESP32 RS485 + SD Logger ===");

  // RS485 INIT
  pinMode(RS485_DE_RE_PIN, OUTPUT);
  digitalWrite(RS485_DE_RE_PIN, LOW);

  RS485Serial.begin(MODBUS_BAUD, SERIAL_8N1, RS485_RX_PIN, RS485_TX_PIN);
  node.begin(SCANNER_SLAVE_ID, RS485Serial);
  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);

  Serial.println("RS485 Config: Slave ID=2, 9600 baud, 8N1\n");

  // SD CARD INIT
  SPI.begin(SD_SCK_PIN, SD_MISO_PIN, SD_MOSI_PIN);
  if (!SD.begin(SD_CS_PIN)) {
    Serial.println("[SD] Initialization FAILED!");
  } else {
    Serial.println("[SD] Initialized OK");

    // create file + header if it doesn't exist
    if (!SD.exists(LOG_FILE)) {
      File f = SD.open(LOG_FILE, FILE_WRITE);
      if (f) {
        f.print("time");
        for (int i = 0; i < NUM_REGS_TO_READ; i++) {
          f.print(CSV_DELIM);
          f.print("reg");
          f.print(START_ADDRESS + i);
        }
        f.println();
        f.close();
        Serial.println("[SD] Created log file with header");
      } else {
        Serial.println("[SD] Failed to create log file");
      }
    }
  }
}


void loop() {
  uint8_t result = node.readHoldingRegisters(START_ADDRESS, NUM_REGS_TO_READ);

  if (result == node.ku8MBSuccess) {
    Serial.println("RS485: OK  (Holding Registers 1102–1111)\n");
    Serial.println("Idx\tAddr\tValue");
    Serial.println("-------------------------");

    uint16_t values[NUM_REGS_TO_READ];

    for (uint8_t i = 0; i < NUM_REGS_TO_READ; i++) {
      values[i] = node.getResponseBuffer(i);

      Serial.print(i);
      Serial.print("\t");
      Serial.print(START_ADDRESS + i);
      Serial.print("\t");
      Serial.println(values[i]);
    }

    Serial.println("----\n");

    // LOG TO SD CARD
    File file = SD.open(LOG_FILE, FILE_APPEND);
    if (file) {
      unsigned long t = millis() / 1000;

      // time first
      file.print(t);

      // then each register separated by CSV_DELIM
      for (uint8_t i = 0; i < NUM_REGS_TO_READ; i++) {
        file.print(CSV_DELIM);
        file.print(values[i]);
      }

      file.println();
      file.close();
      Serial.println("[SD] Logged data.\n");
    } else {
      Serial.println("[SD] ERROR writing to file.\n");
    }

  } else {
    Serial.print("RS485: FAIL (code = ");
    Serial.print(result);
    Serial.println(")\n");
  }

  delay(1000);  // 1-second logging interval
}