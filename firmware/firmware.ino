#include "monitor.h"
#define LED 2

void userSetup() {
  pinMode(LED, OUTPUT);
}

void userLoop() {
  for (int i = 0; i < 256; i += 5) {
    analogWrite(LED, i);
    delay(20);
  }
}
