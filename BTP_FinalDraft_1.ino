#include <SPI.h>
#include <MFRC522.h>
#include <SD.h>
#include "BluetoothA2DPSource.h"

#define RFID_SS 5
#define RFID_RST 4

#define SD_CS 21
#define SD_SCK 14
#define SD_MISO 22
#define SD_MOSI 27

#define SR_DATA 13
#define SR_CLOCK 33
#define SR_LATCH 16

#define LANG_SWITCH 32
#define MODE_SWITCH 25

MFRC522 mfrc(RFID_SS, RFID_RST);

SPIClass sdSPI(HSPI);

BluetoothA2DPSource a2dp;

File audioFile;

const uint8_t NUM_74HC595 = 4;

bool isPlaying = false;

unsigned long lastCardTime = 0;

String lastCardUID = "";

// ================= LANGUAGE =================

String currentLanguage = "HI";

bool lastSwitchState = LOW;
bool currentSwitchState = LOW;

// ================= MODE =================

String currentMode = "LEARN";

String currentDifficulty = "EASY";

bool quizSelectionMode = false;

bool lastModeSwitchState = LOW;
bool currentModeSwitchState = LOW;

// ================= QUIZ =================

bool waitingForAnswer = false;

String correctAnswerUID = "";

int currentQuestion = 0;

int score = 0;

int wrongStreak = 0;

unsigned long quizStartTime = 0;

// ================= RFID MAP =================

struct CardMap {
  const char* uid;
  int led;
  const char* audio;
};

// ================= QUESTION MAP =================

struct QuestionMap {

  const char* englishFile;

  const char* hindiFile;

  const char* answerUID;
};

// ================= TOP 10 QUESTIONS =================

// ================= EASY QUESTIONS =================

QuestionMap easyQuestions[] = {

  { "/q1.wav", "/ques14h.wav", "935A0904" },//mh
  { "/q2.wav", "/ques2h.wav", "B9B70704" },
  { "/q15.wav", "/ques3h.wav", "ABD1F18E" },
  { "/q47.wav", "/ques4h.wav", "ABD1F18E" },
  { "/q4.wav", "/ques5h.wav", "ABD1F18E" },
  { "/q27.wav", "/ques17h.wav", "143992A0" },
  { "/q40.wav", "/ques54h.wav", "49930704" },
  { "/q15.wav", "/ques15h.wav", "B9B70704" },
  { "/q70.wav", "/ques25h.wav", "E59A7797" },
  { "/q46.wav", "/ques21h.wav", "143992A0" }

};

// ================= MEDIUM QUESTIONS =================

QuestionMap mediumQuestions[] = {

  { "/q9.wav", "/ques6h.wav", "03076F06" },
  { "/q7.wav", "/ques7h.wav", "ABD1F18E" },
  { "/q39.wav", "/ques8h.wav", "E7780704" },
  { "/q59.wav", "/ques9h.wav", "03076F06" },
  { "/q67.wav", "/ques10h.wav", "E7780704" },
  { "/q12.wav", "/ques22h.wav", "E59A7797" },
  { "/q58.wav", "/ques20h.wav", "8A2C0704" },
  { "/q56.wav", "/ques19h.wav", "49930704" },
  { "/q15.wav", "/ques15h.wav", "B9B70704" },
  { "/q70.wav", "/ques25h.wav", "E59A7797" },
  { "/q46.wav", "/ques21h.wav", "143992A0" }


};

// ================= HARD QUESTIONS =================

QuestionMap hardQuestions[] = {

  { "/q60.wav", "/ques11h.wav", "415C0604" },
  { "/q54.wav", "/ques12h.wav", "03076F06" },
  { "/q13.wav", "/ques13h.wav", "935A0904" },
  { "/q14.wav", "/ques14h.wav", "E7780704" },
  { "/q15.wav", "/ques15h.wav", "B9B70704" },
  { "/q70.wav", "/ques25h.wav", "E59A7797" },
  { "/q46.wav", "/ques21h.wav", "143992A0" }

};

// ================= ACTIVE QUESTION SET =================

QuestionMap* activeQuestions = easyQuestions;

// ================= RFID AUDIO MAP =================

