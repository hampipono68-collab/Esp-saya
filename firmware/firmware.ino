#include "monitor.h"
#define LED 2

void userSetup() {
  pinMode(LED, OUTPUT);
}

void userLoop() {
  digitalWrite(LED, !digitalRead(LED)); 
  delayMicrosecondslay(500);
}
