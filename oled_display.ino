/**
*               OLED Display Support
*               CCSIPRO™
*               SSD1306 128x64 OLED Display
**/

Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET);

bool oledInitialized = false;
volatile bool oled_changed = false; // Príznak zmeny obsahu displeja

// Dátová štruktúra pre OLED displej (8 riadkov)
struct OledData {
  String lines[8];     // 8 riadkov textu (max 21 znakov na riadok)
  bool inverted[8];    // Príznak pre invertované zobrazenie riadku
};

OledData oledData;
SemaphoreHandle_t oledMutex = NULL;

/**
 * Inicializacia OLED displeja
 */
void initialize_oled() {
  Serial.println(F("Initializing OLED display..."));
  
  // Vytvorenie semaforu pre ochranu oledData
  oledMutex = xSemaphoreCreateMutex();
  if (oledMutex == NULL) {
    Serial.println(F("OLED: Failed to create mutex!"));
    oledInitialized = false;
    return;
  }
  
  // Inicializacia riadkov
  for (int i = 0; i < 8; i++) {
    oledData.lines[i] = "";
    oledData.inverted[i] = false;
  }
  
  // SSD1306_SWITCHCAPVCC = generate display voltage from 3.3V internally
  if(!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println(F("OLED: Initialization FAILED!"));
    oledInitialized = false;
    return;
  }
  
  oledInitialized = true;
  Serial.println(F("OLED: Initialized successfully"));
  
  // Zobraz uvodnu obrazovku
  oledSetLine(0, "Riadiaca Jednotka");
  oledSetLine(1, "CCSIPRO");
  oledSetLine(3, "Ver: " + version);
  oledSetLine(5, "Booting...");
  
  // oledSetLine() uz nastavil oled_changed = true, zobraz to HNED
  updateOledDisplay();

}

/**
 * Pridanie nového riadku na koniec displeja s automatickým rolovaním
 * Posunie všetky riadky hore a nový text pridá na koniec
 * @param text - text na zobrazenie (max 21 znakov)
 */