CardMap cardList[] = {

  { "03076F06", 0, "/Rajasthan.wav" },
  { "F551BD97", 1, "/Jammu and Kashmir.wav" },
  { "8B579D8E", 2, "/Haryana.wav" },
  { "E59A7797", 3, "/Punjab.wav" },
  { "ABD1F18E", 4, "/Delhi.wav" },
  { "1A954EA1", 5, "/Ladakh.wav" },//ladak
  { "846B1DA0", 6, "/Himachal Pradesh.wav" },//himachal
  { "E5B0D697", 7, "/UttaraKhand.wav" },
  { "143992A0", 8, "/Gujarat.wav" },
  { "FA6847A0", 9, "/Goa.wav" },

  { "935A0904", 10, "/Maharashtra.wav" },
  { "39740604", 11, "/Telangana.wav" },
  { "B34BE6DF", 12, "/Madhaya Pradesh.wav" },
  { "975E0804", 13, "/Chhattisgarh.wav" },
  { "49930704", 14, "/Odisha.wav" },
  { "E7780704", 15, "/Uttar Pradesh.wav" },
  { "82E00904", 16, "/Assam.wav" },
  { "15FD0504", 17, "/Dadar and Nagar Haveli and Daman and Diu.wav" },
  { "C5980504", 18, "/Puducherry.wav" },
  { "8A2C0704", 19, "/Tamil Nadu.wav" },

  { "D1520704", 20, "/Karnataka.wav" },
  { "775E0604", 21, "/Jharkhand.wav" },
  { "415C0604", 22, "/West Bengal.wav" },
  { "B9B70704", 23, "/Bihar.wav" },
  { "D4EE0604", 24, "/Arunachal Pradesh.wav" },

  { "A2B30604", 31, "/Manipur.wav" },//led issue
  { "7D930704", 30, "/Meghalaya.wav" },//led issue
  { "F6A30504", 29, "/Mizoram.wav" },//led isuue
  { "C5770504", 28, "/Nagaland.wav" },//led issue
  { "02A40504", 27, "/Tripura.wav" },//led issue

  { "AEF90604", 26, "/Lakshwadeep.wav" },//led issue
  { "B529BF97", 25, "/Sikkim.wav" },//led issue

};

// ================= LED =================

void setLeds(int activeLed) {

  uint8_t buf[NUM_74HC595];

  for (int i = 0; i < NUM_74HC595; i++) {
    buf[i] = 0xFF;
  }

  if (activeLed >= 0 && activeLed < (NUM_74HC595 * 8)) {

    int reg = activeLed / 8;
    int bit = activeLed % 8;

    buf[reg] &= ~(1 << bit);
  }

  digitalWrite(SR_LATCH, LOW);

  for (int i = NUM_74HC595 - 1; i >= 0; --i) {
    shiftOut(SR_DATA, SR_CLOCK, MSBFIRST, buf[i]);
  }

  digitalWrite(SR_LATCH, HIGH);
}

// ================= UID =================

String getUidString(MFRC522::Uid& u) {

  String s = "";

  for (byte i = 0; i < u.size; i++) {

    if (u.uidByte[i] < 0x10)
      s += "0";

    s += String(u.uidByte[i], HEX);
  }

  s.toLowerCase();

  return s;
}

// ================= AUDIO CALLBACK =================

int32_t getData(uint8_t* data, int32_t len) {

  if (!audioFile || !audioFile.available()) {
    isPlaying = false;
    return 0;
  }

  int32_t bytesRead = audioFile.read(data, len);

  if (bytesRead <= 0) {
    isPlaying = false;
    return 0;
  }

  return bytesRead;
}

// ================= LANGUAGE FOLDER =================

String getLanguageFolder() {

  return currentLanguage;
}

// ================= PLAY LANGUAGE AUDIO =================

void playTrack(const char* path) {

  if (audioFile) {
    audioFile.close();
  }

  isPlaying = false;

  a2dp.set_data_callback(nullptr);

  delay(100);

  String fullPath =
    "/" + getLanguageFolder() + String(path);

  audioFile =
    SD.open(fullPath.c_str(), FILE_READ);

  if (!audioFile) {

    Serial.print("File Missing: ");
    Serial.println(fullPath);

    return;
  }

  // Skip WAV header
  audioFile.seek(44);

  isPlaying = true;

  delay(50);

  a2dp.set_data_callback(getData);

  Serial.print("Playing: ");
  Serial.println(fullPath);
}

// ================= PLAY ROOT AUDIO =================

