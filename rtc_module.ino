/**
*               RTC Module Support
*               CCSIPRO™
*               DS3231 RTC Module
**/

/**
 * Inicializácia RTC modulu
 */
void initialize_rtc() {
  Serial.println(F("Initializing RTC module..."));
  
  // Nastavenie POSIX časovej zóny s automatickým DST (aj pre offline režim)
  // CET-1CEST,M3.5.0,M10.5.0/3 = stredná Európa s automatickým letným/zimným časom
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  Serial.println(F("Timezone set to CET/CEST with automatic DST"));
  
  // Inicializácia RTC (I2C už je inicializované z OLED)
  if (!rtc.begin()) {
    Serial.println(F("ERROR: RTC not found! Check I2C connections."));
    oledAddLine("RTC: NOT FOUND!");
    rtcInitialized = false;
    return;
  }
  
  rtcInitialized = true;
  Serial.println(F("RTC initialized successfully"));
  oledAddLine("RTC: OK");
  
  // Kontrola či RTC stratilo napájanie
  if (rtc.lostPower()) {
    Serial.println(F("RTC lost power, time may be incorrect!"));
    oledAddLine("RTC: Lost power!");
    // Nenastavujeme čas automaticky, užívateľ to musí spraviť cez JSON príkaz
  }
  
  // Synchronizuj systémový čas s RTC (aby fungovali DST pravidlá)
  DateTime now = rtc.now();
  struct timeval tv = { .tv_sec = (time_t)now.unixtime(), .tv_usec = 0 };
  settimeofday(&tv, NULL);
  
  // Výpis aktuálneho času
  Serial.print(F("Current RTC time: "));
  Serial.print(now.year(), DEC);
  Serial.print(F("/"));
  Serial.print(now.month(), DEC);
  Serial.print(F("/"));
  Serial.print(now.day(), DEC);
  Serial.print(F(" "));
  Serial.print(now.hour(), DEC);
  Serial.print(F(":"));
  Serial.print(now.minute(), DEC);
  Serial.print(F(":"));
  Serial.println(now.second(), DEC);
  
  updateOledDisplay();
  delay(300);
}

/**
 * Získanie aktuálneho času vo formáte HH:MM:SS
 * Automaticky aplikuje DST pravidlá (letný/zimný čas)
 */
String getCurrentTime() {
  if (!rtcInitialized) {
    return "--:--:--";
  }
  
  // Synchronizuj systémový čas s RTC pred čítaním
  DateTime rtcNow = rtc.now();
  struct timeval tv = { .tv_sec = (time_t)rtcNow.unixtime(), .tv_usec = 0 };
  settimeofday(&tv, NULL);
  
  // Získaj lokálny čas s aplikovanými DST pravidlami
  struct tm timeinfo;
  time_t now = time(nullptr);
  localtime_r(&now, &timeinfo);
  
  String timeStr = "";
  if (timeinfo.tm_hour < 10) timeStr += "0";
  timeStr += String(timeinfo.tm_hour) + ":";
  if (timeinfo.tm_min < 10) timeStr += "0";
  timeStr += String(timeinfo.tm_min) + ":";
  if (timeinfo.tm_sec < 10) timeStr += "0";
  timeStr += String(timeinfo.tm_sec);
  
  return timeStr;
}

/**
 * Získanie aktuálneho dátumu vo formáte YYYY-MM-DD
 */
String getCurrentDate() {
  if (!rtcInitialized) {
    return "----------";
  }
  
  // Synchronizuj systémový čas s RTC pred čítaním
  DateTime rtcNow = rtc.now();
  struct timeval tv = { .tv_sec = (time_t)rtcNow.unixtime(), .tv_usec = 0 };
  settimeofday(&tv, NULL);
  
  // Získaj lokálny čas s aplikovanými DST pravidlami
  struct tm timeinfo;
  time_t now = time(nullptr);
  localtime_r(&now, &timeinfo);
  
  String dateStr = String(timeinfo.tm_year + 1900) + "-";
  if (timeinfo.tm_mon + 1 < 10) dateStr += "0";
  dateStr += String(timeinfo.tm_mon + 1) + "-";
  if (timeinfo.tm_mday < 10) dateStr += "0";
  dateStr += String(timeinfo.tm_mday);
  
  return dateStr;
}

/**
 * Získanie aktuálneho dátumu a času vo formáte ISO 8601: YYYY-MM-DDTHH:MM:SS
 * Automaticky aplikuje DST pravidlá (letný/zimný čas)
 */
String getCurrentDateTime() {
  if (!rtcInitialized) {
    return "----------T--:--:--";
  }
  
  // Synchronizuj systémový čas s RTC pred čítaním
  DateTime rtcNow = rtc.now();
  struct timeval tv = { .tv_sec = (time_t)rtcNow.unixtime(), .tv_usec = 0 };
  settimeofday(&tv, NULL);
  
  // Získaj lokálny čas s aplikovanými DST pravidlami
  struct tm timeinfo;
  time_t now = time(nullptr);
  localtime_r(&now, &timeinfo);
  
  String dateTimeStr = String(timeinfo.tm_year + 1900) + "-";
  if (timeinfo.tm_mon + 1 < 10) dateTimeStr += "0";
  dateTimeStr += String(timeinfo.tm_mon + 1) + "-";
  if (timeinfo.tm_mday < 10) dateTimeStr += "0";
  dateTimeStr += String(timeinfo.tm_mday) + "T";
  if (timeinfo.tm_hour < 10) dateTimeStr += "0";
  dateTimeStr += String(timeinfo.tm_hour) + ":";
  if (timeinfo.tm_min < 10) dateTimeStr += "0";
  dateTimeStr += String(timeinfo.tm_min) + ":";
  if (timeinfo.tm_sec < 10) dateTimeStr += "0";
  dateTimeStr += String(timeinfo.tm_sec);
  
  return dateTimeStr;
}

