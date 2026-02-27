#ifdef USE_WIFI
// Funkcia pre spracovanie WiFi udalostí
void onWiFiEvent(arduino_event_id_t event) {
  switch (event) {
    case ARDUINO_EVENT_WIFI_STA_START:
      Serial.println(F("WiFi Started"));
      WiFi.setHostname(my_hostname.c_str());
      break;
    case ARDUINO_EVENT_WIFI_STA_CONNECTED:
      Serial.println(F("WiFi Connected to AP"));
      break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      Serial.println(F("WiFi Got IP"));
      Serial.print(F("IP Address: "));
      Serial.println(WiFi.localIP());
      wifi_connected = true;
      stav.wifi = 1;        // WiFi OK
      break;
    case ARDUINO_EVENT_WIFI_STA_LOST_IP:
      Serial.println(F("WiFi Lost IP"));
      wifi_connected = false;
      stav.wifi = 0;        // WiFi DOWN
      break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
      Serial.println(F("WiFi Disconnected from AP"));
      wifi_connected = false;
      stav.wifi = 0;        // WiFi DOWN
      break;
    case ARDUINO_EVENT_WIFI_STA_STOP:
      Serial.println(F("WiFi Stopped"));
      wifi_connected = false;
      stav.wifi = 0;        // WiFi DOWN
      break;
    default: break;
  }
}
#endif
