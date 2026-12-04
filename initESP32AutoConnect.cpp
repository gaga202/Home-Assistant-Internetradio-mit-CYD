/**
 * Datei        initESP32AutoConnect.cpp
 *
 * Zweck        Stellt die WLAN-Verbindung her. Sind keine (gültigen)
 *              Zugangsdaten gespeichert, startet ein Access Point
 *              "AutoConnectAP", über den sie unter 192.168.4.1 eingegeben
 *              werden. Die Funktion kehrt erst zurück, wenn das WLAN steht.
 */
#include "ESP32AutoConnect.h"

void initESP32AutoConnect(AsyncWebServer &webServer, Preferences &prefs, const char hostname[])
{
  ESP32AutoConnect ac(webServer, prefs, hostname);
  // ac.clearCredentials();   // einkommentieren, um gespeicherte WLAN-Daten zu löschen
  ac.autoConnect();
}
