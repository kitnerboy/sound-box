#include "Arduino.h"
#include "Audio.h"
#include "SD.h"
#include "FS.h"
#include <vector>

// // Ваши пины I2S
// #define I2S_LRC       7
// #define I2S_BCLK      5
// #define I2S_DOUT      6

// // Пины SD-карты
// #define SD_CS         10

// --- Секция для обычной ESP32 (WROOM-32) ---

// Пины I2S для MAX98357A
#define I2S_BCLK      26
#define I2S_LRC       25
#define I2S_DOUT      22

// Пины SD-карты (шина VSPI)
#define SD_CS         5
#define SD_SCK        18
#define SD_MOSI       23
#define SD_MISO       19

// Пин для управления питанием усилителя (опционально)
// Если ваш резистор 1к подключен к GPIO, а не к 3.3V/5V напрямую
#define AMP_SD_PIN    -1 // Поставьте номер пина, если хотите управлять сном программно

#define VOLUME_ON_START 12

Audio audio;
std::vector<String> playlist;

// Функция для поиска всех MP3 файлов в корне
void scanSDCard() {
    File root = SD.open("/");
    if (!root) return;
    
    File file = root.openNextFile();
    while (file) {
        String fileName = file.name();
        if (fileName.endsWith(".mp3")) {
            playlist.push_back("/" + fileName);
        }
        file = root.openNextFile();
    }
}

void setup() {
    Serial.begin(115200);

    // 1. Инициализация SD (критично для скорости)
    if (!SD.begin(SD_CS)) {
        Serial.println("SD Error!");
        return;
    }

    // 2. Настройка I2S
    audio.setPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
    audio.setVolume(VOLUME_ON_START); // от 0 до 21

    // 3. Быстрый поиск и запуск случайного трека
    scanSDCard();
    if (!playlist.empty()) {
        int randomIndex = random(0, playlist.size());
        Serial.printf("Playing: %s\n", playlist[randomIndex].c_str());
        audio.connecttoFS(SD, playlist[randomIndex].c_str());
    } else {
        Serial.println("No MP3 files found!");
    }
}

void loop() {
    audio.loop();

    // Когда трек закончится, можно добавить логику ухода в сон
    if(!audio.isRunning()){
        Serial.println("Playback finished. Going to sleep...");
        delay(100);
        // esp_deep_sleep_start(); // Раскомментируйте позже
    }
}