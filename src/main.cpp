#include "Arduino.h"
#include "Audio.h"
#include "SD.h"
#include "FS.h"
#include <vector>
#include "driver/rtc_io.h" // Нужно для управления пинами в режиме сна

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

// Пин кнопки пробуждения
#define WAKEUP_PIN    GPIO_NUM_33

// Пин для управления питанием усилителя (опционально)
// Если ваш резистор 1к подключен к GPIO, а не к 3.3V/5V напрямую
#define AMP_SD_PIN    -1 // Поставьте номер пина, если хотите управлять сном программно

#define VOLUME_ON_START 21

Audio audio;
std::vector<String> playlist;

bool lastBtnState = LOW;
unsigned long lastDebounceTime = 0;
unsigned long debounceDelay = 50; // 50 мс для защиты от дребезга

void playNextRandom();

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

    pinMode(WAKEUP_PIN, INPUT_PULLDOWN); // Важно для Light Sleep

    if (!SD.begin(SD_CS)) {
        Serial.println("SD Error!");
        return;
    }

    audio.setPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
    audio.setVolume(VOLUME_ON_START);
    audio.setTone(6, 6, 6);

    scanSDCard();
    
    // Запускаем первый трек при подаче питания
    // playNextRandom();
}

void loop() {
    audio.loop();

    // 1. Обработка кнопки во время воспроизведения (переключение трека)
    if (digitalRead(WAKEUP_PIN) == HIGH) {
        delay(50); // Простейший антидребезг
        if (digitalRead(WAKEUP_PIN) == HIGH) {
            Serial.println("Button pressed: switching track...");
            playNextRandom();
            // Ждем отпускания кнопки
            while(digitalRead(WAKEUP_PIN) == HIGH) { delay(10); }
        }
    }

    // 2. Если музыка закончилась — уходим в Light Sleep
    if (!audio.isRunning()) {
        Serial.println("Audio finished. Entering Light Sleep...");

        // Настраиваем пробуждение по HIGH уровню на пине кнопки
        // В Light Sleep мы используем обычную функцию gpio_wakeup
        esp_sleep_enable_gpio_wakeup();
        gpio_wakeup_enable((gpio_num_t)WAKEUP_PIN, GPIO_INTR_HIGH_LEVEL);

        // Засыпаем. Код замрет на этой строчке.
        esp_light_sleep_start();

        // --- ТУТ ПЛАТА ПРОСНУЛАСЬ ---

        Serial.println("Woke up from Light Sleep!");

        // Сразу запускаем новый трек без переинициализации SD
        playNextRandom();

        // Ждем отпускания кнопки после просыпания, чтобы не сработал перескок
        while(digitalRead(WAKEUP_PIN) == HIGH) { delay(10); }
    }
}

// Вынесем запуск трека в отдельную функцию для удобства
void playNextRandom() {
    if (!playlist.empty()) {
        int idx = random(0, playlist.size());
        Serial.printf("Playing: %s\n", playlist[idx].c_str());
        audio.connecttoFS(SD, playlist[idx].c_str());
    }
}