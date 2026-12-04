/**
 * Class        Implementation of the class methods of ESP32AutoConnect
 * 
 * Author       2024-09-18 Charles Geiser (https://www.dodeka.ch)
 * 
 * Purpose      Yet another ESP32 autoconnect WiFi library
 *              Starts up an access point AutoConnectAP when no WLAN connection 
 *              could be established and asks the user for WLAN credentials.
 * 
 * Usage        ESP32AutoConnect ac(server, prefs, esp-remote);
 *              ac.clearCredentials;  // for test
 *              ac.autoconnect();
 * 
 *              - Connect your cell phone to AutoConnectAP
 *              - Open 192.168.4.1 in your browser and enter the WLAN credentials
 *              - Connect to your WLAN and open http://esp-websrv to control
 *                your application remotely
 *              - The next time you start the program, your login details are 
 *                known and do not need to be entered again
 * 
 * Board        ESP32 DoIt DevKit V1
 * Remarks
 * 
 * References   https://github.com/alanswx/ESPAsyncWiFiManager
 *              https://randomnerdtutorials.com/esp32-wi-fi-manager-asyncwebserver
 *              https://github.com/aliffathoni/ESPAutoWifi
 *
 * Änderungen für CYD_InternetRadio
 *              - Das Portal fragt zusätzlich Gerätename und MQTT-Zugang ab
 *                (Felder in query.h). Leeres Passwort bzw. leerer Name =
 *                bisherigen Wert behalten. Gespeichert wird mit
 *                saveMqttConfig() aus Config.cpp.
 *              - Hinweise zur Einrichtung erscheinen auf dem Display.
 *              - Ablauf: autoConnect() verbindet mit den gespeicherten
 *                WLAN-Daten ("credentials" im Flash). Fehlen sie oder klappt die
 *                Verbindung nicht, startet der offene Access Point
 *                "AutoConnectAP"; nach dem Absenden auf 192.168.4.1 startet
 *                das Radio neu und verbindet sich mit dem gewählten WLAN.
 *              - Mit gespeicherten WLAN-Daten bis zu 3 Verbindungsversuche à
 *                20 s, bevor das Portal startet. Das Portal gibt dann nach
 *                5 Minuten ohne Eingabe auf und startet das Radio neu, damit es
 *                nach einem kurzen WLAN-Ausfall nicht für immer hängen bleibt.
 */
#include "ESP32AutoConnect.h"
#include "query.h"
#include "Config.h"   // MQTT-Einstellungen, die im Portal mit abgefragt werden

extern LGFX lcd;

const bool RW_MODE = false;
const bool RO_MODE = true;

// Verbindungsaufbau mit gespeicherten WLAN-Daten (siehe autoConnect())
const int           WLAN_CONNECT_ATTEMPTS   = 3;        // Versuche vor dem Portal
const unsigned long WLAN_CONNECT_TIMEOUT_MS = 20000;    // je Versuch
const unsigned long PORTAL_TIMEOUT_MS       = 300000;   // Portal max. 5 min, dann Neustart


/**
 * Looks for stored credentials and returns true
 * if both ssid and password are found
 */
bool ESP32AutoConnect::credentialsAreAvailable()
{
    _prefs.begin("credentials", RO_MODE);
    _ssid = _prefs.getString("ssid", "");
    _password = _prefs.getString("password", "");
    _prefs.end();
    return (_ssid != "" && _password != "") ? true : false;    
}


/**
 * Clear the stored network
 */
void ESP32AutoConnect::clearCredentials()
{
  _prefs.begin("credentials", RW_MODE);
  _prefs.clear();
  _prefs.end();
}


/**
 * Returns true if th ESP is connected to the network stored in preferences
 */
bool ESP32AutoConnect::weAreConnectedToWLAN(String ssid, String password) 
{  
  WiFi.setHostname(_hostname.c_str()); // set hostname first
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  return (WiFi.waitForConnectResult(WLAN_CONNECT_TIMEOUT_MS) != WL_CONNECTED) ? false : true;
}


/**
 * Look for available networks and compose the 
 * option list for the query web page
 */
String ESP32AutoConnect::composeNetworkList()
{
  String networks = "";
  int n = WiFi.scanNetworks();
  for (int i = 0; i <n; i++)
  {
    // <option value="0">Dodeka2G4</option>
    char buf[64];
    snprintf(buf, sizeof(buf), "<option value=\"%d\">%s</option>", i, WiFi.SSID(i).c_str()); 
    networks += String(buf);
  }
  //log_i("%s", networks.c_str());
  return networks;
} 


/**
 * Starts an access point, searches for available networks and prompts the user
 * on the query web page to select a network and enter the corresponding password
 */
