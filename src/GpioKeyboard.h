#pragma once
#include <Arduino.h>

#ifndef MAX_KEYBOARD_BUTTONS
  #define MAX_KEYBOARD_BUTTONS 16
#endif

enum KbEvent {keyPress, keySPress, keyLPress, keyRelease};
using KeyboardCallback = void (*)(uint8_t gpio, KbEvent event, size_t repCount);

class GpioKeyboard {
  public:

    explicit GpioKeyboard();
    ~GpioKeyboard();

    bool begin(const uint8_t* gpioPins, uint8_t count, KeyboardCallback callback, int msKeyRepeat = 750);
    void end();

  private:

    bool isActive = false;
    uint8_t btnCount = 0;
    uint32_t keyRepeatPeriod = 750;
    KeyboardCallback kbCallback = nullptr;
    volatile TaskHandle_t hBtnTask = nullptr;

    void KeyboardLoop();
    static void KeyboardTask(void* pvParameters);

    // --- ISR RAM members ---
    static QueueHandle_t btnQueue;
    static uint8_t Buttons[MAX_KEYBOARD_BUTTONS];
    static void ButtonISR(void* arg);
};
