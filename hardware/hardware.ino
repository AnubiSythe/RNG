//##################################################################################################################
//##                                      ELET2415 DATA ACQUISITION SYSTEM CODE                                   ##
//##                                                                                                              ##
//##################################################################################################################

// LIBRARY IMPORTS
#include <rom/rtc.h>

#ifndef _WIFI_H 
#include <WiFi.h>
#endif

#ifndef STDLIB_H
#include <stdlib.h>
#endif

#ifndef STDIO_H
#include <stdio.h>
#endif

#ifndef ARDUINO_H
#include <Arduino.h>
#endif 
 
#ifndef ARDUINOJSON_H
#include <ArduinoJson.h>
#endif

// DEFINE VARIABLES
#define ARDUINOJSON_USE_DOUBLE      1 
// DEFINE THE PINS THAT WILL BE MAPPED TO THE 7 SEG DISPLAY BELOW, 'a' to 'g'
#define a     15
#define b     32
#define c     33
#define d     25
#define e     26
#define f     14
#define g     12

// DEFINE VARIABLES FOR TWO LEDs AND TWO BUTTONs. LED_A, LED_B, BTN_A , BTN_B
#define LED_A 4
#define LED_B 16
#define BTN_A 17
#define BTN_B 5


// MQTT CLIENT CONFIG  
static const char* pubtopic       = "620174440";                    // Add your ID number here
static const char* subtopic[]     = {"620174440_sub","/elet2415"};  // Array of Topics(Strings) to subscribe to
static const char* mqtt_server    = "www.yanacreations.com";        // Broker IP address or Domain name as a String 
static uint16_t mqtt_port         = 1883;

// WIFI CREDENTIALS
const char* ssid                  = "MonaConnect"; // Add your Wi-Fi ssid
const char* password              = "";             // Add your Wi-Fi password 

// TASK HANDLES 
TaskHandle_t xMQTT_Connect          = NULL; 
TaskHandle_t xNTPHandle             = NULL;  
TaskHandle_t xLOOPHandle            = NULL;  
TaskHandle_t xUpdateHandle          = NULL;
TaskHandle_t xButtonCheckeHandle    = NULL; 

// FUNCTION DECLARATION   
void checkHEAP(const char* Name);   // RETURN REMAINING HEAP SIZE FOR A TASK
void initMQTT(void);                // CONFIG AND INITIALIZE MQTT PROTOCOL
unsigned long getTimeStamp(void);   // GET 10 DIGIT TIMESTAMP FOR CURRENT TIME
void callback(char* topic, byte* payload, unsigned int length);
void initialize(void);
bool publish(const char *topic, const char *payload); // PUBLISH MQTT MESSAGE(PAYLOAD) TO A TOPIC
void vButtonCheck( void * pvParameters );
void vUpdate( void * pvParameters ); 
void GDP(void);   // GENERATE DISPLAY PUBLISH

/* Declare your functions below */
void Display(unsigned char number);
int8_t getLEDStatus(int8_t LED);
void setLEDState(int8_t LED, int8_t state);
void toggleLED(int8_t LED);

//############### IMPORT HEADER FILES ##################
#ifndef NTP_H
#include "NTP.h"
#endif

#ifndef MQTT_H
#include "mqtt.h"
#endif

// Temporary Variables
uint8_t number = 0;

void setup() {
  Serial.begin(115200);  // INIT SERIAL  

  // CONFIGURE THE ARDUINO PINS OF THE 7SEG AS OUTPUT
  pinMode(a,OUTPUT);
  pinMode(b,OUTPUT);
  pinMode(c,OUTPUT);
  pinMode(d,OUTPUT);
  pinMode(e,OUTPUT);
  pinMode(f,OUTPUT);
  pinMode(g,OUTPUT);

  // Configure the LEDs and Buttons
  pinMode(LED_A,OUTPUT);
  pinMode(LED_B,OUTPUT);
  pinMode(BTN_A,INPUT_PULLUP);
  pinMode(BTN_B,INPUT_PULLUP);
  
  // Initialize LEDs to OFF
  digitalWrite(LED_A, LOW);
  digitalWrite(LED_B, LOW);

  initialize();  // INIT WIFI, MQTT & NTP 
  
  // Create tasks
  xTaskCreatePinnedToCore(vUpdate, "Update", 2048, NULL, 1, &xUpdateHandle, 1);
  xTaskCreatePinnedToCore(vButtonCheck, "ButtonCheck", 2048, NULL, 1, &xButtonCheckeHandle, 1);
  
  // Initialize random seed
  randomSeed(analogRead(0));
}

void loop() {
    // put your main code here, to run repeatedly: 
    GDP();
    delay(5000);
}

//####################################################################
//#                          UTIL FUNCTIONS                          #       
//####################################################################
void vButtonCheck( void * pvParameters )  {
    configASSERT( ( ( uint32_t ) pvParameters ) == 1 );     
      
    for( ;; ) {
        // Check if button A is pressed
        if (digitalRead(BTN_A) == LOW){
          toggleLED(LED_A);
          vTaskDelay(300 / portTICK_PERIOD_MS);  // Debounce delay
        }
        
        // Check if button B is pressed
        if (digitalRead(BTN_B) == LOW){
          toggleLED(LED_B);
          vTaskDelay(300 / portTICK_PERIOD_MS);  // Debounce delay
        }
        
        vTaskDelay(50 / portTICK_PERIOD_MS);
    }
}

