/*********************************************************************
 * DF Pong Controller - Touch grass
 * 
 * This program implements a Bluetooth Low Energy controller & custom wireless touch sensor for Pong.
 * It sends movement data from capacitive touch inputs, disguised as grass, into the Adafruit CAP1188 sensor,
 * then the Arduino Nano 33 IoT which connects via a browser to play pong. 
 *
 * Game Link : https://digitalfuturesocadu.github.io/df-pong/
 * 
 * Movement Values:
 * 0 = No movement / Neutral position
 * 1 = UP movement (paddle moves up)
 * 2 = DOWN movement (paddle moves down)
 * 3 = Handshake signal (used for initial connection verification)
 * 
 * Key Functions:
 * Functions written by Amelia Lochhead
 * - handleInput(): Process the inputs to generate the states when tapped
 * - handleSwipe(): Process the inputs understand the direction of swipe 
 * Functions  written by Creation and Computation instructors Nick Puckett and Kate Hartman
 * - sendMovement(): Sends movement data over BLE (0-3)
 * - updateBLE(): Handles BLE connection management and updates
 * - updateBuzzer(): Provides different buzzer patterns for different movements
 * - readTouchInputs(): reads the unputs from the pins and update the global array of touchStates
 * - isTouchStarted() & isTouchEnded(): to check if a specific input has become active or inactive   
 * - checkEdgeDetection(): report edge transitions for all touch inputs
 * - initializeTouchSensor(): to initalize the sensor 
 * - printTouchStates(): debugging to understand touch states 
 * 
 * Key Variables:
 * @var currentMovement: Stores current movement state (0-2)
 * @var deviceName : GIVE YOUR DEVICE AN APPROPRIATE NAME
 * @var LED_PIN : It is important to see the status of the arduino through the LED. 
      if you can see the built-in add an external one and update the pin it is connected to
 * @var touchStates[8] - Current state of each touch input (true/false)
 * @var prevTouchStates[8] - Previous state of each input for edge detection
 * @var readInterval - Time between sensor reads (50ms default)
 * @var lastReadTime - Timestamp of last sensor read


 *********************************************************************/



#include <ArduinoBLE.h>
#include "ble_functions.h"
#include "buzzer_functions.h"
//Since code is split over multiple files, we have to include them here

#include <Wire.h>
#include <SPI.h>
#include <Adafruit_CAP1188.h>
//Libraries to handle capacitor data 

#define CAP1188_RESET  12
#define CAP1188_SENSITIVITY 0x1F
//settings of capacitor 

// ============================================
const int DEVICE_NUMBER = 14;  // Amelia's BLE number
// ============================================

// Device name is generated from device number
String deviceNameStr = "DFPONG-" + String(DEVICE_NUMBER);
const char* deviceName = deviceNameStr.c_str();

// Pin definitions buzzer/LED
const int BUZZER_PIN = 11;       // Pin for haptic feedback buzzer
const int LED_PIN = LED_BUILTIN; // Status LED pin

// Movement state tracking
int currentMovement = 0;      // Current movement value (0=none, 1=up, 2=down, 3=handshake)
//Holds the start of the timer for each swipe motion
int startTimeRight = 0; 
int startTimeLeft = 0; 

// Create the touch sensor object with reset pin
Adafruit_CAP1188 touchInput = Adafruit_CAP1188(CAP1188_RESET);

bool touchStates[8] = {false};
bool prevTouchStates[8] = {false};  // previous states array
unsigned long lastReadTime = 0;
unsigned int readInterval = 50;  // Time between reads in milliseconds (can be modified)


void setup(){
  
  Serial.begin(9600);
  // Small delay allows Serial Monitor to catch output if connected
  delay(1000);
  
  Serial.println("=== Amelia's Grass Controller Starting ===");
  
  // Configure LED for connection status indication
  pinMode(LED_PIN, OUTPUT);
  
  // Initialize Bluetooth Low Energy with device name, number, and status LED
  setupBLE(deviceName, DEVICE_NUMBER, LED_PIN);
  
  // Initialize buzzer for feedback
  setupBuzzer(BUZZER_PIN);

  //Reduce sensitivity of capacitor
  //touchInput.writeRegister(CAP1188_SENSITIVITY, 0x7F);  // 16x sensitivity

  if (!initializeTouchSensor()) {
  Serial.println("CAP1188 not found");
  while (1);
  }
  Serial.println("CAP1188 found!");
}

