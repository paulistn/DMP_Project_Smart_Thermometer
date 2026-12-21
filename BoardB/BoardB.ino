//include WiFi Client header files
#include <WiFi.h>

const char* SSID = "Thermostat";
const char* PASS = "unlockit";
const char* host = "192.168.4.1";
const int port = 80;

WiFiClient client;

#define MOTOR_PIN 25
#define BUZZER_PIN 26

bool connection = false;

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

  //setup the motor
  pinMode(MOTOR_PIN, OUTPUT);
  digitalWrite(MOTOR_PIN, LOW);

  //setup the buzzer
  pinMode(BUZZER_PIN, OUTPUT);

  //establish WiFi connection
  WiFi.begin(SSID, PASS);

  while(WiFi.status() != WL_CONNECTED){
    delay(500);
    Serial.print(".");
  }

  Serial.println("");
  Serial.println("WiFi connected.");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

void loop() {
  if(!client.connected()){
    if(connection){
      digitalWrite(MOTOR_PIN, LOW);
      noTone(BUZZER_PIN);
      connection = false;
      Serial.println("Connection lost");
    }
    if(!client.connect(host, port)){
      Serial.println("Cannot connect");
      delay(2000);
      return;
    }
    connection = true;
    Serial.println("Connected to server");
  }

  while(client.available()){
    char c = client.read();
    if(c == 'F'){
      digitalWrite(MOTOR_PIN, HIGH);
      Serial.println("Fan ON");
    }
    else if(c == 'S'){
      digitalWrite(MOTOR_PIN, LOW);
      Serial.println("Fan OFF");
    }
    else if(c == 'A'){
      tone(BUZZER_PIN, 2000);
      Serial.println("Alarm ON");
    }
    else if(c == 'Q'){
      noTone(BUZZER_PIN);
      Serial.println("Alarm OFF");
    }
    else Serial.println("Unknown command");
  }

}
