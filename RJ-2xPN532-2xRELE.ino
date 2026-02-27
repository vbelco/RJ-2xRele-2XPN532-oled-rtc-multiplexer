/**
*               Riadiaca  Jednotka - FreeRTOS Version
*               CCSIPRO™
**/
#include <map>
#include <Preferences.h> // esp32 corekniznica na pracu s flash pamatou
#include "utilities.h" // eth doska nastavenie pinov

#include <PubSubClient.h> 
#include <ArduinoJson.h>
#include <WiFiClientSecure.h>
#include <WiFiClient.h>
#include <Update.h>
#include "nastavenia.h"
#ifdef USE_ETH
#include <ETH.h> //esp32 core
#endif
#ifdef USE_WIFI
#include <WiFi.h> //esp32 core
#endif
#include <esp_task_wdt.h>
#include <Wire.h>
#include <Adafruit_PN532.h> // https://github.com/adafruit/Adafruit-PN532
#include <Adafruit_GFX.h>    // https://github.com/adafruit/Adafruit-GFX-Library
#include <Adafruit_SSD1306.h> // https://github.com/adafruit/Adafruit_SSD1306
#include <RTClib.h>          // https://github.com/adafruit/RTClib
#include <WebServer.h>      //esp32 core

// FreeRTOS includes
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>

uint64_t IRAM_ATTR myMillis() {
  return (uint64_t)(esp_timer_get_time() / 1000);  // Mikrosekundy na milisekundy
}
#define millis myMillis

#define MQTT_MAX_PACKET_SIZE 1024  // nastavenie vlastneho limitu pre MQTT spravu
const int SAFE_LENGTH = 100; //bezpecna dlzka odpovede na mqtt vsetko kratsie pojde cez mqtt.publish(), vsetko dlhsie pojde cez beginPublish() + write() + endPublish()

//forward deklacie
void initialize_pins();
void proceess_preferences();
void say_hello();
void initialize_oled();
void oledAddLine(String text);
void oledSetLine(uint8_t lineNum, String text, bool inverted = false);
void oledSetLines(String l0 = "", String l1 = "", String l2 = "", String l3 = "", 
                   String l4 = "", String l5 = "", String l6 = "", String l7 = "");
void oledClear();
void updateOledDisplay();
void updateOledLine_0();
void updateOledLine_2();
void updateOledLine_4_5();
void updateOledLine_7();
String handleJson(DynamicJsonDocument& doc, const String& request_from = "none");
void initialize_rtc();
String getCurrentTime();
String getCurrentDate();
String getCurrentDateTime();
bool syncRTCFromNTP(long timeZoneOffsetSec = 3600, int daylightOffsetSec = 0);
void initialize_nfc();
void updateNfcStatus();
String getNfcStatus();
#ifdef USE_ETH
void onEvent(arduino_event_id_t event);
#endif
#ifdef USE_WIFI
void onWiFiEvent(arduino_event_id_t event);
#endif

//premenna obsahujuca globalny stav led podla readme.md
struct Stav {
  uint8_t lan;      // 0 = NO, 1 = YES, 2 = X (BOOT)
  uint8_t mqtt;     // 0 = NO, 1 = YES, 2 = X (N/A)
  uint8_t wifi;     // 0 = NO, 1 = YES, 2 = X (N/A)
};

Stav stav = {
  .lan = 2,
  .mqtt = 2,
  .wifi = 2
};

// FreeRTOS Queue pre príkazy
#define QUEUE_JSON_SIZE 2048  // 2KB pre väčšie JSON príkazy s parametrami
#define QUEUE_SOURCE_SIZE 16

struct QueueItem {
  char jsonCommand[QUEUE_JSON_SIZE];
  char source[QUEUE_SOURCE_SIZE]; // "serial", "mqtt", "api"
};

QueueHandle_t commandQueue;

// FreeRTOS Task Handles pre watchdog
TaskHandle_t serialTaskHandle = NULL;
TaskHandle_t mqttTaskHandle = NULL;
TaskHandle_t apiTaskHandle = NULL;
TaskHandle_t relayTaskHandle = NULL;
TaskHandle_t oledTaskHandle = NULL;

// Layers stack
WiFiClientSecure espClient;
PubSubClient mqtt(espClient);

//Webserver API
WebServer server(WEB_SERVER_PORT); // Nastavenie webového servera
long timeout_kontroly_api = 5000; // 5000 = 5sec -> cas, pokial budeme cakat na navrat zo servera api,

