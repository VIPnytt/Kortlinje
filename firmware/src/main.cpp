
#include "services/DeviceService.h"

#include <Arduino.h>
#include <RP2040Support.h>

bool core1_separate_stack = true;

DeviceService device{};

void setup() { device.begin0(); }

void setup1() { device.begin1(); }

void loop() { device.handle0(); }

void loop1() { device.handle1(); }