void playRootTrack(const char* path) {

  if (audioFile) {
    audioFile.close();
  }

  isPlaying = false;

  a2dp.set_data_callback(nullptr);

  delay(100);

  audioFile =
    SD.open(path, FILE_READ);

  if (!audioFile) {

    Serial.print("Root File Missing: ");
    Serial.println(path);

    return;
  }

  // Skip WAV header
  audioFile.seek(44);

  isPlaying = true;

  delay(50);

  a2dp.set_data_callback(getData);

  Serial.print("Playing Root: ");
  Serial.println(path);
}

// ================= QUESTION PLAYER =================
void playQuestion() {

  if (currentQuestion >= 7) {

    playTrack("/final_score.wav");

    delay(3000);

    String scoreFile =
      "/n" + String(score) + ".wav";

    playTrack(scoreFile.c_str());

    currentQuestion = 0;

    score = 0;

    wrongStreak = 0;

    waitingForAnswer = false;

    currentMode = "LEARN";

    delay(1000);

    playRootTrack("/rfid_mode.wav");

    return;
  }

  if (audioFile) {
    audioFile.close();
  }

  isPlaying = false;
  a2dp.set_data_callback(nullptr);

  delay(100);

  String folder;

  if (currentLanguage == "HI")
    folder = "/HI";
  else
    folder = "/EN";

  String fileName;

  if (currentLanguage == "HI")
    fileName =
      activeQuestions[currentQuestion].hindiFile;
  else
    fileName =
      activeQuestions[currentQuestion].englishFile;

  String fullPath =
    folder + fileName;

  audioFile =
    SD.open(fullPath.c_str(), FILE_READ);

  if (!audioFile) {

    Serial.print("Question Missing: ");
    Serial.println(fullPath);

    return;
  }

  // Skip WAV header
  audioFile.seek(44);

  correctAnswerUID =
    activeQuestions[currentQuestion].answerUID;

  waitingForAnswer = true;

  isPlaying = true;

  delay(50);
  a2dp.set_data_callback(getData);

  Serial.print("Question Playing: ");
  Serial.println(fullPath);
}

// ================= SETUP =================

void setup() {

  Serial.begin(115200);

  pinMode(LANG_SWITCH, INPUT_PULLDOWN);

  pinMode(MODE_SWITCH, INPUT_PULLDOWN);
  delay(500);

  lastModeSwitchState = digitalRead(MODE_SWITCH);

  lastSwitchState = digitalRead(LANG_SWITCH);

  pinMode(SR_DATA, OUTPUT);
  pinMode(SR_CLOCK, OUTPUT);
  pinMode(SR_LATCH, OUTPUT);

  setLeds(-1);

  SPI.begin(18, 19, 23, 5);

  mfrc.PCD_Init();

  sdSPI.begin(
    SD_SCK,
    SD_MISO,
    SD_MOSI,
    SD_CS);

  if (!SD.begin(SD_CS, sdSPI, 4000000)) {

    Serial.println("SD Error");
  } else {

    Serial.println("SD OK");
  }

  a2dp.start("KT-125");

  delay(2000);

  playRootTrack("/rfid_mode.wav");

  Serial.println("System Ready.");
}