void oledAddLine(String text) {
  if (oledMutex != NULL) {
    if (xSemaphoreTake(oledMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
      // Posun všetky riadky hore o 1
      for (int i = 0; i < 7; i++) {
        oledData.lines[i] = oledData.lines[i + 1];
      }
      
      // Skráť text ak je príliš dlhý (max 21 znakov)
      String newText;
      if (text.length() > 21) {
        newText = text.substring(0, 21);
      } else {
        newText = text;
      }
      
      // Pridaj nový text na posledný riadok
      oledData.lines[7] = newText;
      oled_changed = true;
      
      xSemaphoreGive(oledMutex);
    }
  }
}

/**
 * Nastavenie jedného riadku displeja (thread-safe)
 * @param lineNum - číslo riadku (0-7)
 * @param text - text na zobrazenie (max 21 znakov)
 * @param inverted - invertované zobrazenie (biele pozadie, čierny text)
 */
void oledSetLine(uint8_t lineNum, String text, bool inverted) {
  if (lineNum > 7) return; // Mimo rozsahu
  
  if (oledMutex != NULL) {
    if (xSemaphoreTake(oledMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
      // Skráť text ak je príliš dlhý (max 21 znakov)
      String newText;
      if (text.length() > 21) {
        newText = text.substring(0, 21);
      } else {
        newText = text;
      }
      
      // Nastav flag len ak sa obsah zmenil alebo sa zmenilo invertovanie
      if (oledData.lines[lineNum] != newText || oledData.inverted[lineNum] != inverted) {
        oledData.lines[lineNum] = newText;
        oledData.inverted[lineNum] = inverted;
        oled_changed = true;
      }
      
      xSemaphoreGive(oledMutex);
    }
  }
}

/**
 * Vyčistenie celého displeja (všetky riadky)
 */
void oledClear() {
  if (oledMutex != NULL) {
    if (xSemaphoreTake(oledMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
      bool changed = false;
      for (int i = 0; i < 8; i++) {
        if (oledData.lines[i] != "") {
          oledData.lines[i] = "";
          changed = true;
        }
      }
      if (changed) {
        oled_changed = true;
      }
      xSemaphoreGive(oledMutex);
    }
  }
}

/**
 * Aktualizacia OLED displeja so stavom zariadenia
 * Táto funkcia LEN zobrazuje obsah oledData štruktúry
 */
void updateOledDisplay() {
  if (!oledInitialized) {
    return; // Displej nie je inicializovany
  }
  
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  
  // Prečítaj a zobraz všetky riadky (thread-safe)
  if (oledMutex != NULL) {
    if (xSemaphoreTake(oledMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
      for (int i = 0; i < 8; i++) {
        if (oledData.inverted[i]) {
          // Invertovaný riadok - biely obdĺžnik s čiernym textom
          int16_t x1, y1;
          uint16_t w, h;
          display.getTextBounds(oledData.lines[i], 0, i * 8, &x1, &y1, &w, &h);
          display.fillRect(0, i * 8, OLED_WIDTH, 8, SSD1306_WHITE);
          display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
          display.println(oledData.lines[i]);
          display.setTextColor(SSD1306_WHITE); // Vráť späť normálnu farbu
        } else {
          // Normálny riadok
          display.println(oledData.lines[i]);
        }
      }
      xSemaphoreGive(oledMutex);
    }
  }
  
  display.display();
  oled_changed = false; // Reset flag po zobrazení
}

/**
 * Pomocná funkcia na formátovanie uptime
 */
String getUptimeString() {
  unsigned long uptimeSeconds = millis() / 1000;
  unsigned long hours = uptimeSeconds / 3600;
  unsigned long minutes = (uptimeSeconds % 3600) / 60;
  unsigned long seconds = uptimeSeconds % 60;
  
  String uptime = "UP: ";
  if (hours < 10) uptime += "0";
  uptime += String(hours) + ":";
  if (minutes < 10) uptime += "0";
  uptime += String(minutes) + ":";
  if (seconds < 10) uptime += "0";
  uptime += String(seconds);
  
  return uptime;
}

/**
 * Aktualizácia status riadku (riadok 0) - vola sa kazdu 1sec
 * Strieda medzi časom a dátumom: 5 sekúnd čas, 2 sekundy dátum
 * Formát čas: "12:34:56 LAN:1MQTT:0" alebo "12:34:56 WiFi:1MQTT:0"
 * Formát dátum: "24.02.2026 LAN:1MQTT:0" alebo "24.02.2026 WiFi:1MQTT:0"
 */
void updateOledLine_0() {
  static uint8_t displayCycle = 0; // 0-6: 0-4 = čas (5 sec), 5-6 = dátum (2 sec)
  
  String statusLine;
  
  // Strieda medzi časom (5 sec) a dátumom (2 sec)
  if (displayCycle < 5) {
    // Zobraz čas
    statusLine = getCurrentTime();  // "12:34:56" (8 znakov)
  } else {
    // Zobraz dátum v formáte DD.MM.YY
    String dateISO = getCurrentDate();  // "YYYY-MM-DD"
    if (dateISO.length() == 10) {
      statusLine = dateISO.substring(8, 10); // DD
      statusLine += ".";
      statusLine += dateISO.substring(5, 7);  // MM
      statusLine += ".";
      statusLine += dateISO.substring(0, 2);  // YY
    } else {
      statusLine = dateISO; // Fallback
    }
  }
  
  // Pripoj status siete a MQTT
  #ifdef USE_ETH
  statusLine += " LAN:";                 // +5 znakov
  statusLine += (stav.lan == 2) ? "X" : String(stav.lan);
  #elif defined(USE_WIFI)
  statusLine += "WiFi:";                // +6 znakov
  statusLine += (stav.wifi == 2) ? "X" : String(stav.wifi);
  #else
  statusLine += " NET:X";                // +6 znakov
  #endif
  
  statusLine += " MQTT:";                 // +5 znakov (bez medzery)
  statusLine += (stav.mqtt == 2) ? "X" : String(stav.mqtt);
  
  oledSetLine(0, statusLine);
  
  // Aktualizuj cyklus pre ďalšie volanie
  displayCycle++;
  if (displayCycle >= 7) displayCycle = 0; // Reset po 7 sekundách (5+2)
}

/**
 * Aktualizácia riadku s relátkami (riadok 2)
 * Formát: "RELE1:OFF RELE2:ON"
 */
void updateOledLine_2() {
  String relayLine = "RELE1:";           // 6 znakov
  relayLine += (pinStav[GATE1] == GATE_UP) ? "ON " : "OFF";  // +3 znaky (spolu 9/10)
  relayLine += " RELE2:";                // +7 znakov (spolu 16/17)
  relayLine += (pinStav[GATE2] == GATE_UP) ? "ON" : "OFF";   // +2/3 znaky (spolu 18-20)
  
  // Invertuj riadok ak je aspoň jedno relátko zapnuté
  bool isAnyRelayOn = (pinStav[GATE1] == GATE_UP) || (pinStav[GATE2] == GATE_UP);
  oledSetLine(2, relayLine, isAnyRelayOn);
}

/**
 * Aktualizácia riadkov s NFC čítačkami (riadky 4 a 5)
 * Formát: "NFC1:Ready" alebo "NFC1:Disconnected"
 */
void updateOledLine_4_5() {
  String nfc1Line = "NFC1:";
  nfc1Line += nfc1_connected ? "Ready" : "Disconnected";
  oledSetLine(4, nfc1Line);
  
  String nfc2Line = "NFC2:";
  nfc2Line += nfc2_connected ? "Ready" : "Disconnected";
  oledSetLine(5, nfc2Line);
}

/**
 * Aktualizácia riadku s IP adresou (riadok 7)
 * Formát: "IP:192.168.1.100" alebo "IP: none"
 */
void updateOledLine_7() {
  String ipLine = "IP:";
  #ifdef USE_ETH
  if (eth_connected && ETH.localIP() != IPAddress(0, 0, 0, 0)) {
    ipLine += ETH.localIP().toString();
  } else {
    ipLine += " none";
  }
  #elif defined(USE_WIFI)
  if (wifi_connected && WiFi.localIP() != IPAddress(0, 0, 0, 0)) {
    ipLine += WiFi.localIP().toString();
  } else {
    ipLine += " none";
  }
  #else
  ipLine += " none";
  #endif
  oledSetLine(7, ipLine);
}

//==================================================================
// oledTask - Periodická aktualizácia OLED displeja
//==================================================================
void oledTask(void* parameter) {
  // Pockaj kym sa inicializuje eth a ostatne
  vTaskDelay(pdMS_TO_TICKS(3000)); // 3 sekundy
  
  unsigned long lastStatusUpdate = 0;
  unsigned long lastNfcUpdate = 0;
  
  while (true) {
    // Aktualizuj 0 riadok každú sekundu (strieda čas/dátum) a IP adresu
    if (millis() - lastStatusUpdate >= 1000) {
      updateOledLine_0();  // Strieda medzi časom (5s) a dátumom (2s)
      updateOledLine_7();  // Aktualizuj aj IP adresu
      lastStatusUpdate = millis();
    }
    
    // Aktualizuj NFC stav každých 5 sekúnd (I2C operácie sú pomalé)
    if (millis() - lastNfcUpdate >= 5000) {
      updateNfcStatus();     // I2C kontrola pripojenia (20-30ms)
      updateOledLine_4_5();  // Aktualizuj displej
      lastNfcUpdate = millis();
    }
    
    updateOledLine_2();  // Aktualizuj aj stav relátok

    // Zobraz na displeji LEN ak sa obsah zmenil
    if (oled_changed) {
      updateOledDisplay();
    }
    
    esp_task_wdt_reset(); // Reset watchdog pre oledTask
    vTaskDelay(pdMS_TO_TICKS(150)); // Kontroluj zmeny každých 150ms
  }
}
