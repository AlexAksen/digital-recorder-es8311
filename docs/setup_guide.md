# Руководство по настройке и сборке

## 📦 Что понадобится

### Оборудование:
- [x] ESP32 CYD (Cheap Yellow Display)
- [x] GAQQEE ES8311 + NS4150B модуль
- [x] Микрофон (электретный или MEMS)
- [x] Динамик 4-8 Ом, мощность до 3W
- [x] microSD карта (класс 10 рекомендуется)
- [x] USB кабель для программирования
- [x] Провода для подключения (Dupont jumpers)

### Программное обеспечение:
- [ ] VS Code с PlatformIO ИЛИ Arduino IDE
- [ ] Драйверы CH340/CP2102 (для USB-UART конвертера)

## 🔧 Пошаговая сборка

### Шаг 1: Подготовка ESP32 CYD

1. Проверьте целостность платы
2. Убедитесь, что дисплей работает (можно загрузить тестовый скетч)
3. Вставьте microSD карту в слот

### Шаг 2: Подключение аудио модуля

1. **Подключите питание:**
   - VCC модуля GAQQEE → 3.3V на CYD
   - GND модуля GAQQEE → GND на CYD

2. **Подключите I2C:**
   - SDA → GPIO 21
   - SCL → GPIO 22

3. **Подключите I2S:**
   - MCLK → GPIO 0
   - BCLK → GPIO 26
   - LRCK → GPIO 25
   - DIN → GPIO 32
   - DOUT → GPIO 33

4. **Подключите микрофон** к разъему MIC на модуле ES8311

5. **Подключите динамик** к выходам SPK+ и SPK- на модуле NS4150B

### Шаг 3: Проверка подключений

Перед подачей питания проверьте:
- ✅ Нет ли коротких замыканий мультиметром
- ✅ Правильность полярности питания
- ✅ Надежность всех соединений

## 💻 Настройка программного обеспечения

### Вариант PlatformIO (рекомендуется)

#### 1. Установка VS Code и PlatformIO

```bash
# Скачайте VS Code с https://code.visualstudio.com/
# Установите расширение PlatformIO IDE из Marketplace

#### 2. Клонирование репозитория

```bash
git clone https://github.com/ВАШ_НИК/digital-recorder-es8311.git
cd digital-recorder-es8311

#### 3. Открытие проекта
  .Откройте папку проекта в VS Code
  .PlatformIO автоматически распознает проект

#### 4. Настройка библиотек
PlatformIO автоматически установит необходимые библиотеки при первой компиляции:
  TFT_eSPI
  XPT2046_Touchscreen
  SD

#### 5. Компиляция и загрузка
Нажмите кнопку "Upload" внизу экрана
Или используйте комбинацию клавиш Ctrl+Alt+U

⚙️ Конфигурация TFT_eSPI
Для правильной работы дисплея создайте файл User_Setup.h:

```cpp
#define ILI9341_DRIVER

#define TFT_MISO 19
#define TFT_MOSI 23
#define TFT_SCLK 18
#define TFT_CS   15
#define TFT_DC    2
#define TFT_RST   4
#define TFT_BL   21

#define TOUCH_CS 33
#define TOUCH_IRQ 36

#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_FONT6
#define LOAD_FONT7
#define LOAD_FONT8
#define LOAD_GFXFF

#define SMOOTH_FONT

#define SPI_FREQUENCY  40000000
#define SPI_READ_FREQUENCY  16000000
#define SPI_TOUCH_FREQUENCY  2500000

🧪 Тестирование
Тест 1: Проверка дисплея
Загрузите простой тестовый скетч для проверки дисплея:

```cpp
#include <TFT_eSPI.h>
TFT_eSPI tft = TFT_eSPI();

void setup() {
    tft.init();
    tft.fillScreen(TFT_BLUE);
    tft.setTextColor(TFT_WHITE);
    tft.setTextSize(2);
    tft.setCursor(50, 100);
    tft.println("TEST OK!");
}

void loop() {}

Тест 2: Проверка тачскрина
Проверьте реакцию на нажатия:

```cpp
#include <XPT2046_Touchscreen.h>
XPT2046_Touchscreen ts(33, 36);

void setup() {
    Serial.begin(115200);
    ts.begin();
}

void loop() {
    if (ts.touched()) {
        TS_Point p = ts.getPoint();
        Serial.print("X: ");
        Serial.print(p.x);
        Serial.print(" Y: ");
        Serial.println(p.y);
    }
}

Тест 3: Проверка SD-карты

```cpp
#include <SD.h>

void setup() {
    Serial.begin(115200);
    if (SD.begin()) {
        Serial.println("SD Card OK!");
    } else {
        Serial.println("SD Card Error!");
    }
}

void loop() {}

Тест 4: Проверка I2C (ES8311)

```cpp
#include <Wire.h>

void setup() {
    Serial.begin(115200);
    Wire.begin(21, 22);
    
    Wire.beginTransmission(0x18);
    byte error = Wire.endTransmission();
    
    if (error == 0) {
        Serial.println("ES8311 found!");
    } else {
        Serial.println("ES8311 not found!");
    }
}

void loop() {}

🐛 Решение проблем
Проблема: Дисплей не работает
Решение:
  Проверьте подключение пинов дисплея
  Убедитесь, что библиотека TFT_eSPI настроена правильно
  Проверьте наличие подсветки (пин BL)

Проблема: Тачскрин не реагирует
Решение:
  Проверьте подключение TOUCH_CS и TOUCH_IRQ
  Убедитесь, что используется правильная библиотека XPT2046

Проблема: SD-карта не определяется
Решение:
  Попробуйте другую SD-карту (формат FAT32)
  Проверьте контакты слота
  Убедитесь, что карта отформатирована правильно

Проблема: Нет звука при воспроизведении
Решение:
  Проверьте подключение динамика
  Убедитесь, что ES8311 инициализирован корректно
  Проверьте I2C соединение с ES8311

Проблема: Не работает запись
Решение:
  Проверьте подключение микрофона
  Убедитесь, что MCLK сигнал присутствует
  Проверьте настройки I2S в коде
  
📊 Калибровка тачскрина
Если тачскрин работает неточно, выполните калибровку:
Загрузите пример калибровки из библиотеки XPT2046_Touchscreen
Следуйте инструкциям на экране
Запишите полученные значения
Обновите код с новыми параметрами

🎉 Готово!
После успешной сборки и тестирования ваш цифровой диктофон готов к использованию!
