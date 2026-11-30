// Host stub of the tiny Arduino surface wmbus_sx1262.cpp uses.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <math.h>
#include <time.h>

#define IRAM_ATTR
class __FlashStringHelper;
#define F(x) (reinterpret_cast<const __FlashStringHelper *>(x))

struct HostSerial {
  void print(const char *s) { fputs(s, stdout); }
  void print(const __FlashStringHelper *s) { print((const char *)s); }
  void println(const char *s = "") { puts(s); }
  void println(const __FlashStringHelper *s) { println((const char *)s); }
  int printf(const char *fmt, ...) __attribute__((format(printf, 2, 3))) {
    va_list ap;
    va_start(ap, fmt);
    int n = vprintf(fmt, ap);
    va_end(ap);
    return n;
  }
};
inline HostSerial Serial;

inline unsigned long millis() { return (unsigned long)(clock() * 1000 / CLOCKS_PER_SEC); }
inline void yield() {}
inline void delay(unsigned long) {}

// --- extra surface for the SX1276 build ---
#define INPUT 0x01
#define RISING 0x01
inline int stubPinMode[64];
inline void (*stubPinIsr[64])() = {};
inline int stubPinIsrMode[64];
inline void pinMode(int pin, int mode) { stubPinMode[pin] = mode; }
inline int digitalPinToInterrupt(int pin) { return pin; }
inline void attachInterrupt(int pin, void (*f)(), int mode) { stubPinIsr[pin] = f; stubPinIsrMode[pin] = mode; }
inline void detachInterrupt(int pin) { stubPinIsr[pin] = nullptr; }

// FreeRTOS
typedef void *TaskHandle_t;
typedef int BaseType_t;
#define pdFALSE 0
#define pdTRUE 1
#define portMAX_DELAY 0xFFFFFFFFu
#define configMAX_PRIORITIES 25
#define ARDUINO_RUNNING_CORE 1
#define portYIELD_FROM_ISR() do {} while (0)
inline int stubTaskCreated = 0, stubTaskPrio = 0, stubNotifies = 0;
inline void (*stubTaskFn)(void *) = nullptr;
inline BaseType_t xTaskCreatePinnedToCore(void (*fn)(void *), const char *, uint32_t, void *, int prio,
                                          TaskHandle_t *h, int) {
  stubTaskCreated++; stubTaskPrio = prio; stubTaskFn = fn; *h = (TaskHandle_t)&stubTaskCreated; return pdTRUE;
}
inline void vTaskNotifyGiveFromISR(TaskHandle_t, BaseType_t *w) { stubNotifies++; *w = pdTRUE; }
inline uint32_t ulTaskNotifyTake(BaseType_t, uint32_t) { return 1; }
