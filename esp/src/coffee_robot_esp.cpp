#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiManager.h>
#include <ESP32Servo.h>
#include <HTTPUpdate.h>
#include <Preferences.h>

#define SET_BOT_ID ""

#define FW_VERSION 4
#define SERVO_PIN 27

const String SERVER = "http://vgoxai94pfm9snp6kigykkfe.72.61.64.198.sslip.io";

String bot_id;   

unsigned long lastCheck = 0;
unsigned long lastVersionCheck = 0;

// Timer variables
unsigned long countdownEnd = 0;
bool timerRunning = false;

Servo myServo;

void pressButton(){

    int angle = myServo.read();

    while(angle < 120){
        angle++;
        myServo.write(angle);
        delay(10);
    }

    delay(1000);

    myServo.write(40);

    delay(5000);

    while(angle < 120){
        angle++;
        myServo.write(angle);
        delay(10);
    }

    delay(1000);
    myServo.write(40);
}

void sendOnline(){

    if(WiFi.status() != WL_CONNECTED) return;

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
    // on success the board reboots automatically
}

void checkForUpdate(){

    if(WiFi.status() != WL_CONNECTED) return;

    HTTPClient http;
    http.begin(SERVER + "/static/version.txt");

    int code = http.GET();

    if(code == 200){

        int latest = http.getString().toInt();
        http.end();

        Serial.printf("Latest firmware: %d, mine: %d\n", latest, FW_VERSION);

        if(latest > FW_VERSION){
            doUpdate();
        }
        return;
    }

    http.end();
}

void checkCommands(){

    if(WiFi.status() != WL_CONNECTED) return;

    HTTPClient http;

    http.begin(SERVER + "/request?id=" + bot_id);

    int response = http.GET();

    Serial.print("GET response: ");
    Serial.println(response);

    if(response <= 0){
        http.end();
        return;
    }

    String result = http.getString();
    result.trim();
    http.end();

    Serial.print("Server response: ");
    Serial.println(result);


    // PRESS IMMEDIATELY
    if(result == "press"){

        Serial.println("START COFFEE");

        timerRunning = false;   // abort any existing timer
        pressButton();

        Serial.println("COFFEE STARTED");
    }

    // UPDATE NOW
    else if(result == "update"){
        doUpdate();
    }

    // CANCEL TIMER
    else if(result == "cancel_timer"){

        Serial.println("CANCELLING TIMER");

        timerRunning = false;

        Serial.println("TIMER CANCELLED");
    }

    else {

        int timerSeconds = result.toInt();

        if(timerSeconds > 0){

            Serial.print("Starting timer for ");
            Serial.print(timerSeconds);
            Serial.println(" seconds");

            countdownEnd = millis() + ((unsigned long)timerSeconds * 1000);
            timerRunning = true;
        }
    }
}

void checkTimer(){

    if(!timerRunning) return;

    if((long)(millis() - countdownEnd) >= 0){

        Serial.println("TIMER FINISHED");

        timerRunning = false;

        Serial.println("PRESSING MOTOR");
        pressButton();
        Serial.println("MOTOR FINISHED");
    }
}

void loadBotId(){

    Preferences prefs;
    prefs.begin("coffeebot", false);

    // If an ID was typed into SET_BOT_ID, save it permanently
    if(String(SET_BOT_ID) != ""){
        prefs.putString("id", SET_BOT_ID);
    }

    bot_id = prefs.getString("id", "");
    prefs.end();

    // No saved ID -> use the chip's MAC address
    if(bot_id == ""){
        char idBuf[13];
        snprintf(idBuf, sizeof(idBuf), "%012llX", ESP.getEfuseMac());
        bot_id = String(idBuf);
    }
}

void setup(){

    Serial.begin(115200);
    delay(500);

    Serial.print("Firmware version: ");
    Serial.println(FW_VERSION);

    // Unique ID from this chip's MAC address
    char idBuf[13];
    snprintf(idBuf, sizeof(idBuf), "%012llX", ESP.getEfuseMac());
    bot_id = String(idBuf);

    // loadBotId();

    Serial.print("Bot ID: ");
    Serial.println(bot_id);

    myServo.attach(SERVO_PIN);
    myServo.write(40);

    WiFiManager wifiManager;

    if(!wifiManager.autoConnect("CoffeeBot-Setup")){
        ESP.restart();
    }

    Serial.println("Connected!");

    delay(3000);

    sendOnline();
    checkForUpdate();
}

void loop(){

    // Check server for commands every 3.5 seconds
    if(millis() - lastCheck > 3500){
        checkCommands();
        lastCheck = millis();
    }

    // Check for new firmware every 10 minutes
    if(millis() - lastVersionCheck > 600000){
        checkForUpdate();
        lastVersionCheck = millis();
    }

    // Check the timer continuously
    checkTimer();
}

// update commands:
// make sure SET_BOT_ID is ""
// change FW_VERSION to x
// pio run -d esp
// cp esp/.pio/build/esp32dev/firmware.bin backend/static/firmware.bin
// echo x > backend/static/version.txt   (x MUST match FW_VERSION)
// git add .
// git commit -m "Firmware vx: what changed"
// git push
//
// first-time USB flash: pio run -d esp -t upload

// 3FCD55319C3C
// pio run -d esp -t upload