// ================= LOOP =================
void loop() {

  // ================= LANGUAGE / DIFFICULTY SWITCH =================

  currentSwitchState = digitalRead(LANG_SWITCH);

  if (currentSwitchState == HIGH && lastSwitchState == HIGH) {

    // ===== LEARNING MODE =====

    if (currentMode == "LEARN") {

      if (currentLanguage == "HI")
        currentLanguage = "EN";

      else if (currentLanguage == "EN")
        currentLanguage = "GU";

      else
        currentLanguage = "HI";

      Serial.print("Language: ");
      Serial.println(currentLanguage);
    }

    // ===== QUIZ LEVEL SELECT =====

    else if (currentMode == "QUIZ_SELECT") {

      if (currentDifficulty == "EASY") {

        currentDifficulty = "MEDIUM";

        activeQuestions = mediumQuestions;

        playRootTrack("/medium.wav");
      }

      else if (currentDifficulty == "MEDIUM") {

        currentDifficulty = "HARD";

        activeQuestions = hardQuestions;

        playRootTrack("/hard.wav");
      }

      else {

        currentDifficulty = "EASY";

        activeQuestions = easyQuestions;

        playRootTrack("/easy.wav");
      }

      Serial.print("Difficulty: ");
      Serial.println(currentDifficulty);
    }

    delay(300);
  }

  lastSwitchState = currentSwitchState;

  // ================= MODE SWITCH =================

  currentModeSwitchState =
    digitalRead(MODE_SWITCH);

  if (currentModeSwitchState == HIGH && lastModeSwitchState == LOW) {

    // ===== LEARN -> QUIZ SELECT =====

    if (currentMode == "LEARN") {

      currentMode = "QUIZ_SELECT";

      playRootTrack("/select_level.wav");
    }

    // ===== QUIZ SELECT -> START QUIZ =====

    else if (currentMode == "QUIZ_SELECT") {

      currentMode = "QUIZ";

      score = 0;

      wrongStreak = 0;

      currentQuestion = 0;

      Serial.print("Starting Quiz: ");
      Serial.println(currentDifficulty);

      delay(500);

      quizStartTime = millis();

      playQuestion();
    }

    // ===== QUIZ -> LEARN =====

    else {

      currentMode = "LEARN";

      waitingForAnswer = false;

      playRootTrack("/rfid_mode.wav");
    }

    delay(300);
  }

  lastModeSwitchState =
    currentModeSwitchState;

  // ================= AUDIO CHECK =================

  if (isPlaying) {

    if (!audioFile || !audioFile.available()) {

      isPlaying = false;

      setLeds(-1);

      if (audioFile) {
        audioFile.close();
      }
    }
  }
  // ================= QUIZ TIMEOUT =================

  if (currentMode == "QUIZ") {

    if (millis() - quizStartTime > 30000) {

      Serial.println("Quiz Timeout");

      currentMode = "LEARN";

      waitingForAnswer = false;

      currentQuestion = 0;

      score = 0;

      wrongStreak = 0;

      setLeds(-1);

      playRootTrack("/rfid_mode.wav");
    }
  }

  // ================= RFID CHECK =================

  if (!mfrc.PICC_IsNewCardPresent() || !mfrc.PICC_ReadCardSerial()) {

    return;
  }

  String uid =
    getUidString(mfrc.uid);

  unsigned long now = millis();

  if (uid == lastCardUID && (now - lastCardTime < 2000)) {

    mfrc.PICC_HaltA();

    return;
  }

  lastCardUID = uid;

  lastCardTime = now;

  Serial.print("*** CARD: ");
  Serial.println(uid);

  quizStartTime = millis();

  // ================= QUIZ MODE =================

  if (currentMode == "QUIZ" && waitingForAnswer) {

    if (uid.equalsIgnoreCase(correctAnswerUID)) {

      Serial.println("CORRECT");

      score++;

      wrongStreak = 0;

      if (currentLanguage == "HI")
        playTrack("/correct.wav");
      else
        playTrack("/correct1.wav");
    } else {

      Serial.println("WRONG");

      wrongStreak++;

      if (currentLanguage == "HI")
        playTrack("/wrong.wav");
      else
        playTrack("/wrong1.wav");

      delay(1500);

      playTrack("/tryagain.wav");

      if (wrongStreak >= 3) {

        delay(2000);

        playTrack("/final_score.wav");

        delay(3000);

        String scoreFile =
          "/n" + String(score) + ".wav";

        playTrack(scoreFile.c_str());

        currentMode = "LEARN";

        waitingForAnswer = false;

        score = 0;

        wrongStreak = 0;

        currentQuestion = 0;
        delay(1000);

        playRootTrack("/rfid_mode.wav");

        return;
      }
    }

    waitingForAnswer = false;

    currentQuestion++;

    delay(2000);

    playQuestion();

    return;
  }

  // ================= LEARNING MODE =================

  if (currentMode == "LEARN") {

    int foundIndex = -1;

    int listSize =
      sizeof(cardList) / sizeof(cardList[0]);

    for (int i = 0; i < listSize; i++) {

      if (uid.equalsIgnoreCase(
            cardList[i].uid)) {

        foundIndex = i;

        break;
      }
    }

    if (foundIndex != -1) {

      setLeds(cardList[foundIndex].led);

      playTrack(cardList[foundIndex].audio);
    } else {

      Serial.println("Unknown Card");

      setLeds(-1);
    }
  }

  mfrc.PICC_HaltA();

  mfrc.PCD_StopCrypto1();
}