/**
 * Získanie Unix timestamp (sekundy od 1.1.1970)
 */
unsigned long getCurrentTimestamp() {
  if (!rtcInitialized) {
    return 0;
  }
  
  DateTime now = rtc.now();
  return now.unixtime();
}

/**
 * Nastavenie času z ISO 8601 formátu: YYYY-MM-DDTHH:MM:SS
 * alebo zo samostatných parametrov
 */
bool setRTCTime(int year, int month, int day, int hour, int minute, int second) {
  if (!rtcInitialized) {
    Serial.println(F("ERROR: RTC not initialized!"));
    return false;
  }
  
  // Validácia parametrov
  if (year < 2000 || year > 2099) {
    Serial.println(F("ERROR: Invalid year (must be 2000-2099)"));
    return false;
  }
  if (month < 1 || month > 12) {
    Serial.println(F("ERROR: Invalid month (must be 1-12)"));
    return false;
  }
  if (day < 1 || day > 31) {
    Serial.println(F("ERROR: Invalid day (must be 1-31)"));
    return false;
  }
  if (hour < 0 || hour > 23) {
    Serial.println(F("ERROR: Invalid hour (must be 0-23)"));
    return false;
  }
  if (minute < 0 || minute > 59) {
    Serial.println(F("ERROR: Invalid minute (must be 0-59)"));
    return false;
  }
  if (second < 0 || second > 59) {
    Serial.println(F("ERROR: Invalid second (must be 0-59)"));
    return false;
  }
  
  // Nastavenie času do RTC
  rtc.adjust(DateTime(year, month, day, hour, minute, second));
  
  // Synchronizuj aj systémový čas (pre DST pravidlá)
  DateTime now = rtc.now();
  struct timeval tv = { .tv_sec = (time_t)now.unixtime(), .tv_usec = 0 };
  settimeofday(&tv, NULL);
  
  Serial.print(F("RTC time set to: "));
  Serial.print(year);
  Serial.print(F("-"));
  Serial.print(month);
  Serial.print(F("-"));
  Serial.print(day);
  Serial.print(F(" "));
  Serial.print(hour);
  Serial.print(F(":"));
  Serial.print(minute);
  Serial.print(F(":"));
  Serial.println(second);
  
  return true;
}

/**
 * Nastavenie času z Unix timestamp (sekundy od 1.1.1970)
 */
bool setRTCTimeFromTimestamp(unsigned long timestamp) {
  if (!rtcInitialized) {
    Serial.println(F("ERROR: RTC not initialized!"));
    return false;
  }
  
  rtc.adjust(DateTime(timestamp));
  
  Serial.print(F("RTC time set from timestamp: "));
  Serial.println(timestamp);
  
  return true;
}

/**
 * Získanie teploty z RTC modulu (DS3231 má vstavaný teplotný senzor)
 */
float getRTCTemperature() {
  if (!rtcInitialized) {
    return 0.0;
  }
  
  return rtc.getTemperature();
}

/**
 * Synchronizácia RTC času cez NTP (vyžaduje internetové pripojenie)
 * Automaticky aplikuje pravidlá letného/zimného času pre strednú Európu
 * @param timeZoneOffsetSec - ignorované (ponechané kvôli kompatibilite)
 * @param daylightOffsetSec - ignorované (ponechané kvôli kompatibilite)
 * @return true ak sa synchronizácia podarila, false ak nie
 */
bool syncRTCFromNTP(long timeZoneOffsetSec, int daylightOffsetSec) {
  if (!rtcInitialized) {
    Serial.println(F("ERROR: RTC not initialized!"));
    return false;
  }
  
  Serial.println(F("Synchronizing RTC from NTP..."));
  
  // Konfigurácia NTP servera - BEZ offset parametrov aby sa použilo TZ nastavenie
  // TZ premenná (CET-1CEST) je už nastavená v initialize_rtc()
  configTime(timeZoneOffsetSec, daylightOffsetSec, "pool.ntp.org", "time.nist.gov");
  
  // Počkaj na synchronizáciu (max 10 sekúnd)
  struct tm timeinfo;
  int retries = 0;
  while (!getLocalTime(&timeinfo) && retries < 20) {
    delay(500);
    retries++;
    Serial.print(F("."));
  }
  Serial.println();
  
  if (retries >= 20) {
    Serial.println(F("ERROR: Failed to obtain time from NTP"));
    return false;
  }
  
  // Získaj unix timestamp (už obsahuje timezone offset z getLocalTime)
  time_t now;
  time(&now);
  
  // Nastavenie RTC z unix timestamp
  rtc.adjust(DateTime((uint32_t)now));
  
  // Synchronizuj aj systémový čas
  struct timeval tv = { .tv_sec = now, .tv_usec = 0 };
  settimeofday(&tv, NULL);
  
  Serial.println(F("RTC successfully synchronized from NTP!"));
  Serial.print(F("Current time: "));
  Serial.println(getCurrentDateTime());
  
  return true;
}