void ESP32AutoConnect::requestCredentialsAndRestart()
{
  Preferences& pr = _prefs;
  String& hn = _hostname;
  WiFi.disconnect();
  WiFi.softAP(_apSSID.c_str(), NULL);
  lcd.printf("Connect your mobile phone to\n%s, call the url\nhttp://%s in a browser,\nthen select your WLAN and\nenter the password.", _apSSID.c_str(), WiFi.softAPIP().toString().c_str());

  String networks = composeNetworkList();
  String query = query0;
  query.replace("{n}", networks); // insert available networks into query web page

  // Gespeicherte MQTT-Einstellungen vorbelegen (HTML-sicher)
  auto esc = [](const char *s)
  {
    String v(s);
    v.replace("&", "&amp;"); v.replace("\"", "&quot;"); v.replace("<", "&lt;"); v.replace(">", "&gt;");
    return v;
  };
  query.replace("{dn}", esc(mqttCfg.devName));
  query.replace("{mh}", esc(mqttCfg.host));
  query.replace("{mp}", String(mqttCfg.port));
  query.replace("{mu}", esc(mqttCfg.user));

  _server.on("/", 
            HTTP_GET, 
            [query](AsyncWebServerRequest *request)
              {
                request->send(200, "text/html", query.c_str());
              });

  _server.on("/get",
            HTTP_GET,
            [&pr, hn] (AsyncWebServerRequest *request) 
            {
              String ssid, password;
              if (request->hasParam("ssid")) 
              {
                int index = (request->getParam("ssid")->value()).toInt();
                ssid = WiFi.SSID(index);
              }
              if (request->hasParam("password")) 
              {
                password = request->getParam("password")->value();
              }

              pr.begin("credentials", RW_MODE);
              pr.putString("ssid", ssid);
              pr.putString("password", password);
              pr.end();

              // MQTT-Einstellungen (leeres Passwort / leerer Name = unverändert)
              auto take = [request](const char *name, char *dst, size_t len, bool keepIfEmpty)
              {
                if (!request->hasParam(name)) return;
                String v = request->getParam(name)->value();
                v.trim();
                if (keepIfEmpty && v.length() == 0) return;
                copyStr(dst, v.c_str(), len);
              };
              take("devname",   mqttCfg.devName, sizeof(mqttCfg.devName), true);
              take("mqtt_host", mqttCfg.host,    sizeof(mqttCfg.host),    false);
              take("mqtt_user", mqttCfg.user,    sizeof(mqttCfg.user),    false);
              take("mqtt_pass", mqttCfg.pass,    sizeof(mqttCfg.pass),    true);
              if (request->hasParam("mqtt_port"))
              {
                long p = request->getParam("mqtt_port")->value().toInt();
                mqttCfg.port = (p > 0 && p < 65536) ? (uint16_t)p : 1883;
              }
              saveMqttConfig();

              request->send(200, "text/html", 
                                 "Credentials saved. ESP will restart and<br>connect to your WLAN "
                                 + ssid + ".<br>Proceed to http://" + hn);
              delay(3000);
              ESP.restart();
            });
  _server.begin();    
}


void notFound1(AsyncWebServerRequest *request) 
{
    request->send(404, "text/plain", "Not found");
}


/**
 * Start the autoconnect process
 */
void ESP32AutoConnect::autoConnect()
{
  bool notConnected = true;
  bool haveCredentials = credentialsAreAvailable();

  if (haveCredentials)
  {
    // Mehrere Versuche: Ein einzelner Aussetzer (Router startet gerade neu,
    // Funkstörung) soll das Radio nicht ins Einrichtungsportal schicken.
    for (int attempt = 1; attempt <= WLAN_CONNECT_ATTEMPTS && notConnected; attempt++)
    {
      if (weAreConnectedToWLAN(_ssid, _password))
      {
        lcd.printf("\nConnected to your WLAN\n%s\n as host\n%s", WiFi.SSID(), WiFi.getHostname());
        notConnected = false;
        vTaskDelay(pdMS_TO_TICKS(2000));
      }
      else
      {
        Serial.printf("WLAN %s: keine Verbindung (Versuch %d/%d)\n", _ssid.c_str(), attempt, WLAN_CONNECT_ATTEMPTS);
        WiFi.disconnect();
        delay(2000);
      }
    }
    if (notConnected)
    {
      lcd.printf("\nCould not connect to the stored WLAN %s, try again or select another network.", _ssid.c_str());
      requestCredentialsAndRestart();
    }
  }
  else
  {
    log_e("==> No WiFi credentials available");
    requestCredentialsAndRestart();
  }
  if (notConnected) Serial.println("WLAN-Einrichtungsportal AutoConnectAP aktiv (http://192.168.4.1)");

  // The next line prevents the main loop from being entered
  // before a connection has been established.
  // Sind WLAN-Daten gespeichert (das WLAN war nur gerade nicht erreichbar),
  // wartet das Portal nicht ewig: Nach PORTAL_TIMEOUT_MS startet das Radio
  // neu und versucht es erneut. Ohne gespeicherte Daten wartet es weiter.
  unsigned long portalStart = millis();
  while (notConnected)
  {
    delay(100);
    if (haveCredentials && millis() - portalStart > PORTAL_TIMEOUT_MS)
    {
      Serial.println("Portal ohne Eingabe: Neustart, neuer Verbindungsversuch");
      ESP.restart();
    }
  }
}
