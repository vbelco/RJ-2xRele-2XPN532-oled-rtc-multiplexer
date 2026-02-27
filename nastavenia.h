/**
*               Riadiaca jednotka
*               CCSIPRO™
**/
#ifndef nastavenia_h
#define nastavenia_h

//#define USE_ETH
#define USE_WIFI
//#define USE_SIM


// MQTT details
String broker = "dev4.ccsipro.sk";
unsigned int mqtt_port = 8883; /* port na pripajanie */
String mqtt_username = "prototip";
String mqtt_password = "Rff5Gggs899";
unsigned int is_mqtt_allowed = 0; //priznak, ci je realizovane pripojenie cez mqtt

#ifdef USE_WIFI
// WiFi configuration (default values, can be changed via preferences)
String wifi_ssid = "default_ssid"; // bude ulozene v preferences, nastavitelne cez JSON prikazy getflash/setflash
String wifi_password = "default_password"; // bude ulozene v preferences, nastavitelne cez JSON prikazy getflash/setflash
#endif

//zakladna vlastna identifikacia
String my_hostname = "esp32-access-relay";
String version   = "1.0.0"; //verzia jadra 3.3.7
String uuid = ""; //ak je prazdna vygeneruje sa a ulozi sa do Flash, tato sa neda nastavit cez preferences ani tam nieje ulozena!

//Ak IP adresa je myIPAddress(0, 0, 0, 0) bude nahradena pridelenou zo siete inac ip adresa bude zadana statisky. Ostatne parametre budu z dhcp 
bool useDHCP = true;  // true = DHCP, false = manuálne nastavenie

IPAddress myIPAddress(10, 16, 41, 100);   
IPAddress myGateway(10, 16, 41, 1);      // Brána (zvyčajne router)
IPAddress mySubnet(255, 255, 255, 0);    // Maska podsiete
IPAddress myPrimaryDNS(8, 8, 8, 8);      // Primárny DNS (napr. Google DNS)
IPAddress mySecondaryDNS(1, 1, 1, 1);    // Sekundárny DNS (voliteľné)

String nazov_clienta = "system/vbelco/eth-liligo-2r"; /* identifikacia clienta do sluzby mqtt  */
String nazov_prijimacieho_kanala = nazov_clienta; /*nazov kanala na ktorom budeme pocuvat*/
String nazov_odosielacieho_kanala = "res/"+nazov_clienta; //*nazov kanala do ktoreho odpovedame*/
String nazov_lwt = "lwt"; /*nazov kanala kde sa posiela last will sprava*/
String nazov_online = "online"; /*nazov kanala kde sazariadenie prihlasi ked sa pripoji na broker*/

//40 seconds WDT
#define WDT_TIMEOUT 40000 //hodnota je v ms

//nastavenie web servera na ktorom bude pocuvat esp32
#define WEB_SERVER_PORT 9090 //port na ktorom pocuva esp32 api server

/*nastavenie stavu relatok*/
#define GATE_UP HIGH
#define GATE_DOWN LOW

/* definicie pinov na branach MUSIA BYT definovane 2 */
#define GATE1 4 //rele 
#define GATE2 15 //rele

/** nastavenie OLED displeja */
#define OLED_WIDTH 128
#define OLED_HEIGHT 64
#define OLED_RESET -1 // Reset pin (alebo -1 ak nema)
#define OLED_ADDRESS 0x3C // I2C adresa OLED displeja
#define OLED_SDA 32  // I2C SDA pin
#define OLED_SCL 33  // I2C SCL pin

/** nastavenie TCA9548A I2C Multiplexer */
#define TCA9548A_ADDRESS 0x70  // I2C adresa multiplexera

/** nastavenie PN532 NFC čítačiek */
#define PN532_I2C_ADDRESS 0x24  // I2C adresa PN532
#define PN532_CHANNEL_1 0       // Kanál na TCA9548A pre NFC1
#define PN532_CHANNEL_2 1       // Kanál na TCA9548A pre NFC2

#endif
