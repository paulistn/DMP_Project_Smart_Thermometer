//include the environmental sensor's header file; it includes <Wire.h> and "i2c_utils.h"
#include "bmx_280.h"
//include OLED header files
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
//include WiFi Server header files
#include <WiFi.h>
#include <WiFiAP.h>
#include <WiFiClient.h>

const char* SSID = "Thermostat";
const char* PASS = "unlockit";
const int port = 80;

//initialize the server on the ESP32 board
WiFiServer server(port);

//WiFi client global
WiFiClient client;

#define SCREEN_WIDTH 128 //oled display width in pixels
#define SCREEN_HEIGHT 32 //oled display height in pixels
#define OLED_RESET -1 //reset pin
#define SCREEN_ADDRESS 0x3C //I2C address for OLED
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

//buttons
#define FAN_BUTTON 27
#define UP_BUTTON 32
#define DOWN_BUTTON 33

//led pins
#define LED_PIN1 23
#define LED_PIN2 19
#define LED_PIN3 18
#define LED_PIN4 17
#define LED_PIN5 16
#define LED_PIN6 4

// #define MOTOR_PIN 25
// #define BUZZER_PIN 26

//FLAGS
volatile bool readTempFlag = true; //flag that becomes true in the ISR of the timer interrupt
volatile bool updateTargetUp = false;
volatile bool updateTargetDown = false;
volatile bool updateScreenFlag = true; //flag that becomes true when redrawing is needed: whenever a new temperature is read(every 10 s) and after a button press
volatile bool fanButtonPressed = false;
volatile bool fanTimerExpired = false;
bool overTempFlag = false;
bool fanTimerActive = false;
bool fanOn = false;
bool alarmOn = false;

//last press variables for button debouncing
volatile unsigned long lastPressFan = 0;
volatile unsigned long lastPressUp = 0;
volatile unsigned long lastPressDown = 0;
const unsigned long interval = 50;

//variables for led blinking
unsigned long lastLEDToggle = 0;
bool LEDStateOn = false;
const unsigned long LEDinterval = 500;

//environmental sensor with temperature
BMx280 envSensor(0x77);

//timers
hw_timer_t* timer;
hw_timer_t* fanTimer;

//temperature
float targetTemp = 25.0f; //set by user
float temp = 0.0f; //read
const float step = 0.5f;
const float minimum = 15.0f;
const float maximum = 35.0f;
const float margin = 0.5f;

//characters to send
const char CMD_FAN_START = 'F';
const char CMD_FAN_STOP = 'S';
const char CMD_ALARM_START = 'A';
const char CMD_ALARM_STOP = 'Q';

//timer ISR function
void IRAM_ATTR readTempISR(){
  readTempFlag = true;
}

//fan timer ISR function
void IRAM_ATTR fanTimerISR(){
  fanTimerExpired = true;
}

//fan button ISR function
void IRAM_ATTR fanOnISR(){
  if(millis() - lastPressFan >= interval){
    lastPressFan = millis();
    fanButtonPressed = true;
  }
}

//up button ISR function
void IRAM_ATTR targetUpISR(){
  if(millis() - lastPressUp >= interval){
    lastPressUp = millis();
    updateTargetUp = true;
  }
}

//down button ISR function
void IRAM_ATTR targetDownISR(){
  if(millis() - lastPressDown >= interval){
    lastPressDown = millis();
    updateTargetDown = true;
  }
}