void loop() {
  // Update BLE connection status and handle incoming data
  updateBLE();

  //read cap data
  readTouchInputs();
  //check bounds of tap
  //checkSensorDetection();

  //Read the inputs to determine the current state
  //Results in changing the value of currentMovement
  //Simple function 1 - Call tap motion
  //handleInput();
  //Complex function 2 - Call swipe motion 
 handleSwipe();

  //send the movement state to P5 website 
  sendMovement(currentMovement);

  //make the correct noise
  updateBuzzer(currentMovement);
  
}

/* Determine one tap sensor from another change current movement up or down 
*/
void handleInput() {

//If the first position in the array of capacitor touch sensors (first sensor) is on, send up motion 
  if (touchStates[0] == 1){
    currentMovement = 1;
    Serial.print("move up");
  }
//If the last position in the array of capacitor touch sensors (second sensor) is on, send down motion 
  else if (touchStates[7] == 1){ 
    currentMovement = 2; 
    Serial.print("move down");
  }
  else{
 // Otherwise stay put 
    currentMovement = 0; 
  }

}

/*Determine a swipe motion using a timer between when each sensor is turned on
*/
void handleSwipe(){

  // --- First sensor touched first ---// 
  if (touchStates[0] == 1){
    //Set the start time to the current millis - this creates a time stamp of this being turned on
    startTimeRight =  millis(); 
  }

  //If second is turned on within 2 seconds
 // Serial.print("Right timer");
 // Serial.println(millis()-startTimeRight);
  if ((touchStates[7] == 1) && ((millis()-startTimeRight)<2000)){ 
      // Send up characteristic
    currentMovement = 1;  //send up 
    Serial.print("move up: ");
    Serial.println(currentMovement);
    startTimeRight = 0;  // reset timer
    startTimeLeft = 0;  // reset timer
        
    return; 
  }

  // --- Second sensor touch first ---// 
  if((touchStates[7] == 1) ){
      //Set the start time to the current millis - this creates a time stamp of this being turned on
    startTimeLeft =  millis(); 
  }
  //Serial.print("Left timer");
  //Serial.println(millis()-startTimeLeft);
  //And the following is turned on within 2 second 
  if ((touchStates[0] == 1) && ((millis()-startTimeRight)<2000)){ 
    currentMovement = 2;
        //Send down characteristic 
    Serial.print("move down: ");
    Serial.println(currentMovement);
    startTimeRight = 0;  // reset timer
    startTimeLeft = 0; // reset timer

    return; 
  }
  //no current swipe - stay put
  currentMovement = 0;

}

// Function to read all 8 touch inputs and update the global touchStates array
void readTouchInputs() {
  // Only read if enough time has passed
  unsigned long currentTime = millis();
  if (currentTime - lastReadTime >= readInterval) {
    // Store previous states
    for (uint8_t i = 0; i < 8; i++) {
      prevTouchStates[i] = touchStates[i];
    }
    
    // Read all touches at once
    uint8_t touched = touchInput.touched();
    
    // Convert the bit mask to individual boolean values
    for (uint8_t i = 0; i < 8; i++) {
      touchStates[i] = (touched & (1 << i)) != 0;
    }
    
    // Print the states
    printTouchStates();
    
    // Update the last read time
    lastReadTime = currentTime;
  }
}

// Function to check if a specific touch input just became active
bool isTouchStarted(uint8_t touchIndex) {
  return touchStates[touchIndex] && !prevTouchStates[touchIndex];
}

// Function to check if a specific touch input just became inactive
bool isTouchEnded(uint8_t touchIndex) {
  return !touchStates[touchIndex] && prevTouchStates[touchIndex];
}

// Function to detect and report edge transitions for all touch inputs
void checkSensorDetection() {
  for (uint8_t i = 0; i < 8; i++) {
    if (isTouchStarted(i)) {
      Serial.print("Touch ");
      Serial.print(i + 1);
      Serial.println(" started!");
    }
    if (isTouchEnded(i)) {
      Serial.print("Touch ");
      Serial.print(i + 1);
      Serial.println(" ended!");
    }
  }
}

// Function to initialize the touch sensor
// Returns: true if initialization successful, false otherwise
bool initializeTouchSensor() {
  return touchInput.begin();
}

// Function to print touch states to Serial (prints all states regardless of touch)
void printTouchStates() {
  for (uint8_t i = 0; i < 8; i++) {
    Serial.print("C");
    Serial.print(i + 1);
    Serial.print(": ");
    Serial.print(touchStates[i] ? "1" : "0");
    Serial.print("\t");
  }
  Serial.println();
}

