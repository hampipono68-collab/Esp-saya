#include "monitor.h"
void userSetup() {
  Serial.begin(115200);
}

void userLoop() {
  Serial.println("yo wtf");
  delay(1000);
}
