#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiManager.h>
#include <ESP32Servo.h>

#include <HTTPUpdate.h>

#define FW_VERSION 2

String bot_id = "000005";

unsigned long lastCheck = 0;

// Timer variables
unsigned long countdownEnd = 0;
bool timerRunning = false;

Servo myServo;

#define SERVO_PIN 27

const String SERVER = "http://vgoxai94pfm9snp6kigykkfe.72.61.64.198.sslip.io";


void sendOnline(){

    if(WiFi.status() == WL_CONNECTED){

        WiFiClient client;
        HTTPClient http;

        Serial.println("Connecting to server...");

        http.begin(SERVER + "/online");

        http.addHeader("Content-Type", "application/json");

        String data = "{\"id\":\"" + bot_id + "\"}";

        Serial.println(data);

        int response = http.POST(data);

        Serial.print("HTTP response: ");
        Serial.println(response);

        if(response > 0){
            Serial.println(http.getString());
        }
        else{
            Serial.println(http.errorToString(response));
        }

        http.end();
    }
}


void doUpdate(){
    Serial.println("Downloading new firmware...");

    WiFiClient client;
    httpUpdate.rebootOnUpdate(true);

    t_httpUpdate_return ret =
        httpUpdate.update(client, SERVER + "/static/firmware.bin");

    if(ret == HTTP_UPDATE_FAILED){
        Serial.printf("Update failed: %s\n",
                      httpUpdate.getLastErrorString().c_str());
    }
}


void checkCommands(){

    if(WiFi.status() == WL_CONNECTED){

        HTTPClient http;

        http.begin(SERVER + "/request?id=" + bot_id);

        int response = http.GET();

        Serial.print("GET response: ");
        Serial.println(response);

        if(response > 0){

            String result = http.getString();

            result.trim();

            Serial.print("Server response: ");
            Serial.println(result);


            // =========================
            // PRESS IMMEDIATELY
            // =========================

            if(result == "press"){

                Serial.println("START COFFEE");

                // Abort any existing timer
                timerRunning = false;

                // Press motor
                int angle = myServo.read();

                while(angle < 120){

                    angle++;

                    myServo.write(angle);

                    delay(10);
                }

                delay(1000);

                myServo.write(40);

                Serial.println("COFFEE STARTED");
            }

            else if(result == "update"){
                http.end();    
                doUpdate();
                return;
            }

            else if(result == "cancel_timer"){

                Serial.println("CANCELLING TIMER");

                timerRunning = false;

                Serial.println("TIMER CANCELLED");
            }


            // =========================
            // TIMER
            // =========================

            else {

                int timerSeconds = result.toInt();

                if(timerSeconds > 0){

                    Serial.print("Starting timer for ");
                    Serial.print(timerSeconds);
                    Serial.println(" seconds");

                    countdownEnd =
                        millis() +
                        ((unsigned long)timerSeconds * 1000);

                    timerRunning = true;
                }
            }
        }

        http.end();
    }
}


void checkTimer(){

    if(!timerRunning){
        return;
    }

    // Check if timer has finished
    if((long)(millis() - countdownEnd) >= 0){

        Serial.println("TIMER FINISHED");

        timerRunning = false;

        Serial.println("PRESSING MOTOR");

        int angle = myServo.read();

        while(angle < 100){

            angle++;

            myServo.write(angle);

            delay(10);
        }

        delay(1000);

        myServo.write(40);

        Serial.println("MOTOR FINISHED");
    }
}


void setup(){

    Serial.print("Firmware version: ");
    Serial.println(FW_VERSION);
    
    myServo.attach(SERVO_PIN);
    myServo.write(40);

    Serial.begin(115200);

    WiFiManager wifiManager;

    if(!wifiManager.autoConnect("CoffeeBot-Setup")){
        ESP.restart();
    }

    Serial.println("Connected!");

    delay(3000);

    sendOnline();
}


void loop(){

    // Check server every 3.5 seconds
    if(millis() - lastCheck > 3500){

        checkCommands();

        lastCheck = millis();
    }

    // Check the timer continuously
    checkTimer();
}

// 3FCD55319C3C
// pio run -d esp -t upload