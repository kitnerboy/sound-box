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

#define VOLUME_ON_START 12

Audio audio;
std::vector<String> playlist;

bool lastBtnState = LOW;
unsigned long lastDebounceTime = 0;
unsigned long debounceDelay = 50; // 50 мс для защиты от дребезга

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
    delay(500); // Даем время консоли проснуться

    // Включаем подтяжку к земле для пина 33
    // Это заставит его "сидеть" на 0 вольт, пока вы не нажмете кнопку (3.3V)
    rtc_gpio_set_direction(WAKEUP_PIN, RTC_GPIO_MODE_INPUT_ONLY);
    rtc_gpio_pulldown_en(WAKEUP_PIN);
    rtc_gpio_pullup_dis(WAKEUP_PIN);

    // Настройка пробуждения на будущее: HIGH уровень на пине 33
    esp_sleep_enable_ext0_wakeup(WAKEUP_PIN, 1); 

    // 1. Проверяем причину просыпания
    esp_sleep_wakeup_cause_t wakeup_reason = esp_sleep_get_wakeup_cause();
    
    // Если это первый запуск или проснулись по кнопке
    if (wakeup_reason == ESP_SLEEP_WAKEUP_EXT0 ) {
        Serial.println("Wakeup by button");

        // 2. Инициализация периферии
        if (!SD.begin(SD_CS)) {
            Serial.println("SD Error!");
            esp_deep_sleep_start();
        }

        audio.setPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
        audio.setVolume(12);

        // 3. Сканируем файлы
        scanSDCard();

        // 4. Играем случайный трек
        if (!playlist.empty()) {
            randomSeed(micros()); // Для честного рандома
            int idx = random(0, playlist.size());
            Serial.printf("Playing: %s\n", playlist[idx].c_str());
            audio.connecttoFS(SD, playlist[idx].c_str());
        } else {
            Serial.println("No files. Sleeping...");
            esp_deep_sleep_start();
        }
    } else {
        // Если проснулись непонятно от чего - сразу спать
        Serial.println("Wakeup by button or power on");
        esp_deep_sleep_start();
    }

    
}

void loop() {
    audio.loop();

    // --- Блок обработки кнопки (Переключение трека) ---
    bool reading = digitalRead(WAKEUP_PIN);

    // Если состояние изменилось (из-за шума или нажатия)
    if (reading != lastBtnState) {
        lastDebounceTime = millis();
    }

    if ((millis() - lastDebounceTime) > debounceDelay) {
        // Если состояние стабилизировалось и оно HIGH (нажато)
        if (reading == HIGH) {
            Serial.println("Button pressed during playback! Switching track...");
            
            if (!playlist.empty()) {
                int idx = random(0, playlist.size());
                Serial.printf("New random track: %s\n", playlist[idx].c_str());
                
                // Останавливаем текущий и запускаем новый
                audio.stopSong(); 
                audio.connecttoFS(SD, playlist[idx].c_str());
            }
            
            // Чтобы не переключать треки по кругу, пока палец на кнопке,
            // ждем, пока кнопку отпустят (блокирующий debounce для простоты)
            while(digitalRead(WAKEUP_PIN) == HIGH) { delay(10); }
        }
    }
    lastBtnState = reading;
    // --- Конец блока кнопки ---


    // 5. Когда музыка закончилась — идем спать
    if (!audio.isRunning()) {
        Serial.println("Audio finished. Going to deep sleep...");
        delay(100); // Даем время аудио-чипу "успокоиться"
        esp_deep_sleep_start();
    }
}