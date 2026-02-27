#ifdef USE_ETH
// Funkcia pre spracovanie Ethernet udalostí
void onEvent(arduino_event_id_t event) {
  switch (event) {
    case ARDUINO_EVENT_ETH_START:
      Serial.println(F("ETH Started"));
      ETH.setHostname(my_hostname.c_str());
      break;
    case ARDUINO_EVENT_ETH_CONNECTED: Serial.println(F("ETH Connected")); break;
    case ARDUINO_EVENT_ETH_GOT_IP:
      Serial.println(F("ETH Got IP"));
      Serial.println(ETH);
      eth_connected = true;
      stav.lan = 1;        // LAN OK
      break;
    case ARDUINO_EVENT_ETH_LOST_IP:
      Serial.println(F("ETH Lost IP"));
      eth_connected = false;
      stav.lan = 0;        // LAN DOWN
      break;
    case ARDUINO_EVENT_ETH_DISCONNECTED:
      Serial.println(F("ETH Disconnected"));
      eth_connected = false;
      stav.lan = 0;        // LAN DOWN
      break;
    case ARDUINO_EVENT_ETH_STOP:
      Serial.println(F("ETH Stopped"));
      eth_connected = false;
      stav.lan = 0;        // LAN DOWN
      break;
    default: break;
  }
}
#endif
