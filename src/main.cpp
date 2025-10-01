#include <Arduino.h>
#include <Wire.h>
#include <stdint.h>
#include <math.h>
#include <SparkFun_Qwiic_OLED.h>
#include "SparkFun_BMI270_Arduino_Library.h"
#include <algorithm>
#define MICRO

#if defined(TRANSPARENT)
QwiicTransparentOLED myOLED;
const char *deviceName = "Transparent OLED";
#elif defined(NARROW)
QwiicNarrowOLED myOLED;
const char *deviceName = "Narrow OLED";
#else
QwiicMicroOLED myOLED;
const char *deviceName = "Micro OLED";
#endif

BMI270 imu;
uint8_t i2cAddress = BMI2_I2C_PRIM_ADDR; // 0x68

int interruptPin = 12;
volatile bool interruptOccurred = false;

bool pressed1 = false;
bool prevPressed1 = false;
bool pressed2 = false;
bool prevPressed2 = false;
bool pressed3 = false;
bool prevPressed3 = false;
int switchPin1 = 5;
int switchPin2 = 6;
int switchPin3 = 9;
unsigned long debounceDelay = 50;
unsigned long prevTime1 = 0;
unsigned long prevTime2 = 0;
unsigned long prevTime3 = 0;
int yOffset;
int xMid;
int yMid;
char pout[50];
uint32_t stepCount = 0;
float strideLength = 2.2;


enum MachineState {
  Steps,
  Distance,
  StrideLength,
  RawData,
  Length
};

volatile MachineState currentState = Steps;

void buttonPress1() {
  unsigned long currentTime1 = millis();
  if (currentTime1 - prevTime1 > debounceDelay) {
    pressed1 = true;
    prevTime1 = currentTime1;
  }
}
void buttonPress2() {
  unsigned long currentTime2 = millis();
  if (currentTime2 - prevTime2 > debounceDelay) {
    pressed2 = true;
    prevTime2 = currentTime2;
  }
}
void buttonPress3() {
  unsigned long currentTime3 = millis();
  if (currentTime3 - prevTime3 > debounceDelay) {
    pressed3 = true;
    prevTime3 = currentTime3;
  }
}

void myInterruptHandler() {
  interruptOccurred = true;
}

void setup() {
  Wire.begin();
  
  delay(1000);
  Serial.begin(9600);
  delay(1000);
  pinMode(switchPin1, INPUT_PULLDOWN);
  pinMode(switchPin2, INPUT_PULLDOWN);
  pinMode(switchPin3, INPUT_PULLDOWN);
  attachInterrupt(digitalPinToInterrupt(switchPin1), buttonPress1, RISING);
  attachInterrupt(digitalPinToInterrupt(switchPin2), buttonPress2, RISING);
  attachInterrupt(digitalPinToInterrupt(switchPin3), buttonPress3, RISING);

  while (!myOLED.begin()) {
    Serial.println("- Device Begin Failed");
  }

  while(imu.beginI2C(i2cAddress) != BMI2_OK){
    Serial.println("Error: BMI270 not connected, check wiring and I2C address!");
  }
  imu.enableFeature(BMI2_STEP_COUNTER);
  imu.setStepCountWatermark(1);
  imu.mapInterruptToPin(BMI2_STEP_COUNTER_INT, BMI2_INT1);
  bmi2_int_pin_config intPinConfig;
  intPinConfig.pin_type = BMI2_INT1;
  intPinConfig.int_latch = BMI2_INT_NON_LATCH;
  intPinConfig.pin_cfg[0].lvl = BMI2_INT_ACTIVE_HIGH;
  intPinConfig.pin_cfg[0].od = BMI2_INT_PUSH_PULL;
  intPinConfig.pin_cfg[0].output_en = BMI2_INT_OUTPUT_ENABLE;
  intPinConfig.pin_cfg[0].input_en = BMI2_INT_INPUT_DISABLE;
  imu.setInterruptPinConfig(intPinConfig);
  
  // Setup interrupt handler
  attachInterrupt(digitalPinToInterrupt(interruptPin), myInterruptHandler, RISING);

  // Size: 48y , 64x
  yOffset = (myOLED.getHeight() - myOLED.getFont()->height) / 2;
  xMid = myOLED.getWidth() / 2;
  yMid = myOLED.getHeight() / 2;

  for (int i = 0; i < myOLED.getWidth(); i++) {
    for (int j = 0; j < myOLED.getHeight(); j++) {
      myOLED.pixel(i, j);
    }
  }
  myOLED.display();
  myOLED.erase();
}

void loop() {
  if (pressed1 & !prevPressed1){
    currentState = (MachineState)(((int)currentState + 1) % (int)Length);
  }
  prevPressed1 = pressed1;
  pressed1 = false;

  imu.getSensorData();

  if (interruptOccurred) {
    interruptOccurred = false;

    uint16_t interruptStatus = 0;
    imu.getInterruptStatus(&interruptStatus);

    if (interruptStatus & BMI270_STEP_CNT_STATUS_MASK) {
      imu.getStepCount(&stepCount);
    }
  }

  myOLED.erase();
  switch(currentState){
    case Steps:
      sprintf(pout, "Steps: %lu", stepCount);
      myOLED.text(0, yOffset, pout);
      break;
    case Distance:
      sprintf(pout, "%1.2f ft", stepCount * strideLength);
      myOLED.text(0, yOffset+10, pout);
      myOLED.text(0, yOffset-10, "Distance:");
      break;
    case StrideLength:
      if (pressed2 & !prevPressed2){
        strideLength += 0.1;
      }
      if (pressed3 & !prevPressed3){
        if (strideLength > 0.1){
          strideLength -= 0.1;
        }
      }
      prevPressed2 = pressed2;
      prevPressed3 = pressed3;
      pressed2 = false;
      pressed3 = false;
      sprintf(pout, "%1.2f ft", strideLength);
      myOLED.text(0, yOffset+10, pout);
      myOLED.text(0, yOffset-10, "Stride Len:");
      break;
    case RawData:
      sprintf(pout, "AX:%1.3f", imu.data.accelX);
      myOLED.text(0, yOffset-16, pout);
      sprintf(pout, "AY:%1.3f", imu.data.accelY);
      myOLED.text(0, yOffset, pout);
      sprintf(pout, "AZ:%1.3f", imu.data.accelZ);
      myOLED.text(0, yOffset+16, pout);      
      break;
  }
  myOLED.display();
  
  delay(250);
}