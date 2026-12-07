/**
 * Datei        WebConfig.h
 *
 * Zweck        Konfigurationsseite des Radios im Heimnetz (http://<IP>/):
 *              - 10 Senderspeicher bearbeiten und direkt abspielen
 *              - MQTT-Zugang und Gerätename ändern (danach Neustart)
 *              - WLAN-Zugangsdaten löschen (Neustart in den AutoConnectAP)
 *
 *              Die Handler laufen im Task des AsyncWebServers. Sie ändern
 *              selbst nichts am Radio, sondern legen die Eingaben in webReq
 *              ab; loop() übernimmt sie (siehe processWebRequests() im Sketch).
 */
#pragma once
#include <ESPAsyncWebServer.h>
#include "Config.h"

struct WebRequests
{
  volatile bool stationsChanged = false;   // neue Werte in pendingStations
  volatile bool mqttChanged     = false;   // neue Werte in pendingMqtt -> Neustart
  volatile bool wifiReset       = false;   // WLAN-Daten löschen -> Neustart
  volatile int  playSlot        = -1;      // diesen Speicher abspielen
  volatile bool bell            = false;   // Türgong testen (Standardlautstärke)
  Station    pendingStations[NUM_STATIONS];   // geschützt durch stationMutex
  MqttConfig pendingMqtt;
};

// Zustand für die Anzeige auf der Seite, wird von loop() gesetzt
struct WebStatus
{
  volatile bool mqttConnected  = false;
  volatile bool power          = false;
  volatile int  currentStation = 0;
};

extern WebRequests webReq;
extern WebStatus   webStatus;

void initWebConfig(AsyncWebServer &server);   // Routen anmelden und Server starten
