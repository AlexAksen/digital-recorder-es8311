/*
 * Digital Recorder with ESP32 CYD and ES8311
 * 
 * Hardware:
 * - ESP32 CYD (Cheap Yellow Display)
 * - GAQQEE ES8311 + NS4150B module
 * 
 * Features:
 * - Record audio to SD card in WAV format
 * - Playback recordings
 * - Touch screen interface
 */

#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <SD.h>
#include <Wire.h>
#include <driver/i2s.h>
#include <FS.h>

// Touch screen pins
#define TOUCH_CS 33
#define TOUCH_IRQ 36

TFT_eSPI tft = TFT_eSPI();
XPT2046_Touchscreen ts(TOUCH_CS, TOUCH_IRQ);

// Audio constants
#define SAMPLE_RATE 16000
#define BITS_PER_SAMPLE 16
#define BUFFER_SIZE 512
#define I2S_NUM I2S_NUM_0

// Recorder states
enum State {
    IDLE,
    RECORDING,
    PLAYING
};

State currentState = IDLE;
File audioFile;
uint16_t *audioBuffer;
bool isRecording = false;
bool isPlaying = false;

// Button structure
struct Button {
    int x, y, w, h;
    String label;
    bool active;
};

Button recordBtn = {20, 100, 100, 50, "REC", false};
Button stopBtn = {140, 100, 100, 50, "STOP", false};
Button playBtn = {20, 170, 100, 50, "PLAY", false};

// ES8311 I2C functions
void initES8311() {
    Wire.begin(21, 22); // SDA, SCL
    
    // Reset ES8311
    writeES8311Reg(0x00, 0x80); // RESET
    delay(10);
    writeES8311Reg(0x00, 0x00); // Normal operation
    
    // Power configuration
    writeES8311Reg(0x01, 0x50); // Power up ADC, DAC
    
    // ADC configuration (recording)
    writeES8311Reg(0x0A, 0x00); // ADC input: LIN1/RIN1
    writeES8311Reg(0x0B, 0x02); // ADC volume: 0dB
    
    // DAC configuration (playback)
    writeES8311Reg(0x0C, 0x02); // DAC volume: 0dB
    
    // I2S interface configuration
    writeES8311Reg(0x10, 0x02); // I2S format, 16-bit
    writeES8311Reg(0x11, 0x00); // Sample rate: 16kHz
    
    // Enable all
    writeES8311Reg(0x01, 0x5F); // Power up all
}

void writeES8311Reg(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(0x18); // ES8311 I2C address
    Wire.write(reg);
    Wire.write(value);
    Wire.endTransmission();
    delay(1);
}

// I2S initialization
void initI2S() {
    i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_RX),
        .sample_rate = SAMPLE_RATE,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = I2S_COMM_FORMAT_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 8,
        .dma_buf_len = BUFFER_SIZE
    };
    
    i2s_pin_config_t pin_config = {
        .mck_io_num = 0,      // MCLK
        .bck_io_num = 26,     // BCLK
        .ws_io_num = 25,      // LRCK
        .data_out_num = 32,   // DIN
        .data_in_num = 33     // DOUT
    };
    
    i2s_driver_install(I2S_NUM, &i2s_config, 0, NULL);
    i2s_set_pin(I2S_NUM, &pin_config);
}

// Write WAV header
void writeWAVHeader(File &file, uint32_t dataSize) {
    file.write("RIFF", 4);
    uint32_t fileSize = dataSize + 36;
    file.write((uint8_t*)&fileSize, 4);
    file.write("WAVE", 4);
    file.write("fmt ", 4);
    uint32_t fmtChunkSize = 16;
    file.write((uint8_t*)&fmtChunkSize, 4);
    uint16_t audioFormat = 1; // PCM
    file.write((uint8_t*)&audioFormat, 2);
    uint16_t numChannels = 1; // Mono
    file.write((uint8_t*)&numChannels, 2);
    uint32_t sampleRate = SAMPLE_RATE;
    file.write((uint8_t*)&sampleRate, 4);
    uint32_t byteRate = SAMPLE_RATE * 2; // 16-bit mono
    file.write((uint8_t*)&byteRate, 4);
    uint16_t blockAlign = 2;
    file.write((uint8_t*)&blockAlign, 2);
    uint16_t bitsPerSample = 16;
    file.write((uint8_t*)&bitsPerSample, 2);
    file.write("data", 4);
    file.write((uint8_t*)&dataSize, 4);
}

void setup() {
    Serial.begin(115200);
    
    // Initialize display
    tft.init();
    tft.setRotation(1);
    tft.fillScreen(TFT_BLACK);
    
    // Initialize touchscreen
    ts.begin();
    ts.setRotation(1);
    
    // Initialize SD card
    if (!SD.begin()) {
        tft.setTextColor(TFT_RED);
        tft.setCursor(20, 20);
        tft.println("SD Error!");
        while(1);
    }
    
    // Initialize audio
    initES8311();
    initI2S();
    
    // Allocate buffer
    audioBuffer = (uint16_t*)malloc(BUFFER_SIZE * sizeof(uint16_t));
    
    // Draw interface
    drawInterface();
    
    Serial.println("Digital Recorder Ready!");
}