void vUpdate( void * pvParameters )  {
    configASSERT( ( ( uint32_t ) pvParameters ) == 1 );    
           
    for( ;; ) {
        // Task code goes here.   
        // PUBLISH to topic every second.
        JsonDocument doc; // Create Json object
        char message[1100] = {0};

        // Add key:value pairs to Json object
        doc["id"] = "620174440";  // Fixed: Use your actual student ID
        doc["timestamp"] = getTimeStamp();
        doc["number"] = number;
        doc["ledA"] = getLEDStatus(LED_A);
        doc["ledB"] = getLEDStatus(LED_B);

        serializeJson(doc, message);  // Serialize / Convert Json object to Json string

        if(mqtt.connected()){
          publish(pubtopic, message);
        }
        
        vTaskDelay(1000 / portTICK_PERIOD_MS);  
    }
}

unsigned long getTimeStamp(void) {
    // RETURNS 10 DIGIT TIMESTAMP REPRESENTING CURRENT TIME
    time_t now;         
    time(&now); // Retrieve time[Timestamp] from system and save to &now variable
    return now;
}

void callback(char* topic, byte* payload, unsigned int length) {
    // ############## MQTT CALLBACK  ######################################
    // RUNS WHENEVER A MESSAGE IS RECEIVED ON A TOPIC SUBSCRIBED TO
    
    Serial.printf("\nMessage received: (topic: %s)\n", topic); 
    char *received = new char[length + 1] {0}; 
    
    for (int i = 0; i < length; i++) { 
        received[i] = (char)payload[i];    
    }
    received[length] = '\0';  // Null terminate the string

    // PRINT RECEIVED MESSAGE
    Serial.printf("Payload: %s\n", received);

    // CONVERT MESSAGE TO JSON
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, received);  

    if (error) {
        Serial.print("deserializeJson() failed: ");
        Serial.println(error.c_str());
        delete[] received;
        return;
    }

    // PROCESS MESSAGE
    const char* type = doc["type"];

    if (strcmp(type, "toggle") == 0) {
        // Process messages with '{"type": "toggle", "device": "LED A"}' Schema
        const char* led = doc["device"];

        if(strcmp(led, "LED A") == 0) {
            toggleLED(LED_A);
        }
        if(strcmp(led, "LED B") == 0) {
            toggleLED(LED_B);
        }

        // PUBLISH UPDATE BACK TO FRONTEND
        JsonDocument responseDoc;
        char message[800] = {0};

        // Add key:value pairs to Json object according to below schema
        // '{"id": "student_id", "timestamp": 1702212234, "number": 9, "ledA": 0, "ledB": 0}'
        responseDoc["id"] = "620174440"; // Your student ID number
        responseDoc["timestamp"] = getTimeStamp();
        responseDoc["number"] = number;
        responseDoc["ledA"] = getLEDStatus(LED_A);
        responseDoc["ledB"] = getLEDStatus(LED_B);

        serializeJson(responseDoc, message);  // Serialize Json object to Json string
        publish("620174440_sub", message);    // Publish to subscriber topic
    }
    
    delete[] received;  // Fixed spelling
}

bool publish(const char *topic, const char *payload){   
    bool res = false;
    try {
        res = mqtt.publish(topic, payload);
        if(!res) {
            throw false;
        }
    }
    catch(...) {
        Serial.printf("\nError (%d) >> Unable to publish message\n", res);
    }
    return res;
}

//***** Complete the util functions below ******

void Display(unsigned char number) {
    /* This function takes an integer between 0 and 9 as input. This integer must be written to the 7-Segment display */
    bool patterns[10][7] = {
        {1,1,1,1,1,1,0}, // 0
        {0,1,1,0,0,0,0}, // 1
        {1,1,0,1,1,0,1}, // 2
        {1,1,1,1,0,0,1}, // 3
        {0,1,1,0,0,1,1}, // 4
        {1,0,1,1,0,1,1}, // 5
        {1,0,1,1,1,1,1}, // 6
        {1,1,1,0,0,0,0}, // 7
        {1,1,1,1,1,1,1}, // 8
        {1,1,1,1,0,1,1}  // 9
    };
    
    if (number <= 9) {
        digitalWrite(a, patterns[number][0]);
        digitalWrite(b, patterns[number][1]);
        digitalWrite(c, patterns[number][2]);
        digitalWrite(d, patterns[number][3]);
        digitalWrite(e, patterns[number][4]);
        digitalWrite(f, patterns[number][5]);
        digitalWrite(g, patterns[number][6]);
    }
}

int8_t getLEDStatus(int8_t LED) {
    // RETURNS THE STATE OF A SPECIFIC LED. 0 = LOW, 1 = HIGH  
    return digitalRead(LED);
}

void setLEDState(int8_t LED, int8_t state) {
    // SETS THE STATE OF A SPECIFIC LED  
    digitalWrite(LED, state); 
}

void toggleLED(int8_t LED) {
    // TOGGLES THE STATE OF SPECIFIC LED  
    digitalWrite(LED, !digitalRead(LED));  
}

void GDP(void) {
    // GENERATE, DISPLAY THEN PUBLISH INTEGER

    // GENERATE a random integer 
    number = random(0, 10);  // Generates number 0-9

    // DISPLAY integer on 7Seg
    Display(number);
    
    // PUBLISH number to topic
    JsonDocument doc; // Create Json object
    char message[1100] = {0};

    // Add key:value pairs to Json object according to below schema
    // '{"id": "student_id", "timestamp": 1702212234, "number": 9, "ledA": 0, "ledB": 0}'
    doc["id"] = "620174440"; // Your student ID number
    doc["timestamp"] = getTimeStamp();
    doc["number"] = number;
    doc["ledA"] = getLEDStatus(LED_A);
    doc["ledB"] = getLEDStatus(LED_B);

    serializeJson(doc, message);  // Serialize Json object to Json string
    
    if(mqtt.connected()) {
        publish(pubtopic, message);
        Serial.printf("Published: %s\n", message);
    }
}