void setup() {
  //initialize the UART interface
  Serial.begin(9600);

#if 1
  delay(1000);
#else
  while(!Serial){
    ;
  }
#endif

  //setup WiFi connection
  if(!WiFi.softAP(SSID, PASS)){
    Serial.println("ERROR SETUP: Unable to start SoftAP mode");
  }

  //get AP's IP address for info message
  const IPAddress accessPointIP = WiFi.softAPIP();
  const String serverInfoMessage = "Server started " + accessPointIP.toString() + " on port " + port;

  //start the server
  server.begin();
  Serial.println(serverInfoMessage);

  //setup the led pins
  pinMode(LED_PIN1, OUTPUT);
  pinMode(LED_PIN2, OUTPUT);
  pinMode(LED_PIN3, OUTPUT);
  pinMode(LED_PIN4, OUTPUT);
  pinMode(LED_PIN5, OUTPUT);
  pinMode(LED_PIN6, OUTPUT);

  //set buttons
  pinMode(FAN_BUTTON, INPUT_PULLUP);
  pinMode(UP_BUTTON, INPUT_PULLUP);
  pinMode(DOWN_BUTTON, INPUT_PULLUP);

  attachInterrupt(digitalPinToInterrupt(FAN_BUTTON), fanOnISR, FALLING);
  attachInterrupt(digitalPinToInterrupt(UP_BUTTON), targetUpISR ,FALLING);
  attachInterrupt(digitalPinToInterrupt(DOWN_BUTTON), targetDownISR ,FALLING);

  // //setup the motor
  // pinMode(MOTOR_PIN, OUTPUT);
  // digitalWrite(MOTOR_PIN, LOW);

  // //setup the buzzer
  // pinMode(BUZZER_PIN, OUTPUT);

  //initialize the I2C interface
  Wire.begin();
  delay(250);

  //display setup
  if(!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)){
    Serial.println(F("SSD1306 allocation failed"));
    for(;;)
      ; //loop forever
  }

  //initialize the env sensor
  envSensor.init();
  delay(200);

  //initialize the timer
  timer = timerBegin(1000000); //1 MHz ticks
  timerAttachInterrupt(timer, readTempISR); 
  timerAlarm(timer, 10000000, true, 0); //sets the alarm at 10,000,000 ticks(10s at 1MHz); true makes it repreat; 0 means reload forever

  //initialize the fan timer
  fanTimer = timerBegin(1000000);
  timerAttachInterrupt(fanTimer, fanTimerISR);
}

void writeToLED(uint8_t value){
  digitalWrite(LED_PIN1, value);
  digitalWrite(LED_PIN2, value);
  digitalWrite(LED_PIN3, value);
  digitalWrite(LED_PIN4, value);
  digitalWrite(LED_PIN5, value);
  digitalWrite(LED_PIN6, value);
}

void blinkLED(){
  if(millis() - lastLEDToggle >= LEDinterval){
    lastLEDToggle = millis();
    LEDStateOn = !LEDStateOn;
    writeToLED(LEDStateOn);
  }
}

void startFan(){
  if(client.connected()){
    client.write(CMD_FAN_START);
  }
  fanOn = true;
}

void stopFan(){
  if(client.connected()){
    client.write(CMD_FAN_STOP);
  }
  fanOn = false;
}

void startAlarm(){
  if(client.connected()){
    client.write(CMD_ALARM_START);
  }
  alarmOn = true;
}

void stopAlarm(){
  if(client.connected()){
    client.write(CMD_ALARM_STOP);
  }
  alarmOn = false;
}

void checkTemp(){
  //state off -> on
  if(!overTempFlag && (temp > targetTemp)){
   overTempFlag = true;
    //start fan timer
    fanTimerActive = true;
    timerRestart(fanTimer);
    timerAlarm(fanTimer, 10000000, false, 0);
  }
  //state on -> off
  if(overTempFlag && (temp < (targetTemp - margin))){
    overTempFlag = false;
    LEDStateOn = false;
    writeToLED(LOW);
    timerStop(fanTimer);
    fanTimerActive = false;
    stopFan();
    stopAlarm();
  }
}

void loop() {
  if(!client.connected()){
    client = server.available();
    if(client.connected()){
      if (fanOn) client.write(CMD_FAN_START);
      if (alarmOn) client.write(CMD_ALARM_START);
    }
  }

  if(updateTargetUp){
    updateTargetUp = false;
    targetTemp += step;
    targetTemp = constrain(targetTemp, minimum, maximum);
    checkTemp();
    updateScreenFlag = true;
  }

  if(updateTargetDown){
    updateTargetDown = false;
    targetTemp -= step;
    targetTemp = constrain(targetTemp, minimum, maximum);
    checkTemp();
    updateScreenFlag = true;
  }

  if(readTempFlag){
    readTempFlag = false;
    temp = envSensor.getTemperature();
    checkTemp();
    updateScreenFlag = true;
  }

  if(overTempFlag){
    blinkLED();
  }

  if(fanButtonPressed){
    fanButtonPressed = false;
    if(fanTimerActive){
      timerStop(fanTimer);
      fanTimerActive = false;
      startFan();
    }
    else if(alarmOn){
      stopAlarm();
      startFan();
    }
  }

  if(fanTimerExpired){
    fanTimerExpired = false;
    if(fanTimerActive){
      fanTimerActive = false;
      startAlarm();
    }
  }

  if(updateScreenFlag){
    updateScreenFlag = false;
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);
    display.print("Target: ");
    display.print(targetTemp, 1);
    display.setCursor(0, 8);
    display.print("Current: ");
    display.print(temp, 1);
    display.display();
  }
}