unsigned long currentMillis;       // uchovavanie aktualneho casu v loope programu
uint32_t lastReconnectAttempt = 0; // uchovanie posledneho pripojenia, pre non blocking pripajanie
/* priznak posledneho pokusu o pripojenie k brokeru
   0 posledne bolo pripojenie, alebo vypnute
   1, 2, 3 pocet poslednych neuspesnych pripojeni, po 3 nasleduje reset esp
*/
unsigned int last_connection_attempt = 0;

unsigned long dlzka_reportovania = 0; /* dlzka odosielania reportov o stave zariadenia, bude sa skracovat ako bude plynut cas, az do 0 */
unsigned long frekvencia_reportovania = 0; /* frekvencia odosielania reportov o stave zariadenia */
unsigned long last_report_millis = 0; /* timestamp posledneho reportovania, je v millis */
unsigned int report_active = 0; /* priznak o aktivnom reportovani */
unsigned long last_dtw_millis = 0; /* pomocna premenna na watchdog */
//stavy NEKONECNEHO otvorenia a zatvorenia brany, false = gateDOWN a true = GATEUP
bool gate1_status = false;
bool gate2_status = false;

// RTC modul
RTC_DS3231 rtc;
bool rtcInitialized = false;

// NFC moduly
bool nfc1_connected = false;
bool nfc2_connected = false;

/* definicia mapu konca casov vypnutia portov  -> musi zodpovedat definicii pinov
 * -1 = port je vypnuty (GATE_DOWN)
 *  0 = port je zapnuty natrvalo (nekonecne)
 * >0 = port sa vypne v case koniec[port]
 */
std::map<int, long> koniec{
    {GATE1, -1},
    {GATE2, -1}
};
std::map<int, long>::iterator itr; // definicia iteratora pre map konca casov

/* definicia mapu logických stavov pinov (pre relé moduly s optočlenmi, kde digitalRead nefunguje) */
std::map<int, int> pinStav{
    {GATE1, GATE_DOWN},
    {GATE2, GATE_DOWN}
};

Preferences preferences; /* spristupnenie flash pamate */

//minimalna dlzka otvorenia brany
//po prichode prveho prikazu bude brana minimalne tento cas otvorenia
unsigned int minimal_gate_open_time = 0; //sec

bool verbose = false; //priznak pre debug vypisy (0=zakladne, 1=vsetky debug info)

/**
 *  S E T U P
 */

