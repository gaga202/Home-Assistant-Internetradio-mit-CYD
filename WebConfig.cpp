/**
 * Datei        WebConfig.cpp
 *
 * Zweck        Konfigurationsseite des Radios (siehe WebConfig.h).
 *
 * Routen       GET  /            Seite mit Senderspeichern, MQTT und WLAN
 *              POST /stations    Senderspeicher übernehmen
 *              POST /play        Speicher "slot" abspielen
 *              POST /bell        Türgong testen
 *              POST /mqtt        MQTT-Zugang und Gerätename, danach Neustart
 *              POST /wifireset   WLAN-Daten löschen, danach Neustart
 */
#include "WebConfig.h"
#include <WiFi.h>

WebRequests webReq;
WebStatus   webStatus;

static const char PAGE_HEAD[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="de"><head><meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Radio-Einstellungen</title>
<style>
*{box-sizing:border-box}
body{margin:0;padding:1rem;font-family:system-ui,Roboto,sans-serif;background:#171a1c;color:#d7e3ea}
main{max-width:52rem;margin:auto}
h1{font-size:1.4rem;margin:.2rem 0 1rem}
h2{font-size:1.1rem;margin:0 0 .8rem;color:#8fd19e}
section{background:#29363d;border-radius:.8rem;padding:1rem;margin-bottom:1rem;box-shadow:0 6px 14px rgba(0,0,0,.35)}
table{width:100%;border-collapse:collapse}
td,th{padding:.25rem;text-align:left;vertical-align:middle}
th{font-weight:600;color:#9fb3bf;font-size:.85rem}
td.nr{width:2rem;color:#9fb3bf;text-align:right}
tr.cur td.nr{color:#8fd19e;font-weight:700}
input{width:100%;padding:.5rem .6rem;border:1px solid #47606c;border-radius:.4rem;background:#1d2529;color:#e8f0f4;font-size:.95rem}
input:focus{outline:2px solid #4caf50;border-color:transparent}
td.n{width:30%}
button{padding:.55rem 1rem;border:0;border-radius:.4rem;background:#4caf50;color:#fff;font-size:.95rem;cursor:pointer}
button:hover{opacity:.85}
button.play{width:2.6rem;padding:.45rem 0;background:#3a4d57;font-size:1rem}
button.warn{background:#b5483d}
.grid{display:grid;grid-template-columns:9rem 1fr;gap:.5rem .8rem;align-items:center}
.row{margin-top:.9rem;display:flex;gap:.6rem;flex-wrap:wrap;align-items:center}
.info{color:#9fb3bf;font-size:.85rem}
.ok{background:#2e5d38;color:#d9f5df;padding:.6rem .8rem;border-radius:.5rem;margin-bottom:1rem}
.dot{display:inline-block;width:.6rem;height:.6rem;border-radius:50%;margin-right:.3rem}
td.hint{color:#f0c36a;font-size:.85rem;padding-top:0}
button.small{padding:.25rem .6rem;margin-left:.5rem;background:#7a5b1e;font-size:.85rem}
@media(max-width:600px){td.n{width:40%}.grid{grid-template-columns:1fr}}
</style></head><body><main>
)rawliteral";


/** Hängt s HTML-sicher (für Text und Attributwerte) an out an. */
static void appendEsc(String &out, const char *s)
{
  for (; *s; s++)
  {
    switch (*s)
    {
      case '&':  out += F("&amp;");  break;
      case '<':  out += F("&lt;");   break;
      case '>':  out += F("&gt;");   break;
      case '"':  out += F("&quot;"); break;
      case '\'': out += F("&#39;");  break;
      default:   out += *s;
    }
  }
}

static void handleRoot(AsyncWebServerRequest *request)
{
  String h;
  h.reserve(9000);
  h += FPSTR(PAGE_HEAD);

  h += F("<h1>");
  appendEsc(h, mqttCfg.devName);
  h += F("</h1>");
  if (request->hasParam("ok")) h += F("<div class=\"ok\">Gespeichert.</div>");

  // --- Senderspeicher ---
  h += F("<section><h2>Senderspeicher</h2>"
         "<form method=\"post\" action=\"/stations\"><table>"
         "<tr><th></th><th>Name</th><th>Stream-URL (MP3)</th><th></th></tr>");
  xSemaphoreTake(stationMutex, portMAX_DELAY);
  for (int i = 0; i < NUM_STATIONS; i++)
  {
    char buf[160];
    bool cur = webStatus.power && i == webStatus.currentStation;
    h += cur ? F("<tr class=\"cur\">") : F("<tr>");
    snprintf(buf, sizeof(buf), "<td class=\"nr\">%d</td><td class=\"n\"><input name=\"n%d\" maxlength=\"%d\" value=\"",
             i + 1, i, STATION_NAME_LEN);
    h += buf;
    appendEsc(h, stations[i].name);
    snprintf(buf, sizeof(buf), "\"></td><td><input name=\"u%d\" maxlength=\"%d\" placeholder=\"leer\" value=\"",
             i, STATION_URL_LEN);
    h += buf;
    appendEsc(h, stations[i].url);
    snprintf(buf, sizeof(buf), "\"></td><td><button class=\"play\" formaction=\"/play\" name=\"slot\" value=\"%d\" "
             "title=\"Abspielen\">&#9654;</button></td></tr>", i);
    h += buf;

    // Warnzeile für https-Adressen (per Skript auch beim Tippen ein-/ausgeblendet)
    bool https = strncasecmp(stations[i].url, "https:", 6) == 0;
    snprintf(buf, sizeof(buf), "<tr id=\"w%d\"%s><td></td><td colspan=\"3\" class=\"hint\">", i,
             https ? "" : " style=\"display:none\"");
    h += buf;
    h += F("&#9888; HTTPS überlastet das Radio (Aussetzer, keine Titel, MQTT-Abbrüche). "
           "Die meisten Sender bieten dieselbe Adresse auch mit http:// an.");
    snprintf(buf, sizeof(buf), "<button type=\"button\" class=\"small\" onclick=\"toHttp(%d)\">http:// verwenden</button></td></tr>", i);
    h += buf;
  }
  xSemaphoreGive(stationMutex);
  h += F("</table><div class=\"row\"><button type=\"submit\">Sender speichern</button>"
         "<button type=\"submit\" formaction=\"/bell\" title=\"Türgong testen\">&#128276;</button>"
         "<span class=\"info\">Leere URL = Speicher frei. &#9654; spielt den gespeicherten Sender.</span></div>"
         "</form></section>");

  // --- MQTT ---
  h += F("<section><h2>MQTT / Home Assistant</h2><p class=\"info\">Status: <span class=\"dot\" style=\"background:");
  h += webStatus.mqttConnected ? F("#4caf50\"></span>verbunden") : F("#b5483d\"></span>nicht verbunden");
  h += F(" &middot; Basis-Topic: <b>");
  appendEsc(h, nodeId);
  h += F("</b></p><form method=\"post\" action=\"/mqtt\"><div class=\"grid\">"
         "<label>Gerätename</label><input name=\"devname\" maxlength=\"32\" value=\"");
  appendEsc(h, mqttCfg.devName);
  h += F("\"><label>Broker</label><input name=\"host\" maxlength=\"64\" placeholder=\"leer = MQTT aus\" value=\"");
  appendEsc(h, mqttCfg.host);
  h += F("\"><label>Port</label><input name=\"port\" type=\"number\" min=\"1\" max=\"65535\" value=\"");
  h += mqttCfg.port;
  h += F("\"><label>Benutzer</label><input name=\"user\" maxlength=\"32\" value=\"");
  appendEsc(h, mqttCfg.user);
  h += F("\"><label>Passwort</label><input name=\"pass\" type=\"password\" maxlength=\"64\" placeholder=\"unverändert\">"
         "</div><div class=\"row\"><button type=\"submit\">Speichern und neu starten</button></div></form></section>");

  // --- WLAN ---
  h += F("<section><h2>WLAN</h2><p class=\"info\">Verbunden mit <b>");
  appendEsc(h, WiFi.SSID().c_str());
  h += F("</b> &middot; IP ");
  h += WiFi.localIP().toString();
  h += F(" &middot; Signal ");
  h += WiFi.RSSI();
  h += F(" dBm</p><form method=\"post\" action=\"/wifireset\" "
         "onsubmit=\"return confirm('WLAN-Daten l\\u00f6schen? Das Radio startet danach als Access Point AutoConnectAP.')\">"
         "<div class=\"row\"><button class=\"warn\" type=\"submit\">WLAN neu einrichten</button></div></form></section>"
         "</main><script>"
         "function toHttp(i){var e=document.getElementsByName('u'+i)[0];"
         "e.value=e.value.replace(/^https:/i,'http:');e.dispatchEvent(new Event('input'));}"
         "document.querySelectorAll('input[name^=u]').forEach(function(e){"
         "var w=document.getElementById('w'+e.name.slice(1));"
         "e.addEventListener('input',function(){w.style.display=/^https:/i.test(e.value)?'':'none';});});"
         "</script></body></html>");

  request->send(200, "text/html; charset=utf-8", h);
}

static void handleStations(AsyncWebServerRequest *request)
{
  char key[4];
  xSemaphoreTake(stationMutex, portMAX_DELAY);
  for (int i = 0; i < NUM_STATIONS; i++)
  {
    webReq.pendingStations[i] = stations[i];   // fehlende Felder bleiben unverändert
    snprintf(key, sizeof(key), "n%d", i);
    if (request->hasParam(key, true))
    {
      String v = request->getParam(key, true)->value();
      v.trim();
      copyStr(webReq.pendingStations[i].name, v.c_str(), sizeof(webReq.pendingStations[i].name));
    }
    snprintf(key, sizeof(key), "u%d", i);
    if (request->hasParam(key, true))
    {
      String v = request->getParam(key, true)->value();
      v.trim();
      copyStr(webReq.pendingStations[i].url, v.c_str(), sizeof(webReq.pendingStations[i].url));
    }
  }
  webReq.stationsChanged = true;
  xSemaphoreGive(stationMutex);
  request->redirect("/?ok=1");
}

static void handlePlay(AsyncWebServerRequest *request)
{
  if (request->hasParam("slot", true))
  {
    int s = request->getParam("slot", true)->value().toInt();
    if (s >= 0 && s < NUM_STATIONS) webReq.playSlot = s;
  }
  request->redirect("/");
}

static void handleBell(AsyncWebServerRequest *request)
{
  webReq.bell = true;
  request->redirect("/");
}

static void handleMqtt(AsyncWebServerRequest *request)
{
  MqttConfig &m = webReq.pendingMqtt;
  m = mqttCfg;
  auto take = [request](const char *name, char *dst, size_t len, bool keepIfEmpty)
  {
    if (!request->hasParam(name, true)) return;
    String v = request->getParam(name, true)->value();
    v.trim();
    if (keepIfEmpty && v.length() == 0) return;
    copyStr(dst, v.c_str(), len);
  };
  take("devname", m.devName, sizeof(m.devName), true);
  take("host",    m.host,    sizeof(m.host),    false);
  take("user",    m.user,    sizeof(m.user),    false);
  take("pass",    m.pass,    sizeof(m.pass),    true);    // leer = Passwort behalten
  if (request->hasParam("port", true))
  {
    long p = request->getParam("port", true)->value().toInt();
    m.port = (p > 0 && p < 65536) ? (uint16_t)p : 1883;
  }
  webReq.mqttChanged = true;

  String h = FPSTR(PAGE_HEAD);
  h += F("<meta http-equiv=\"refresh\" content=\"10;url=/\"><section><h2>Gespeichert</h2>"
         "<p>Das Radio startet neu und verbindet sich mit dem neuen MQTT-Broker. "
         "Die Seite lädt in 10 Sekunden neu.</p></section></main></body></html>");
  request->send(200, "text/html; charset=utf-8", h);
}

static void handleWifiReset(AsyncWebServerRequest *request)
{
  webReq.wifiReset = true;
  String h = FPSTR(PAGE_HEAD);
  h += F("<section><h2>WLAN-Daten gelöscht</h2><p>Das Radio startet neu als Access Point "
         "<b>AutoConnectAP</b>. Verbinde dich damit und öffne http://192.168.4.1</p></section></main></body></html>");
  request->send(200, "text/html; charset=utf-8", h);
}

void initWebConfig(AsyncWebServer &server)
{
  server.on("/",          HTTP_GET,  handleRoot);
  server.on("/stations",  HTTP_POST, handleStations);
  server.on("/play",      HTTP_POST, handlePlay);
  server.on("/bell",      HTTP_POST, handleBell);
  server.on("/mqtt",      HTTP_POST, handleMqtt);
  server.on("/wifireset", HTTP_POST, handleWifiReset);
  server.onNotFound([](AsyncWebServerRequest *r) { r->send(404, "text/plain", "Nicht gefunden"); });
  server.begin();
}