void drawInterface() {
    tft.fillScreen(TFT_BLACK);
    
    // Title
    tft.setTextColor(TFT_YELLOW);
    tft.setTextSize(2);
    tft.setCursor(50, 20);
    tft.println("DIC TOFON");
    
    // Buttons
    drawButton(recordBtn, TFT_RED);
    drawButton(stopBtn, TFT_BLUE);
    drawButton(playBtn, TFT_GREEN);
    
    // Status
    updateStatus("Ready");
}

void drawButton(Button &btn, uint16_t color) {
    tft.fillRoundRect(btn.x, btn.y, btn.w, btn.h, 10, color);
    tft.setTextColor(TFT_WHITE);
    tft.setTextSize(2);
    int textX = btn.x + (btn.w - btn.label.length() * 12) / 2;
    int textY = btn.y + (btn.h - 16) / 2;
    tft.setCursor(textX, textY);
    tft.print(btn.label);
}

void updateStatus(String status) {
    tft.fillRect(0, 240, 240, 30, TFT_BLACK);
    tft.setTextColor(TFT_CYAN);
    tft.setTextSize(2);
    tft.setCursor(20, 245);
    tft.print(status);
}

void loop() {
    // Check touchscreen
    if (ts.touched()) {
        TS_Point p = ts.getPoint();
        
        // Check button presses
        if (isInside(p, recordBtn) && !isRecording && !isPlaying) {
            startRecording();
        } else if (isInside(p, stopBtn)) {
            stopCurrent();
        } else if (isInside(p, playBtn) && !isRecording && !isPlaying) {
            startPlayback();
        }
        
        delay(100); // Debounce
    }
}

bool isInside(TS_Point &p, Button &btn) {
    return (p.x >= btn.x && p.x <= btn.x + btn.w &&
            p.y >= btn.y && p.y <= btn.y + btn.h);
}

void startRecording() {
    isRecording = true;
    currentState = RECORDING;
    updateStatus("Recording...");
    
    // Create file
    String filename = "/rec_" + String(millis()) + ".wav";
    audioFile = SD.open(filename, FILE_WRITE);
    
    if (!audioFile) {
        updateStatus("SD Error!");
        isRecording = false;
        return;
    }
    
    // Write temporary header (will be updated later)
    writeWAVHeader(audioFile, 0);
    
    uint32_t dataSize = 0;
    
    while (isRecording) {
        size_t bytesRead;
        i2s_read(I2S_NUM, audioBuffer, BUFFER_SIZE * sizeof(uint16_t), 
                 &bytesRead, pdMS_TO_TICKS(10));
        
        if (bytesRead > 0) {
            audioFile.write((uint8_t*)audioBuffer, bytesRead);
            dataSize += bytesRead;
        }
        
        // Check touchscreen for stop
        if (ts.touched()) {
            TS_Point p = ts.getPoint();
            if (isInside(p, stopBtn)) {
                break;
            }
        }
    }
    
    // Update header with real data size
    audioFile.seek(0);
    writeWAVHeader(audioFile, dataSize);
    audioFile.close();
    
    isRecording = false;
    currentState = IDLE;
    updateStatus("Saved: " + filename);
    delay(2000);
    drawInterface();
}

void startPlayback() {
    // Find last recorded file
    File root = SD.open("/");
    String lastFile = "";
    
    while (true) {
        File entry = root.openNextFile();
        if (!entry) break;
        
        String name = entry.name();
        if (name.startsWith("/rec_") && name.endsWith(".wav")) {
            lastFile = name;
        }
        entry.close();
    }
    root.close();
    
    if (lastFile == "") {
        updateStatus("No recordings!");
        return;
    }
    
    isPlaying = true;
    currentState = PLAYING;
    updateStatus("Playing...");
    
    audioFile = SD.open(lastFile, FILE_READ);
    if (!audioFile) {
        updateStatus("File error!");
        isPlaying = false;
        return;
    }
    
    // Skip WAV header (44 bytes)
    audioFile.seek(44);
    
    while (isPlaying && audioFile.available()) {
        size_t bytesRead = audioFile.readBytes((char*)audioBuffer, 
                                               BUFFER_SIZE * sizeof(uint16_t));
        
        if (bytesRead > 0) {
            size_t bytesWritten;
            i2s_write(I2S_NUM, audioBuffer, bytesRead, &bytesWritten, 
                     pdMS_TO_TICKS(10));
        }
        
        // Check touchscreen for stop
        if (ts.touched()) {
            TS_Point p = ts.getPoint();
            if (isInside(p, stopBtn)) {
                break;
            }
        }
    }
    
    audioFile.close();
    isPlaying = false;
    currentState = IDLE;
    updateStatus("Playback done");
    delay(2000);
    drawInterface();
}

void stopCurrent() {
    if (isRecording) {
        isRecording = false;
    }
    if (isPlaying) {
        isPlaying = false;
    }
}
