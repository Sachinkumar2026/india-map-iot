#include <Arduino.h>
#include <BluetoothA2DPSource.h>
#include <SD.h>
#include <SPI.h>
#include <MFRC522.h>
#include "driver/i2s.h"

// =================================================
// ================= PIN DEFINITIONS ===============
// =================================================

// 74HC165 (inputs)
#define PL     0
#define CP     18
#define Q7     19

// 74HC595 (LEDs)
#define LATCH  16
#define CLOCK  33
#define DATA   13

// SD (HSPI)
#define SD_CS   21
#define SD_SCK  14
#define SD_MISO 22
#define SD_MOSI 23

// LEDs
#define BT_LED       15
#define CORRECT_LED  32
#define WRONG_LED    12

// Buttons
#define QUIZ_BUTTON_NUM 36
#define MODE_BUTTON_NUM 37

// I2S
#define I2S_BCLK 26
#define I2S_LRCK 25
#define I2S_DOUT 27

// RFID
#define RFID_SS   2
#define RFID_RST  4
#define RFID_SCK  5
#define RFID_MOSI 17
#define RFID_MISO 35

// =================================================
// ================= GLOBAL OBJECTS ================
// =================================================

BluetoothA2DPSource a2dp_source;
SPIClass sdSPI(HSPI);
MFRC522 mfrc(RFID_SS, RFID_RST);

File audioFile;

bool bluetoothMode = true;
bool streamPaused = true;
bool localPaused = true;

int16_t audioBuffer[512];
size_t bufPos = 0, bufLen = 0;


// =================================================
// ================= I2S INIT ======================
// =================================================

void initI2S() {

  i2s_driver_uninstall(I2S_NUM_0);

  i2s_config_t cfg = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
    .sample_rate = 44100,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,

    // ⭐ STABLE SETTINGS
    .dma_buf_count = 6,
    .dma_buf_len   = 512,

    .use_apll = false,
    .tx_desc_auto_clear = true,
    .fixed_mclk = 0
  };

  i2s_pin_config_t pins = {
    .bck_io_num   = I2S_BCLK,
    .ws_io_num    = I2S_LRCK,
    .data_out_num = I2S_DOUT,
    .data_in_num  = I2S_PIN_NO_CHANGE
  };

  i2s_driver_install(I2S_NUM_0, &cfg, 0, NULL);
  i2s_set_pin(I2S_NUM_0, &pins);
}


// =================================================
// ============== SHIFT REGISTERS ==================
// =================================================

uint64_t read165_all() {

  digitalWrite(PL, LOW);
  delayMicroseconds(5);
  digitalWrite(PL, HIGH);

  uint64_t val = 0;

  for (int i = 0; i < 5; i++) {
    val = (val << 8) | shiftIn(Q7, CP, MSBFIRST);
  }

  return ~val;
}

void write595_all(uint32_t value) {

  digitalWrite(LATCH, LOW);

  for (int i = 3; i >= 0; i--) {
    shiftOut(DATA, CLOCK, MSBFIRST, (value >> (i * 8)) & 0xFF);
  }

  digitalWrite(LATCH, HIGH);
}


// =================================================
// ================= AUDIO ==========================
// =================================================

size_t readAudioSamples() {

  if (!audioFile) return 0;

  size_t read = audioFile.read((uint8_t*)audioBuffer,
                               sizeof(audioBuffer));

  return read / sizeof(int16_t);
}


// ---------- Bluetooth callback ----------

int32_t get_sound_data(Frame *frame, int32_t count) {

  if (streamPaused || !audioFile) {
    memset(frame, 0, count * sizeof(Frame));
    return count;
  }

  for (int i = 0; i < count; i++) {

    if (bufPos >= bufLen) {

      bufLen = readAudioSamples();
      bufPos = 0;

      if (bufLen == 0) {
        streamPaused = true;
        memset(&frame[i], 0, (count - i) * sizeof(Frame));
        return count;
      }
    }

    int16_t s = audioBuffer[bufPos++];

    frame[i].channel1 = s;
    frame[i].channel2 = s;
  }

  return count;
}


// ---------- Open WAV ----------

bool openAudio(const char* file) {

  if (!SD.exists(file)) return false;

  if (audioFile) audioFile.close();

  audioFile = SD.open(file);

  if (!audioFile) return false;

  audioFile.seek(44);   // Skip WAV header

  bufPos = bufLen = 0;

  streamPaused = !bluetoothMode;
  localPaused  = bluetoothMode;

  return true;
}


// ---------- Local I2S playback ----------

void playLocalAudio() {

  if (localPaused || !audioFile) return;

  if (bufPos >= bufLen) {

    bufLen = readAudioSamples();
    bufPos = 0;

    if (bufLen == 0) {
      localPaused = true;
      return;
    }
  }

  size_t bytes;

  i2s_write(I2S_NUM_0,
            &audioBuffer[bufPos],
            (bufLen - bufPos) * sizeof(int16_t),
            &bytes,
            portMAX_DELAY);

  bufPos += bytes / sizeof(int16_t);
}


// =================================================
// ================= RFID ===========================
// =================================================

String getUidString(MFRC522::Uid &u) {

  String s;

  for (byte i = 0; i < u.size; i++) {
    if (u.uidByte[i] < 0x10) s += "0";
    s += String(u.uidByte[i], HEX);
  }

  s.toLowerCase();
  return s;
}


// =================================================
// ================= SETUP ==========================
// =================================================

void setup() {

  Serial.begin(115200);
  delay(800);

  // 165 pins
  pinMode(PL, OUTPUT); digitalWrite(PL, HIGH);
  pinMode(CP, OUTPUT);
  pinMode(Q7, INPUT);

  // 595 pins
  pinMode(LATCH, OUTPUT);
  pinMode(CLOCK, OUTPUT);
  pinMode(DATA, OUTPUT);

  // LEDs
  pinMode(BT_LED, OUTPUT);
  pinMode(CORRECT_LED, OUTPUT);
  pinMode(WRONG_LED, OUTPUT);

  write595_all(0xFFFFFFFF);

  // I2S
  initI2S();

  // SD
  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);

  if (!SD.begin(SD_CS, sdSPI)) {
    Serial.println("SD failed");
    while (1);
  }

  // RFID
  SPI.begin(RFID_SCK, RFID_MISO, RFID_MOSI, -1);
  mfrc.PCD_Init();

  // Bluetooth start (STABLE)
  a2dp_source.start("ESP32 Audio", get_sound_data);
  a2dp_source.set_volume(90);
  a2dp_source.set_auto_reconnect(false);

  // Start audio
  openAudio("/test.wav");
}


// =================================================
// ================= LOOP ===========================
// =================================================

void loop() {

  digitalWrite(BT_LED, a2dp_source.is_connected());

  // ---- Read switches (optional demo) ----
  uint64_t switches = read165_all();

  if ((switches & 1) == 0) {   // First switch pressed
    openAudio("/test.wav");
  }

  // ---------- RFID ----------
  if (mfrc.PICC_IsNewCardPresent()
      && mfrc.PICC_ReadCardSerial()) {

    String uid = getUidString(mfrc.uid);
    Serial.println(uid);

    // Toggle Bluetooth/local playback
    bluetoothMode = !bluetoothMode;

    openAudio("/test.wav");

    mfrc.PICC_HaltA();
    mfrc.PCD_StopCrypto1();
  }

  // ---------- Local playback ----------
  playLocalAudio();

  delay(2);   // ⭐ VERY IMPORTANT
}
