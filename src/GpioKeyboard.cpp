#include "GpioKeyboard.h"

GpioKeyboard::GpioKeyboard() {}

GpioKeyboard::~GpioKeyboard() { 
  end(); 
}

bool GpioKeyboard::begin(const uint8_t* gpioPins, uint8_t count, KeyboardCallback callback, int msKeyRepeat) {
  if (isActive) return true; 
  if (btnQueue || !gpioPins || count == 0 || 
    count > MAX_KEYBOARD_BUTTONS || !callback) return false;

  btnCount = count; kbCallback = callback; keyRepeatPeriod = msKeyRepeat;
  for (uint8_t i = 0; i < btnCount; i++) Buttons[i] = gpioPins[i];

  btnQueue = xQueueCreate(16, sizeof(uint8_t));
  if (btnQueue == nullptr) return false;

  TaskHandle_t handle;
  BaseType_t taskCreated = xTaskCreatePinnedToCore(KeyboardTask, "KeyboardTask",
    4096, this, 1, &handle, APP_CPU_NUM);
  isActive = (taskCreated == pdTRUE && handle != nullptr);
  if (!isActive) { vQueueDelete(btnQueue); btnQueue = nullptr; return false; }

  hBtnTask = handle;
  for (uint8_t i = 0; i < btnCount; i++) {
    pinMode(Buttons[i], INPUT_PULLUP);
    attachInterruptArg(Buttons[i], ButtonISR, (void*)(uintptr_t)i, FALLING); }

  return true;
}

void GpioKeyboard::end() {
  if (!isActive) return;

  for (uint8_t i = 0; i < btnCount; i++) detachInterrupt(Buttons[i]); 
  btnCount = 0;

  if (hBtnTask != nullptr) {
    uint8_t shdCmd = 0xFF; xQueueSend(btnQueue, &shdCmd, pdMS_TO_TICKS(2000));   // signal task to end gracefully
    for (int i = 0; i < 200 && hBtnTask != nullptr; i++) delay(10);              // give it 2s to terminate
    if (hBtnTask != nullptr) { vTaskDelete(hBtnTask); hBtnTask = nullptr; }      // kill it if it refuse
  }

  vQueueDelete(btnQueue); btnQueue = nullptr;
  isActive = false;
}

// --- worker thread code ---
void GpioKeyboard::KeyboardLoop() {  
  uint8_t buttonIdx; int btnState; size_t repCount;
  uint32_t lastTrigger = millis(), nowTrigger;
  while (true) {
    if (xQueueReceive(btnQueue, &buttonIdx, portMAX_DELAY) != pdPASS) continue;
    if (buttonIdx == 0xFF) break; if (buttonIdx >= btnCount) continue;

    uint8_t button = Buttons[buttonIdx];
    nowTrigger = millis();
    if (nowTrigger - lastTrigger < 500) continue; 
    lastTrigger = nowTrigger; repCount = 0; 
        
    delay(50); btnState = digitalRead(button); 
    while (btnState == LOW) {
      if (repCount == 0) kbCallback(button, keyPress, repCount); 
      repCount++; uint32_t startTime = millis();
      do { delay(10); btnState = digitalRead(button); } 
        while (millis()-startTime < keyRepeatPeriod && btnState == LOW);
      if (btnState == LOW) kbCallback(button, keyLPress, repCount);
    }
    if (repCount == 1) kbCallback(button, keySPress, repCount);
    if (repCount > 0) kbCallback(button, keyRelease, repCount);
  }
}

//----- Static Task -----------------------------

void GpioKeyboard::KeyboardTask(void* pvParameters) {
  GpioKeyboard* self = static_cast<GpioKeyboard*>(pvParameters); 
  self->KeyboardLoop();
  self->hBtnTask = nullptr;
  vTaskDelete(NULL); 
}

//----- Static ISR RAM ---------------------------

QueueHandle_t DRAM_ATTR GpioKeyboard::btnQueue = nullptr;
uint8_t DRAM_ATTR GpioKeyboard::Buttons[MAX_KEYBOARD_BUTTONS];

void ARDUINO_ISR_ATTR GpioKeyboard::ButtonISR(void* arg) {
  uint8_t idx = (uint8_t)(uintptr_t)arg;
  xQueueSendFromISR(btnQueue, &idx, nullptr);
}