/**
*               NFC Module Support (PN532)
*               CCSIPRO™
*               2x PN532 cez TCA9548A I2C Multiplexer
**/

// Globálne premenné nfc1_connected a nfc2_connected sú definované v RJ-2xPN532-2xRELE.ino

/**
 * Výber kanála na TCA9548A multiplexeri
 * @param channel - číslo kanála (0-7)
 */
void tcaSelect(uint8_t channel) {
  if (channel > 7) return;
  
  Wire.beginTransmission(TCA9548A_ADDRESS);
  Wire.write(1 << channel);  // Vyber kanál (0x01, 0x02, 0x04, 0x08, ...)
  Wire.endTransmission();
}

/**
 * Zatvorenie všetkých kanálov na TCA9548A
 */
void tcaDisable() {
  Wire.beginTransmission(TCA9548A_ADDRESS);
  Wire.write(0);  // Všetky kanály vypnuté
  Wire.endTransmission();
}

/**
 * Kontrola či je TCA9548A multiplexer pripojený
 * @return true ak je pripojený, false ak nie
 */
bool tcaIsConnected() {
  Wire.beginTransmission(TCA9548A_ADDRESS);
  return (Wire.endTransmission() == 0);
}

/**
 * Kontrola či je PN532 pripojený na danom kanáli multiplexera
 * @param channel - číslo kanála (0-7)
 * @return true ak je PN532 nájdený, false ak nie
 */
bool pn532IsConnected(uint8_t channel) {
  tcaSelect(channel);
  delay(10);  // Krátke čakanie na prepnutie kanála
  
  Wire.beginTransmission(PN532_I2C_ADDRESS);
  bool connected = (Wire.endTransmission() == 0);
  
  tcaDisable();  // Zatvor kanál
  return connected;
}

/**
 * Sken všetkých I2C zariadení na danom kanáli multiplexera
 * Pre debug účely
 * @param channel - číslo kanála (0-7)
 */
void tcaScanChannel(uint8_t channel) {
  tcaSelect(channel);
  delay(10);
  
  Serial.print("TCA Channel ");
  Serial.print(channel);
  Serial.print(": ");
  
  bool found = false;
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.print("0x");
      Serial.print(addr, HEX);
      Serial.print(" ");
      found = true;
    }
  }
  
  if (!found) {
    Serial.print("No devices");
  }
  Serial.println();
  
  tcaDisable();
}

/**
 * Aktualizácia stavu NFC čítačiek
 * Kontrola pripojenia oboch PN532 modulov
 */
void updateNfcStatus() {
  // Kontrola NFC1
  nfc1_connected = pn532IsConnected(PN532_CHANNEL_1);
  
  // Kontrola NFC2
  nfc2_connected = pn532IsConnected(PN532_CHANNEL_2);
}

/**
 * Získanie stavu NFC čítačiek ako string
 */
String getNfcStatus() {
  String status = "{\"nfc1\":";
  status += nfc1_connected ? "\"connected\"" : "\"disconnected\"";
  status += ",\"nfc2\":";
  status += nfc2_connected ? "\"connected\"" : "\"disconnected\"";
  status += "}";
  return status;
}

/**
 * Inicializácia NFC modulov
 */
void initialize_nfc() {
  Serial.println("Initializing NFC modules...");
  
  // Kontrola TCA9548A multiplexera
  if (!tcaIsConnected()) {
    Serial.println("ERROR: TCA9548A multiplexer not found!");
    oledAddLine("MUX: NOT FOUND!");
    nfc1_connected = false;
    nfc2_connected = false;
    return;
  }
  
  Serial.println("TCA9548A multiplexer found");
  oledAddLine("MUX: OK");
  updateOledDisplay();
  delay(300);
  
  // Kontrola PN532 #1
  if (pn532IsConnected(PN532_CHANNEL_1)) {
    Serial.print("NFC1: Found on channel ");
    Serial.println(PN532_CHANNEL_1);
    oledAddLine("NFC1: OK");
    nfc1_connected = true;
  } else {
    Serial.print("NFC1: NOT FOUND on channel ");
    Serial.println(PN532_CHANNEL_1);
    oledAddLine("NFC1: NOT FOUND!");
    nfc1_connected = false;
  }
  updateOledDisplay();
  delay(300);
  
  // Kontrola PN532 #2
  if (pn532IsConnected(PN532_CHANNEL_2)) {
    Serial.print("NFC2: Found on channel ");
    Serial.println(PN532_CHANNEL_2);
    oledAddLine("NFC2: OK");
    nfc2_connected = true;
  } else {
    Serial.print("NFC2: NOT FOUND on channel ");
    Serial.println(PN532_CHANNEL_2);
    oledAddLine("NFC2: NOT FOUND!");
    nfc2_connected = false;
  }
  updateOledDisplay();
  delay(300);
  
  // Debug - sken všetkých kanálov
  if (!nfc1_connected || !nfc2_connected) {
    Serial.println("Scanning all TCA9548A channels:");
    for (uint8_t ch = 0; ch < 8; ch++) {
      tcaScanChannel(ch);
    }
  }
}