void setup() {
  // inicializacia pinov
  initialize_pins();

  // Set console baud rate
  Serial.begin(115200);

  delay(500);
  Serial.println(F("Wait..."));

  // Inicializacia I2C a OLED displeja
  Wire.begin(OLED_SDA, OLED_SCL);
  initialize_oled();
  delay(2000); // Zobraz úvodní obrazovku po dobu 2 sekund
  oledClear();

  // Inicializácia RTC modulu
  initialize_rtc();

  // Inicializácia NFC modulov
  initialize_nfc();

  // Inicializačné výpisy s automatickým rolovaním
  oledAddLine("Loading config...");
  updateOledDisplay();
  delay(300);
  proceess_preferences();//nastavenie flash pamate

  say_hello(); //uvodna hlaska o vlastnej identifikacii

    #ifdef USE_WIFI
      // WiFi pripojenie
      oledAddLine("Starting WiFi...");
      updateOledDisplay();
      delay(300);
      
      String ssid = wifi_ssid;
      String password = wifi_password;
      preferences.begin("wifi", false);
      ssid = preferences.getString("ssid", wifi_ssid);
      password = preferences.getString("password", wifi_password);
      preferences.end();
      
      Serial.println(F("Starting WiFi:"));
      WiFi.onEvent(onWiFiEvent); // Registrovanie WiFi udalostí
      
      WiFi.mode(WIFI_STA);
      WiFi.setHostname(my_hostname.c_str());
      WiFi.begin(ssid.c_str(), password.c_str());
      
      Serial.println("Connecting to WiFi: " + ssid);
      oledAddLine("WiFi: " + ssid);
      updateOledDisplay();
      delay(300);
      
      // Čakanie na pripojenie - 10 sec
      oledAddLine("Waiting for IP...");
      updateOledDisplay();
      delay(300);
      unsigned long startWait = millis();
      while (WiFi.status() != WL_CONNECTED && millis() - startWait < 10000) {
        delay(100);
        Serial.print(F("."));
      }
      
      if (WiFi.status() != WL_CONNECTED) {
        Serial.println(F("\nWiFi connection timeout!"));
        oledAddLine("WiFi: TIMEOUT!");
        updateOledDisplay();
        delay(300);
      } else {
        Serial.println(F("\nWiFi connected"));
        oledAddLine("WiFi: OK");
        oledAddLine("IP: " + WiFi.localIP().toString());
        updateOledDisplay();
        delay(300);
        
        // Synchronizácia RTC času cez NTP (ak je RTC inicializovaný a je internet)
        if (rtcInitialized) {
          oledAddLine("Sync RTC from NTP...");
          updateOledDisplay();
          delay(300);
          bool ntpSuccess = syncRTCFromNTP(3600, 0); // CET timezone (UTC+1)
          if (ntpSuccess) {
            oledAddLine("RTC: Synced");
          } else {
            oledAddLine("RTC: Sync failed");
          }
          updateOledDisplay();
          delay(300);
        }
      }
  #endif

  #ifdef USE_ETH
    //Startovanie ETH
    oledAddLine("Starting ETH...");
    updateOledDisplay();
    delay(300);
    Serial.println(F("Starting eth:"));
    Network.onEvent(onEvent); // Registrovanie Ethernet udalostí

    pinMode(NRST, OUTPUT);

    digitalWrite(NRST, 0);  delay(200);
    digitalWrite(NRST, 1);  delay(200);
    digitalWrite(NRST, 0);  delay(200);
    digitalWrite(NRST, 1);  delay(150);

    if (useDHCP) {
      Serial.println(F("Pouzivam plne DHCP: "));
    } else {
      Serial.println(F("Pouzivam manualne nastavenia: "));
      // Ak niektoré hodnoty sú 0.0.0.0, použije sa DHCP len pre ne
      IPAddress config_IP = (myIPAddress == IPAddress(0, 0, 0, 0)) ? INADDR_NONE : myIPAddress;
      IPAddress config_Gateway = (myGateway == IPAddress(0, 0, 0, 0)) ? INADDR_NONE : myGateway;
      IPAddress config_Subnet = (mySubnet == IPAddress(0, 0, 0, 0)) ? INADDR_NONE : mySubnet;
      IPAddress config_PrimaryDNS = (myPrimaryDNS == IPAddress(0, 0, 0, 0)) ? INADDR_NONE : myPrimaryDNS;
      IPAddress config_SecondaryDNS = (mySecondaryDNS == IPAddress(0, 0, 0, 0)) ? INADDR_NONE : mySecondaryDNS;

      // Nastavenie statickej IP pre Ethernet
      if (!ETH.config(config_IP, config_Gateway, config_Subnet, config_PrimaryDNS, config_SecondaryDNS)) {
        Serial.println(F("Chyba pri nastavení statickej IP adresy pre Ethernet!"));
        return;
      }
    }

    delay(150);
    if (!ETH.begin()) {
      Serial.println(F("Nepodarilo sa nastartovat ETH"));
      oledAddLine("ETH: FAILED!");
      updateOledDisplay();
      delay(300);
    } else {
      Serial.println(F("ETH started"));
      oledAddLine("ETH: OK");
      updateOledDisplay();
      delay(300);
    }

    //cakanie na priradenie IP adresy - 10 sec
    oledAddLine("Waiting for IP...");
    updateOledDisplay();
    delay(300);
    unsigned long startWait = millis();
    while (!eth_connected && millis() - startWait < 10000) {
      delay(100);
      Serial.print(F("."));
    }
    if (!eth_connected) {
      Serial.println(F("\n Nemam IP adresu do 10 sec, RESTARTUJ MANUALNE!!!"));
      oledAddLine("IP: TIMEOUT!");
      updateOledDisplay();
      delay(300);
    } else {
      Serial.println(F("\n Ethernet pripojeny"));
      oledAddLine("IP: " + ETH.localIP().toString());
      updateOledDisplay();
      delay(300);
      
      // Synchronizácia RTC času cez NTP (ak je RTC inicializovaný a je internet)
      if (rtcInitialized) {
        oledAddLine("Syncing time...");
        updateOledDisplay();
        if (syncRTCFromNTP(3600, 0)) {  // Automatický DST pre strednú Európu (CET/CEST)
          oledAddLine("Time: " + getCurrentTime());
        } else {
          oledAddLine("Time sync: FAILED");
        }
        updateOledDisplay();
        delay(300);
      }
    }
  #endif

  // MQTT Broker setup
  oledAddLine("Init MQTT...");
  updateOledDisplay();
  delay(300);
  espClient.setInsecure(); //volba nepouzit certifikat
  mqtt.setServer(broker.c_str(), mqtt_port);
  mqtt.setCallback(mqttCallback);
  oledAddLine("MQTT: Ready");
  updateOledDisplay();
  delay(300);

  //nacitanie stavov brany
  oledAddLine("Loading gates...");
  updateOledDisplay();
  delay(300);
  preferences.begin("gate_status");
  gate1_status = preferences.getBool("gate1_status", gate1_status);
  gate2_status = preferences.getBool("gate2_status", gate2_status);
  preferences.end();

  //nekonecne pozapinanie relatok na zaklade flash
  if (gate1_status == true) zapni_endless(GATE1);
  if (gate2_status == true) zapni_endless(GATE2);
  
  oledAddLine("Gates: OK");
  updateOledDisplay();
  delay(300);

  //spracovanie prichadzajucej poziadavky
  server.on("/api", HTTP_GET, apiHandleGetRequest);
  server.on("/api", HTTP_POST, apiHandlePostRequest);
  server.on("/setParams", HTTP_GET, setParams); //nastavi parameter z nastavenia.h
  server.on("/getParams", HTTP_GET, getParams); // ziska vsetky parametre z nastavenia.h

  server.begin();
  Serial.println("Web server started on port " + String(WEB_SERVER_PORT));
  oledAddLine("Web server: OK");
  updateOledDisplay();
  delay(300);

  /* Nastavenie watchdogu */
  Serial.println(F("Configuring WDT..."));
  oledAddLine("Configuring WDT...");
  updateOledDisplay();
  delay(300);
  esp_task_wdt_config_t twdt_config = {
    .timeout_ms = WDT_TIMEOUT,
    .idle_core_mask = (1 << 0) | (1 << 1),    // nastavenie jadra 0 aj jadra 1 na monitoring WDT
    .trigger_panic = true, //zapnutie panic vypisu v pripade nastatia WDT
  };
  esp_task_wdt_deinit();// Deinicializujeme TWDT, ak je už inicializovaný, aby sme ho mohli nakonfigurovať nanovo
  ESP_ERROR_CHECK(esp_task_wdt_init(&twdt_config));
  ESP_ERROR_CHECK(esp_task_wdt_add(NULL)); // pridanie Arduino loop task (aktuálny task)
  printf("TWDT initialized\n");
  oledAddLine("WDT: Initialized");
  updateOledDisplay();
  delay(300);
  last_dtw_millis = millis(); //pociatocne nastavenie casovacia na wdt

  // ========================================
  // FreeRTOS SETUP
  // ========================================
  
  // Vytvorenie FreeRTOS command queue
  commandQueue = xQueueCreate(10, sizeof(QueueItem));
  if (commandQueue == NULL) Serial.println(F("Failed to create command queue!"));
  else Serial.println(F("Command queue created successfully"));
  
  // Vytvorenie FreeRTOS taskov a registrácia do watchdogu
  oledAddLine("Starting tasks...");
  updateOledDisplay();
  delay(300);
  
  // Vytvorenie taskov a OKAMŽITÁ registrácia do WDT (pred začatím behu)
  xTaskCreate(serialTask,    "Serial",    6144, NULL, 1, &serialTaskHandle);
  if (serialTaskHandle != NULL) esp_task_wdt_add(serialTaskHandle);
  
  xTaskCreate(mqttTask,      "MQTT",      8192, NULL, 1, &mqttTaskHandle);
  if (mqttTaskHandle != NULL) esp_task_wdt_add(mqttTaskHandle);
  
  xTaskCreate(apiTask,       "API",      20480, NULL, 1, &apiTaskHandle);
  if (apiTaskHandle != NULL) esp_task_wdt_add(apiTaskHandle);
  
  xTaskCreate(relayTask,     "Relay",    20480, NULL, 2, &relayTaskHandle);
  if (relayTaskHandle != NULL) esp_task_wdt_add(relayTaskHandle);
  
  xTaskCreate(oledTask,      "OLED",      4096, NULL, 1, &oledTaskHandle);
  if (oledTaskHandle != NULL) esp_task_wdt_add(oledTaskHandle);
  
  Serial.println(F("All tasks registered to WDT"));

  oledClear();
  oledSetLine(0,"System ready!");
  delay(1000); // Zobraz "System ready" 1 sekund
  esp_task_wdt_reset();
}

void loop() {
  // Prázdny loop - FreeRTOS scheduler prevezme kontrolu
  // Všetky tasky (serial, mqtt, api, relay, oled) resetujú watchdog samostatne
  esp_task_wdt_reset(); // Reset watchdog pre loopTask
  vTaskDelay(pdMS_TO_TICKS(15000)); // 15 sekúnd - backup kontrola, všetky tasky sa resetujú častejšie (50-100ms)
} // end loop
