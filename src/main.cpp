/*********
*
* Modified from project details at https://randomnerdtutorials.com  
*
*********/

// Testing some defines
#if defined(PLATFORMIO)
#if defined(ESP32)

#pragma message "ESP32 stuff happening!"

#include   <freertos/FreeRTOS.h>
//#include <freertos/task.h>
#include   <Arduino.h>

#endif  // ESP32
#endif  // PLATFORMIO


TaskHandle_t Task1;
TaskHandle_t Task2;

#define LED_ONBOARD   2   // GPIO pin
#define USE_VOLATILE  1
#define USE_PRINT     1
#define USE_RELAX     0

#define TASK0CORE     0   // Blinker (master) task
#define TASK0PRIO     2

#define TASK1CORE     1   // Measure (slave) task
#define TASK1PRIO     1


// LED pins
#if 1
const int led1 = 4;
const int led2 = LED_ONBOARD;
#else
const int led1 = LED_ONBOARD;
const int led2 = 4;
#endif

#if USE_VOLATILE
#define VOLATILE volatile
#else
#define VOLATILE
#endif

void Task0code( void * pvParameters );
void Task1code( void * pvParameters );
void print_diff_us( void );

//--------------------------------------------------------------
// https://randomnerdtutorials.com/esp32-uart-communication-serial-arduino/

// Define the RX and TX pins for Serial 2
#define RXD2 16
#define TXD2 17

#define VE_BAUD 19200 // Victron Energy Smart Shunt

// Create an instance of the HardwareSerial class for Serial 2
HardwareSerial SerialVE(2);
//--------------------------------------------------------------
// https://www.electronicwings.com/esp32/esp32-bluetooth-getting-started

#include "BluetoothSerial.h"

#if !defined(CONFIG_BT_ENABLED) || !defined(CONFIG_BLUEDROID_ENABLED)
#error Bluetooth is not enabled! Please run `make menuconfig` to and enable it
#endif

BluetoothSerial SerialBT;

//--------------------------------------------------------------
// https://randomnerdtutorials.com/esp32-mqtt-publish-subscribe-arduino-ide/
#include <WiFi.h>

// Replace the next variables with your WiFi router's SSID/Password combination
#define SSID      "homeiot"
#define PASSWORD  "secretpassword"

void wifi_connect2router( const char* ssid, const char* password );

//--------------------------------------------------------------

void setup()
//void app_main()
{
  Serial.begin(115200); 
  pinMode(led1, OUTPUT);
  pinMode(led2, OUTPUT);

  //create a task that will be executed in the Task1code() function, with priority 1 and executed on core 0
  xTaskCreatePinnedToCore(
                    Task0code,   /* Task function. */
                    "Task0",     /* name of task. */
                    10000,       /* Stack size of task */
                    NULL,        /* parameter of the task */
                    TASK0PRIO,   /* priority of the task */
                    &Task1,      /* Task handle to keep track of created task */
                    TASK0CORE);  /* pin task to core 0 */                  
  delay(500); 

  //create a task that will be executed in the Task2code() function, with priority 1 and executed on core 1
  xTaskCreatePinnedToCore(
                    Task1code,   /* Task function. */
                    "Task1",     /* name of task. */
                    10000,       /* Stack size of task */
                    NULL,        /* parameter of the task */
                    TASK1PRIO,   /* priority of the task */
                    &Task2,      /* Task handle to keep track of created task */
                    TASK1CORE);  /* pin task to core 1 */
    delay(500);

  // Start Serial 2 with the defined RX and TX pins and a baud rate of 19200
  SerialVE.begin(VE_BAUD, SERIAL_8N1, RXD2, TXD2);
  Serial.println("Serial 2 started at 19200 baud rate");

  SerialBT.begin("ESP32test"); //Bluetooth device name
  Serial.println("The device started, now you can pair it with bluetooth!");

  wifi_connect2router( SSID, PASSWORD );

//  client.setServer(mqtt_server, 1883);
//  client.setCallback(callback);
}


VOLATILE int ledstate     = 0;
VOLATILE int time_toggle  = 0;   // uint64_t esp_timer_get_time();
VOLATILE int time_measure = 0;;


//Task0code: blinks an LED every 1000 ms
void Task0code( void * pvParameters ) {
  Serial.print("Task0 running on core ");
  Serial.print(xPortGetCoreID());
  Serial.print(", priority ");
  Serial.println(TASK0PRIO);

  delay(1000);
  for(;;)
  {
    ledstate = ledstate ? 0 : 1;
    time_toggle = esp_timer_get_time();
    delay(1000);
//  print_diff_us();
  } 
}


//Task1code: measure delay between tasks
void Task1code( void * pvParameters ) {
  Serial.print("Task1 running on core ");
  Serial.print(xPortGetCoreID());
  Serial.print(", priority ");
  Serial.println(TASK1PRIO);

  int state = 0;

  for(;;)
  {
    int  edge = ledstate ^ state;
    if ( edge )
    {
      state = ledstate;
      time_measure = esp_timer_get_time();
      digitalWrite( led2, state ? HIGH : LOW );
    }
  }
}


void loop()
{
  static int init    = 0;

  if ( !init ) {
    Serial.print("Loop  running on core ");
    Serial.print(xPortGetCoreID());
    Serial.print(", priority ");
    Serial.println( uxTaskPriorityGet(NULL) );
    init = 1;
  }

  while (Serial.available() > 0) {
    // get the byte data from the terminal
    char serData = Serial.read();
    SerialVE.print(serData);
    SerialBT.write(serData);
  }
  while (SerialVE.available() > 0) {
    // get the byte data from the VE Shunt
    Serial.print( SerialVE.read() );
  }
  while (SerialBT.available() > 0) {
    // get the byte data from the BT
    Serial.write( SerialBT.read() );
  }
}

//------------------------------------------------------------------

void print_diff_us( void )
{
  static int count = 0;

//  Serial.printf("%d: diff(us)=%-6d  %i.%06i\n", ledstate, diff, us / 1000000, us % 1000000);

  if ( time_measure )
  {
    int us_now  = esp_timer_get_time();
    int us_diff = time_measure - time_toggle;

    time_measure = 0;
    #if USE_PRINT
    Serial.printf( "diff: state = %i, count = %i, us = %i,   %i.%06i\n",
                    ledstate, ++count, us_diff, us_now / 1000000, us_now % 1000000 );
    #endif
  }
}


// Connect to WiFi router
void wifi_connect2router( const char *ssid, const char *password )
{
  delay(10);
  // We start by connecting to a WiFi network
  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(ssid);

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("");
  Serial.println("WiFi connected");
  Serial.println("IP address: ");
  Serial.println(WiFi.localIP());
}
