/**
 * Programm     CYD_InternetRadio.ino
 *
 * Autor        2024-12-08 Charles Geiser (https://www.dodeka.ch)
 *              2025-05-05 Angepasst an geänderte AudioTools- und
 *                         ESP32AsyncWebServer-Bibliotheken
 *              2025-09-15 Angepasst an Arduino-ESP32-Core 3.3.x
 *              2026-12    10 Senderspeicher, Konfigurationsseite,
 *                         Home-Assistant-Autodiscovery
 *
 * Erweiterungen
 *              - 10 frei belegbare Senderspeicher (Config.cpp), änderbar über
 *                die Webseite des Radios und über Home Assistant
 *              - Konfigurationsseite http://<IP>/ (WebConfig.cpp): Sender,
 *                MQTT-Zugang, Gerätename, WLAN neu einrichten
 *              - MQTT mit Home-Assistant-Autodiscovery (HomeAssistant.cpp):
 *                Ein/Aus, Lautstärke, Stumm, Senderauswahl, vor/zurück,
 *                Titel, Stream-Name, Diagnose und die Senderspeicher.
 *                Topics siehe HomeAssistant.h.
 *              - Ein/Aus-Taster an GPIO 35
 *              - Task-Watchdog (Neustart, wenn loop() hängt) und Überwachung
 *                des Audiostroms (Neuaufbau bei Aussetzern)
 *
 * Zweck        Internetradio mit Touch-Bedienung auf Basis der AudioTools-
 *              Bibliothek von Phil Schatzmann. Der MP3-Stream wird aus dem
 *              Netz geladen, dekodiert und per I2S an einen externen DAC
 *              ausgegeben.
 *
 *              Ersteinrichtung: Ohne WLAN-Zugangsdaten startet der Access
 *              Point "AutoConnectAP". Auf http://192.168.4.1 werden WLAN,
 *              Gerätename und MQTT-Zugang eingegeben und im Flash gespeichert.
 *
 *              Eine Schritt-für-Schritt-Anleitung zum Nachbauen und zur
 *              Inbetriebnahme steht in README.md im Sketch-Ordner.
 *
 * Board        ESP32-2432S028R ("CYD", Cheap Yellow Display): ESP32-WROOM-32
 *              ohne PSRAM, 2,8"-TFT ILI9341 (320 x 240) mit Touch XPT2046.
 *
 * Arduino IDE  Boardverwalter: "esp32" von Espressif, Version 3.x
 *              (getestet mit 3.3.12; ESP-IDF 5 wird für den Task-Watchdog
 *              und den I2S-Treiber benötigt).
 *              Werkzeuge -> Board:            "ESP32 Dev Module"
 *              Werkzeuge -> Partition Scheme: "Huge APP (3MB No OTA/1MB SPIFFS)"
 *              (das Programm ist ca. 1,3 MB gross und passt nicht in die
 *              Standardaufteilung mit 1,2 MB)
 *
 * Bibliotheken (Bibliotheksverwalter bzw. GitHub; getestete Versionen)
 *              - audio-tools 0.9.6     https://github.com/pschatzmann/arduino-audio-tools
 *              - libhelix 0.1          https://github.com/pschatzmann/arduino-libhelix
 *              - LovyanGFX 1.2.x       Display und Touch
 *              - ESP Async WebServer 3.12.0 und Async TCP 3.5.0 (ESP32Async)
 *              - PubSubClient 2.8      MQTT
 *              - ArduinoJson 7.x       Home-Assistant-Discovery
 *              WiFi, Preferences, FS usw. gehören zum ESP32-Core.
 *
 * Dateien      CYD_InternetRadio.ino   Hauptprogramm: Audio, Bedienung, MQTT,
 *                                      setup()/loop()
 *              Config.h/.cpp           Senderspeicher und MQTT-Zugang im Flash
 *              WebConfig.h/.cpp        Konfigurationsseite http://<IP>/
 *              HomeAssistant.h/.cpp    MQTT-Topics und HA-Autodiscovery
 *              ESP32AutoConnect.h/.cpp WLAN-Verbindung bzw. Einrichtungsportal
 *              query.h                 HTML-Seite des Einrichtungsportals
 *              initESP32AutoConnect.cpp, initDisplay.cpp, initPrefs.cpp
 *                                      Initialisierungs-Hilfsfunktionen
 *              UiComponents.h/.cpp     kleine GUI-Bibliothek (Panels, Tasten,
 *                                      Slider, Keypad) für LovyanGFX
 *              lgfx_esp32-2432S028.h   Pinbelegung Display/Touch für LovyanGFX
 *              Wait.h                  Warten ohne delay()
 *              Calibri*pt8b.h          Fonts mit Umlauten für die Metadaten
 *
 * Gespeichert im Flash (Preferences, bleiben beim Hochladen erhalten)
 *              "credentials"  WLAN-SSID und -Passwort (ESP32AutoConnect)
 *              "stations"     10 Senderspeicher (Config.cpp)
 *              "mqtt"         Broker, Port, Benutzer, Passwort, Gerätename
 *              "SETTINGS"     Startsender und -lautstärke (Taste "store")
 *              Erst "Erase All Flash Before Sketch Upload" in der IDE löscht sie.
 *
 * Hinweise     - Ohne externen DAC könnte der interne DAC (GPIO 25) genutzt
 *                werden. GPIO 25 ist auf dem CYD aber der Takt des Touchpads,
 *                dann funktioniert der Touch nicht mehr. Deshalb externer DAC,
 *                z.B. UDA1334A (Kopfhörer) oder 2x MAX98357A (Lautsprecher).
 *
 *              - Für deutsche Umlaute in den Metadaten wird ein Font mit dem
 *                Zeichenbereich 32..255 benötigt. Er wird mit fontconvert aus
 *                einer TTF-Datei erzeugt, z.B.:
 *                  fontconvert c:\windows\fonts\calibri.ttf 12 32 255 > Calibri12pt8b.h
 *
 *              - Touchpad und SD-Karte sind auf der Platine so verdrahtet,
 *                dass sie nicht gleichzeitig benutzt werden können.
 *
 *              - I2S-WS liegt auf GPIO 4 (rote Kathode der RGB-LED, Pad am
 *                Vorwiderstand auf der Rückseite). GPIO 21 ist auf dem CYD die
 *                Hintergrundbeleuchtung und darf nicht für I2S benutzt werden.
 *                Die rote LED glimmt dadurch im Takt von WS mit; wer das nicht
 *                möchte, entfernt ihren Vorwiderstand und lötet direkt an das
 *                freie Pad zum ESP32.
 *                GPIO 27 (BCLK) liegt am Stecker CN1, GPIO 22 (DIN) an P3/CN1.
 *
 *              - Ein/Aus-Taster an GPIO 35 (Stecker P3). GPIO 35 ist ein reiner
 *                Eingang ohne internen Pull-up/-down: Taster von 3,3 V nach
 *                GPIO 35, dazu 10 kOhm von GPIO 35 nach GND. Gedrückt = HIGH,
 *                umgeschaltet wird beim Loslassen. Der Taster ist optional.
 *
 * Verdrahtung
 * ------------ Externer DAC UDA1334A ----------------------------------
 *
 *                             .-----------------.
 *                  22  -->    o DIN             |
 *                   4  -->    o WSEL       UDA  |
 *                  27  -->    o BCLK      1334A |
 *                  3.3V-->    o Vin (3.3-5V)  +---- 3,5-mm-Stereo-Kopfhörerbuchse
 *                  GND -->    o GND           +----
 *                             `-----------------´
 *
 * ------------ 2x MAX98357A Class-D-Verstärker ------------------------
 *                             .-----------------.
 *                   4 -->     o LRC             |
 *                  27 -->     o BCLK       MAX  |
 *                  22 -->     o DIN       98357 |
 *                             o Gain            |   Lautsprecher rechts
 *         5V Vin ---[560K]----o SD              |    _/|
 *                 GND -->     o GND             o---|  |
 *                 5V  -->     o Vin (5V)        o---|_ |
 *                             `-----------------´     \|
 *                             .-----------------.
 *                   4 -->     o LRC             |
 *                  27 -->     o BCLK       MAX  |
 *                  22 -->     o DIN       98357 |
 *                             o Gain            |   Lautsprecher links
 *         5V Vin ---[180K]----o SD              |    _/|
 *                 GND -->     o GND             o---|  |
 *                 5V  -->     o Vin (5V)        o---|_ |
 *                             `-----------------´     \|
 *
 * Referenzen   https://github.com/pschatzmann/arduino-audio-tools
 *              https://github.com/pschatzmann/arduino-audio-tools/wiki/Volume-Control
 *              https://www.analog.com/media/en/technical-documentation/data-sheets/MAX98357A-MAX98357B.pdf
 *              https://www.home-assistant.io/integrations/mqtt/#mqtt-discovery
 *
 *              Fonts konvertieren:
 *              https://www.youtube.com/watch?v=L8MmTISmwZ8
 *              https://github.com/KrisKasprzak/FontConvert/blob/main/FontConvert.zip
 *              http://oleddisplay.squix.ch/
 */

#include <WiFi.h>

// I2S-DMA-Puffer vergrößern
// AudioTools 0.9.6 ignoriert mit dem I2S-Treiber von ESP-IDF 5 (Core 3.x) die
// Einstellungen buffer_count/buffer_size und nimmt fest I2S_CHANNEL_DEFAULT_CONFIG:
// 6 x 240 Frames = ca. 33 ms Audio. Jede längere Pause in loop() (Display,
// Touch, MQTT) wird dann als Stottern hörbar. Da AudioTools nur aus Headern
// besteht, wird das Makro hier vor dem Include ersetzt; die Bibliothek bleibt
// unverändert. 12 x 480 Frames = 5760 Frames = ca. 130 ms bei 44,1 kHz
// (ca. 23 KB RAM). auto_clear: bei einem Unterlauf Stille statt Wiederholung
// des letzten Puffers ausgeben.
#include "driver/i2s_common.h"
#undef  I2S_CHANNEL_DEFAULT_CONFIG
#define I2S_CHANNEL_DEFAULT_CONFIG(i2s_num, i2s_role) { \
    .id = i2s_num,                  \
    .role = i2s_role,               \
    .dma_desc_num = 12,             \
    .dma_frame_num = 480,           \
    .auto_clear_after_cb = true,    \
    .auto_clear_before_cb = false,  \
    .allow_pd = false,              \
    .intr_priority = 0,             \
}

// Zeitlimit für Verbindungsaufbau und Lesen des Streams verkürzen
// AudioTools wartet standardmässig bis zu 60 s (URL_CLIENT_TIMEOUT) auf den
// Verbindungsaufbau, die HTTP-Antwort und auf Daten. Hängt ein Sender, steht
// loop() so lange still: Der Watchdog löst aus, bevor die Stream-Überwachung
// (copyAndWatchStream) eingreifen kann. Das Makro gilt für ESP32 ohne
// #ifndef und lässt sich nicht vorab setzen; deshalb wird AudioConfig.h zuerst
// eingebunden und das Makro danach ersetzt (die Datei hat einen Include-Guard,
// URLStream.h liest den neuen Wert). Die Bibliothek bleibt unverändert.
#include "AudioConfig.h"
#undef  URL_CLIENT_TIMEOUT
#define URL_CLIENT_TIMEOUT 4000     // ms je Schritt (Verbinden, Antwort, Daten)

#include "AudioTools.h"
#include "AudioCodecs/CodecMP3Helix.h"
#include "ESP32AutoConnect.h"
#include "UiComponents.h"
#include "Calibri8pt8b.h"
#include "Calibri12pt8b.h"
#include "Wait.h"
#include "Config.h"
#include "WebConfig.h"
#include "HomeAssistant.h"
#include "esp_system.h"
#include "esp_task_wdt.h"


// ============================================================================
//  Konfiguration
// ============================================================================

// --- Allgemein --------------------------------------------------------------
// Gerätename, MQTT-Zugang und Sender stehen im Flash (Config.cpp) und werden
// im WLAN-Portal bzw. auf der Webseite des Radios eingestellt.
const char DISPLAY_TITLE[]   = "Irmgards Radio Lala";   // Titelzeile auf dem Display (nach Belieben ändern)
const char NTP_SERVER_POOL[] = "ch.pool.ntp.org";       // Zeitserver für Uhrzeit/Datum
// Zeitzone als POSIX-TZ-String: Mitteleuropa mit Sommerzeit (letzter Sonntag
// im März 2 Uhr bis letzter Sonntag im Oktober 3 Uhr). Andere Zonen siehe
// https://github.com/nayarsystems/posix_tz_db/blob/master/zones.csv
const char TIME_ZONE[]       = "MEZ-1MESZ-2,M3.5.0/02:00:00,M10.5.0/03:00:00";

bool debug = false;      // true = Debug-Ausgaben auf Serial (siehe log_it)

// --- Watchdog ---------------------------------------------------------------
// Task-Watchdog von ESP-IDF: Kommt loop() länger als WDT_TIMEOUT_MS nicht bei
// esp_task_wdt_reset() vorbei, löst er einen Panic aus und das Gerät startet
// sauber neu. Muss deutlich länger sein als ein Senderwechsel: url.begin()
// kann DNS-Abfrage + Verbinden + HTTP-Antwort + erste Daten dauern, je bis
// URL_CLIENT_TIMEOUT (siehe oben), zusammen also gut 15 s.
const uint32_t WDT_TIMEOUT_MS = 30000;

// Stream-Überwachung: Kommen bei eingeschaltetem Radio STREAM_STALL_MS lang
// keine Daten, wird der Stream neu gestartet; nach STREAM_MAX_RETRIES
// erfolglosen Versuchen gibt das Radio auf und zeigt eine Meldung.
const unsigned long STREAM_STALL_MS    = 10000;
const int           STREAM_MAX_RETRIES = 3;

// --- MQTT -------------------------------------------------------------------
const unsigned long MQTT_RETRY_INTERVAL = 10000;  // ms zwischen Reconnect-Versuchen
const unsigned long MQTT_IGNORE_TIME    = 3000;   // ms nach dem Verbinden, in denen
                                                  // Befehle ignoriert werden (retained)
const uint16_t      MQTT_BUFFER_SIZE    = 1280;   // Bytes, reicht für die Discovery-Nachrichten
const unsigned long DIAG_INTERVAL       = 60000;  // ms zwischen IP/RSSI-Meldungen

// --- Türklingel ---------------------------------------------------------------
// Auf Befehl (HA-Taste "Türklingel", MQTT <basis>/bell/press oder Webseite)
// spielt das Radio einen Gong, auch wenn es aus oder stumm ist. Ein laufender
// Stream wird angehalten und danach mit Lautstärke und Stummschaltung wie
// vorher fortgesetzt. Die Payload kann eine Lautstärke 1..100 enthalten.
const int BELL_VOLUME_DEFAULT = 80;               // % wie der Schieberegler

// --- Pins -------------------------------------------------------------------
const int I2S_BCKL = GPIO_NUM_27;  // --> BCLK des DAC
const int I2S_WSEL = GPIO_NUM_4;   // --> WSEL/LRC des DAC (Pad der roten RGB-LED, siehe oben)
const int I2S_DOUT = GPIO_NUM_22;  // --> DIN des DAC

#define buttonPin 35               // Ein/Aus-Taster (GPIO 35 ist nur Eingang)

// --- Display-Ausrichtung ----------------------------------------------------
/** Drehrichtungen des CYD. Der Ursprung ist immer oben links.
o-------------.    o---|¨|--.    o-------------.    o--------.
|  LANDSCAPE  |    |        |   -|  LANDSCAPE  |    |        |
|  USB RIGHT  |-   |PORTRAIT|   -|  USB LEFT   |    |PORTRAIT|
|             |-   | USB UP |    |             |    |USB DOWN|
'-------------'    |        |    '-------------'    |        |
                   |        |                       |        |
                   '--------'                       '--|_|---'
*/
enum class ROTATION { LANDSCAPE_USB_RIGHT, PORTRAIT_USB_UP,
                      LANDSCAPE_USB_LEFT,  PORTRAIT_USB_DOWN };


// ============================================================================
//  Globale Objekte und Zustand
// ============================================================================

// --- Zustand ----------------------------------------------------------------
int   currentStation = 0;          // Index des Senderspeichers (0..9), aus Prefs
float currentVolume  = 0.33;       // Lautstärke 0.0 .. 1.0, ebenfalls aus Prefs
float savedvol       = 0;          // Lautstärke vor dem Stummschalten
bool  mute           = false;
bool  power          = false;      // nach dem Einschalten aus (nach Absturz: siehe restoreRuntimeState)
int   BtnState       = LOW;        // letzter Zustand des Ein/Aus-Tasters

unsigned long mqttIgnoreUntil    = 0;      // bis hierhin MQTT-Befehle ignorieren
bool          haDiscoveryPending = false;  // Discovery + Status in loop() senden
unsigned long restartAt          = 0;      // != 0: zu diesem Zeitpunkt neu starten

const unsigned long TOUCH_POLL_MS    = 50;     // ms zwischen Touch-Abfragen
const unsigned long TOUCH_RELEASE_MS = 150;    // ms ohne Berührung = losgelassen

const unsigned long status_interval = 10000;   // ms zwischen Statusprüfungen
unsigned long status_previousMillis = 0;       // Zeitpunkt der letzten Prüfung

bool          audioRunning   = false;  // Audio-Kette gestartet (begin() ohne end())
unsigned long streamLastData = 0;  // Zeitpunkt der letzten Audiodaten
int           streamRetries  = 0;  // Neustarts seit den letzten Daten
bool          streamFailed   = false;  // aufgegeben, bis der Sender neu gewählt wird
int           bellRequest    = 0;      // > 0: Gong mit dieser Lautstärke (%) spielen

// --- Korrigierter MP3-Decoder -------------------------------------------------
// Fehler in libhelix 0.1 (MP3DecoderHelix::findSynchWord): Bei einer Suche ab
// offset wird die Fundstelle mit "result - offset" statt "result + offset"
// zurückgegeben. Nach einem beschädigten MP3-Frame sucht der Decoder ab Byte 4
// das nächste Synchronwort; liegt es genau 4 Bytes dahinter (Byte 8), ergibt
// das 0. Der Decoder entfernt dann 0 Bytes und dekodiert denselben kaputten
// Frame endlos (Schleife in CommonHelix::writeChunk) -> loop() hängt, nach
// WDT_TIMEOUT_MS startet der Watchdog neu ("Task-Watchdog (Stream lesen)",
// zufällig etwa alle paar Minuten, je nach Sender und Empfang).
// Abhilfe ohne Änderung der Bibliothek: findSynchWord() ist virtuell und wird
// hier korrigiert; FixedMP3DecoderHelix setzt den korrigierten Decoder in den
// AudioTools-Wrapper ein (dessen Member mp3 und filter sind protected).
//
// Zweiter Fehler in libhelix 0.1 (setInfoCallback): Der Rückverweis auf den
// AudioTools-Wrapper wird nur gesetzt, wenn schon einer gesetzt ist
// ("if (p_caller_ref != nullptr) p_caller_ref = caller;"). Dadurch verwirft
// AudioTools jede Formatmeldung, und die I2S-Ausgabe bleibt auf 44,1 kHz.
// Sender mit 48 kHz (z.B. NDR) liefen dadurch ca. 8 % zu langsam und zu tief.
// Abhilfe: Rückverweis direkt mit setReference() setzen.
class FixedHelixMP3 : public libhelix::MP3DecoderHelix
{
  protected:
    int findSynchWord(int offset = 0) override
    {
      if (offset > frame_buffer.available()) return -1;
      int result = MP3FindSyncWord(frame_buffer.data() + offset,
                                   frame_buffer.available() - offset);
      if (result < 0) return result;
      return result + offset;                 // Position ab Pufferanfang
    }
};

class FixedMP3DecoderHelix : public MP3DecoderHelix
{
  public:
    FixedMP3DecoderHelix()
    {
      delete mp3;                             // vom Basiskonstruktor angelegt
      mp3 = new FixedHelixMP3();
      filter.setDecoder(mp3);
      mp3->setReference(static_cast<MP3DecoderHelix *>(this));
    }
};

// --- Audio-Kette: url -> copier -> dec (MP3) -> volume -> i2s -> DAC --------
I2SConfig          config;
ICYStream          url(1024);      // HTTP-Stream mit ICY-Metadaten (URLStream hätte keine)
I2SStream          i2s;            // Ausgabe an den externen DAC
VolumeStream       volume(i2s);    // Lautstärkeregelung vor der Ausgabe
EncodedAudioStream dec(&volume, new FixedMP3DecoderHelix());  // MP3-Decoder (korrigiert, s.o.)
StreamCopy         copier(dec, url);                     // kopiert Daten vom Stream zum Decoder

// --- Netzwerk ---------------------------------------------------------------
AsyncWebServer server(80);         // WLAN-Portal bzw. Konfigurationsseite
WiFiClient     espClient;
PubSubClient   client(espClient);  // MQTT-Client

// --- Display, UI, Speicher --------------------------------------------------
using Action = void(&)(LGFX &lcd);

//                    Text       Hintergrund Rahmen      Schatten    Font
UiTheme dateTimeTheme(TFT_GREEN, DARKERGREY, DARKERGREY, DARKERGREY, &fonts::FreeSans12pt7b);

LGFX        lcd;
GFXfont     myFont = fonts::DejaVu18;
Wait        waitDateTime(1000);    // Uhrzeit/Datum jede Sekunde aktualisieren
Preferences prefs;                 // Startsender/-lautstärke und WLAN-Daten im Flash

// --- Funktionen aus den anderen Quelldateien --------------------------------
extern void nop(LGFX &lcd);
extern void calibrateTouchPad(LGFX &lcd);
extern bool getMappedTouch(LGFX &lcd, int &x, int &y);
extern void initESP32AutoConnect(AsyncWebServer &webServer, Preferences &prefs, const char hostname[]);
extern void initDisplay(LGFX &lcd, uint8_t rot, GFXfont *theFont = &myFont, Action greet = nop);
extern void initPrefs();
extern void printPrefs();
extern GFXfont defaultFont;

// --- Vorwärtsdeklarationen --------------------------------------------------
void firstStation();
void lastStation();
void nextStation();
void prevStation();
void showCurrent();
bool tryMqttConnect();
void mqttReconnectIfNeeded();
void cbShowMetaData(MetaDataType info, const char *str, int len);
void stopPlaying();
void initAudio();
void startPlaying(int station, float loudness);


// ============================================================================
//  Hilfsfunktionen
// ============================================================================

/**
 * Debug-Ausgabe im printf-Stil, z.B. log_it("Vol: %d", v);
 * Die Argumente werden nur ausgewertet und formatiert, wenn debug == true ist.
 * Das erste Argument muss ein String-Literal sein.
 */
#define log_it(fmt, ...) do { if (debug) Serial.printf(fmt "\n", ##__VA_ARGS__); } while (0)

/**
 * Startet den Task-Watchdog für loop(). Läuft er ab, gibt ESP-IDF einen
 * Backtrace auf Serial aus und startet das Gerät neu.
 * (Früher: Hardware-Timer, dessen Interrupt esp_restart() aufrief. Das ist
 * in einer ISR nicht vorgesehen und kann selbst hängen bleiben.)
 */
static void initWatchdog()
{
  esp_task_wdt_config_t cfg = {
    .timeout_ms     = WDT_TIMEOUT_MS,
    .idle_core_mask = 0,          // nur loop() überwachen, nicht die Idle-Tasks
    .trigger_panic  = true,       // Panic -> Backtrace + Neustart
  };
  if (esp_task_wdt_reconfigure(&cfg) != ESP_OK)   // ist der TWDT noch nicht aktiv:
  {
    esp_task_wdt_init(&cfg);
  }
  esp_task_wdt_add(NULL);         // aktuellen Task (loop) überwachen
}

// --- Absturzdiagnose ----------------------------------------------------------
// loop() merkt sich in einem Speicher, der einen Neustart übersteht (RTC-RAM,
// wird beim Booten nicht gelöscht), den gerade bearbeiteten Abschnitt. Löst der
// Watchdog aus, steht nach dem Neustart fest, wo loop() hing; das erscheint
// im Sensor "Letzter Neustart", z.B. "Task-Watchdog (Stream lesen)".
enum LoopStage : uint32_t
{
  ST_NONE, ST_BUTTON, ST_STATUS, ST_CLOCK, ST_TOUCH,
  ST_STREAM_READ, ST_STREAM_START, ST_STREAM_STOP,
  ST_MQTT_CONNECT, ST_MQTT_LOOP, ST_DISCOVERY, ST_WEB, ST_BELL,
  ST_COUNT
};
static const char *const STAGE_NAMES[ST_COUNT] =
{
  "unbekannt", "Taster", "Status", "Uhr", "Touch",
  "Stream lesen", "Stream starten", "Stream stoppen",
  "MQTT verbinden", "MQTT empfangen", "HA-Discovery", "Webseite", "Türklingel",
};
static const uint32_t STAGE_MAGIC = 0x5A17C0DE;   // RTC-Inhalt gültig?
RTC_NOINIT_ATTR static uint32_t rtcStage;         // aktueller Abschnitt von loop()
RTC_NOINIT_ATTR static uint32_t rtcStageMagic;
static uint32_t lastStage = ST_NONE;              // Abschnitt beim letzten Absturz

// Parameter bewusst uint32_t statt LoopStage: Die Arduino-IDE setzt automatisch
// erzeugte Funktionsprototypen an den Dateianfang, vor die enum-Definition.
static inline void setStage(uint32_t s) { rtcStage = s; }

/** Übernimmt beim Start den Abschnitt, in dem das Programm zuletzt stand. */
static void captureLastStage()
{
  if (rtcStageMagic == STAGE_MAGIC && rtcStage < ST_COUNT) lastStage = rtcStage;
  rtcStageMagic = STAGE_MAGIC;
  rtcStage      = ST_NONE;
}

// --- Zustand über einen Neustart retten ----------------------------------------
// Nach dem Einschalten startet das Radio aus. Startet es dagegen wegen eines
// Absturzes (Watchdog, Panic) oder per Software neu (z.B. nach Änderung der
// MQTT-Einstellungen), soll es so weiterlaufen wie vorher. loop() schreibt den
// Zustand dafür laufend in den RTC-RAM, setup() übernimmt ihn von dort.
// Schutz vor einer Absturzschleife: Stürzt das Radio mehr als
// MAX_CRASH_RESTORES Mal hintereinander ab, ohne STABLE_RUN_MS lang zu
// laufen, bleibt es nach dem nächsten Neustart aus.
const int           MAX_CRASH_RESTORES = 3;
const unsigned long STABLE_RUN_MS      = 120000;

struct RuntimeState
{
  uint32_t magic;          // STAGE_MAGIC = Inhalt gültig
  uint8_t  power;
  uint8_t  mute;
  int16_t  station;
  float    volume;
  uint8_t  crashes;        // Abstürze in Folge ohne stabile Laufzeit
};
RTC_NOINIT_ATTR static RuntimeState rtcState;

/** Merkt sich den aktuellen Zustand (aus loop(), kostet praktisch nichts). */
static void saveRuntimeState()
{
  rtcState.magic   = STAGE_MAGIC;
  rtcState.power   = power;
  rtcState.mute    = mute;
  rtcState.station = currentStation;
  rtcState.volume  = currentVolume;
  if (rtcState.crashes && millis() > STABLE_RUN_MS) rtcState.crashes = 0;
}

/**
 * Stellt nach einem Absturz oder Software-Neustart Ein/Aus, Sender,
 * Lautstärke und Stummschaltung wieder her. Nach dem Einschalten, einem
 * Upload oder Unterspannung bleibt es beim normalen Start (aus).
 */
static void restoreRuntimeState()
{
  esp_reset_reason_t r = esp_reset_reason();
  bool crash   = r == ESP_RST_PANIC || r == ESP_RST_INT_WDT ||
                 r == ESP_RST_TASK_WDT || r == ESP_RST_WDT;
  bool restart = crash || r == ESP_RST_SW;
  if (!restart || rtcState.magic != STAGE_MAGIC)
  {
    // Alle Felder mit dem Startzustand füllen: Startet das Gerät neu, bevor
    // loop() den Zustand gespeichert hat (z.B. nach dem WLAN-Portal), dürfen
    // keine Zufallswerte aus dem RTC-Speicher übernommen werden.
    saveRuntimeState();
    rtcState.crashes = 0;
    return;
  }
  if (crash) rtcState.crashes++;
  else       rtcState.crashes = 0;

  if (stationValid(rtcState.station)) currentStation = rtcState.station;
  if (rtcState.volume >= 0.0f && rtcState.volume <= 1.0f) currentVolume = rtcState.volume;
  mute  = rtcState.mute != 0;
  power = rtcState.power != 0 && rtcState.crashes <= MAX_CRASH_RESTORES;
  Serial.printf("Zustand nach Neustart wiederhergestellt: %s, Speicher %d, Lautstärke %.2f%s\n",
                power ? "ein" : "aus", currentStation + 1, currentVolume, mute ? ", stumm" : "");
}

/**
 * Meldet einen Grund für den letzten Neustart (Watchdog, Absturz ...). Bei
 * einem Absturz steht in Klammern, welcher Abschnitt von loop() lief.
 */
static const char *resetReasonText()
{
  const char *r;
  bool crash = false;
  switch (esp_reset_reason())
  {
    case ESP_RST_POWERON:  r = "Einschalten";        break;
    case ESP_RST_SW:       r = "Software-Neustart";  break;
    case ESP_RST_PANIC:    r = "Absturz (Panic)";    crash = true; break;
    case ESP_RST_INT_WDT:  r = "Interrupt-Watchdog"; crash = true; break;
    case ESP_RST_TASK_WDT: r = "Task-Watchdog";      crash = true; break;
    case ESP_RST_WDT:      r = "Watchdog";           crash = true; break;
    case ESP_RST_BROWNOUT: r = "Unterspannung";      break;
    default:               r = "anderer Grund";      break;
  }
  if (!crash || lastStage == ST_NONE) return r;
  static char buf[64];
  snprintf(buf, sizeof(buf), "%s (%s)", r, STAGE_NAMES[lastStage]);
  return buf;
}


// ============================================================================
//  MQTT: Verbindung und Statusmeldungen
// ============================================================================

/** Veröffentlicht, sofern verbunden (Status standardmässig retained). */
static void mqttPub(const char *topic, const char *payload, bool retain = true)
{
  if (client.connected()) client.publish(topic, payload, retain);
}

static void pubPower()  { mqttPub(T.powerState, power ? "ON" : "OFF"); }
static void pubMute()   { mqttPub(T.muteState,  mute  ? "ON" : "OFF"); }

/** Lautstärke 0.0 .. 1.0 als "0" .. "100". */
static void pubVolume(float v)
{
  char buf[8];
  snprintf(buf, sizeof(buf), "%d", (int)lroundf(v * 100));
  mqttPub(T.volumeState, buf);
}

/** Aktueller Sender als Eintrag der Auswahlliste. */
static void pubStation()
{
  char label[STATION_NAME_LEN + 8];
  if (stationValid(currentStation)) stationLabel(currentStation, label, sizeof(label));
  else                              copyStr(label, "-", sizeof(label));
  mqttPub(T.stationState, label);
}

/** Name und URL eines Senderspeichers (für die HA-Textfelder). */
static void pubSlot(int i)
{
  char t[TOPIC_LEN];
  slotTopic(t, sizeof(t), i, "name", false); mqttPub(t, stations[i].name);
  slotTopic(t, sizeof(t), i, "url",  false); mqttPub(t, stations[i].url);
}

static void pubDiagnostics()
{
  char buf[16];
  mqttPub(T.ip, WiFi.localIP().toString().c_str());
  snprintf(buf, sizeof(buf), "%d", WiFi.RSSI());
  mqttPub(T.rssi, buf);
}

static void publishAllStates()
{
  pubPower();
  pubMute();
  pubVolume(currentVolume);
  pubStation();
  for (int i = 0; i < NUM_STATIONS; i++) pubSlot(i);
  pubDiagnostics();
  mqttPub(T.resetReason, resetReasonText());
}

/**
 * Ein einzelner Verbindungsversuch zum MQTT-Broker (Client-ID = deviceUid).
 * Last Will: "offline" auf <base>/availability. Bei Erfolg werden die
 * Befehls-Topics abonniert; Discovery und Status sendet danach loop().
 * @return true, wenn die Verbindung steht
 */
bool tryMqttConnect()
{
  if (mqttCfg.host[0] == '\0') return false;   // MQTT nicht eingerichtet

  log_it("MQTT connecting to %s:%u as %s ...", mqttCfg.host, mqttCfg.port, deviceUid);
  bool ok = client.connect(deviceUid,
                           mqttCfg.user[0] ? mqttCfg.user : nullptr,
                           mqttCfg.pass[0] ? mqttCfg.pass : nullptr,
                           T.avail, 0, true, "offline");
  if (!ok)
  {
    log_it("MQTT connect failed, status code = %d", client.state());
    return false;
  }

  log_it("MQTT connected, base topic %s", nodeId);
  client.publish(T.avail, "online", true);
  haSubscribe(client);
  haDiscoveryPending = true;
  // Nach dem Abonnieren liefert der Broker "retained" Nachrichten noch einmal.
  // Befehle darunter sollen das Radio nicht umschalten.
  mqttIgnoreUntil = millis() + MQTT_IGNORE_TIME;
  return true;
}

/**
 * Stellt eine abgerissene MQTT-Verbindung wieder her, ohne loop() lange
 * aufzuhalten: höchstens ein Versuch alle MQTT_RETRY_INTERVAL ms.
 */
void mqttReconnectIfNeeded()
{
  static unsigned long lastAttempt = 0;

  if (mqttCfg.host[0] == '\0' || client.connected()) return;

  unsigned long now = millis();
  if (lastAttempt != 0 && now - lastAttempt < MQTT_RETRY_INTERVAL) return;
  lastAttempt = now;
  tryMqttConnect();
}


// ============================================================================
//  Bildschirm-Panels
//
//  Aufteilung des Displays (320 x 240, Querformat):
//    y =   0 ..  34  Titelzeile
//    y =  35 ..  64  Uhrzeit und Datum
//    y =  65 .. 114  Metadaten (Interpret / Titel)
//    y = 115 .. 239  Bedienelemente
// ============================================================================

/**
 * Titelzeile mit festem Text.
 */
class UiPanelTitle : public UiPanel
{
  public:
    UiPanelTitle(LGFX &lcd, int x, int y, int w, int h, int bgColor, bool hidden = true) :
      UiPanel(lcd, x, y, w, h, bgColor, hidden)
    {
      if (!_hidden) { show(); }
    }

    void show()
    {
      UiPanel::show();
      _lcd.setTextDatum(textdatum_t::middle_left);
      panelText(30, 20, DISPLAY_TITLE, TFT_BLACK, fonts::DejaVu24);
    }
};


/**
 * Zeile mit Uhrzeit (links) und Datum (rechts), per NTP synchronisiert.
 */
class UiPanelDateTime : public UiPanel
{
  public:
    UiPanelDateTime(LGFX &lcd, int x, int y, int w, int h, int bgColor, bool hidden = true) :
      UiPanel(lcd, x, y, w, h, bgColor, hidden)
    {
      if (!_hidden) { show(); }
    }

    void updateDateTime();

    void show()
    {
      UiPanel::show();
      for (int i = 0; i < _btns.size(); i++)
      {
        _btns.at(i)->draw();
      }
    }

  private:
    UiButton *_theTime = new UiButton(this, _x + 8,   _y + 2,  94, 24, dateTimeTheme, "");
    UiButton *_theDate = new UiButton(this, _x + 190, _y + 2, 122, 24, dateTimeTheme, "");

    std::vector<UiButton *> _btns = { _theTime, _theDate };
};


/**
 * Bereich für die Metadaten des Streams. Wird von cbShowMetaData() beschrieben.
 */
class UiPanelMetaData : public UiPanel
{
  public:
    UiPanelMetaData(LGFX &lcd, int x, int y, int w, int h, int bgColor, bool hidden = true) :
      UiPanel(lcd, x, y, w, h, bgColor, hidden)
    {
      if (!_hidden)
      {
        show();
        panelText(5, 18, "Composer", TFT_BLACK, Calibri12pt8b);   // Platzhalter bis zum
        panelText(5, 38, "Opus",     TFT_BLACK, Calibri8pt8b);    // ersten Titel
      }
    }
};


/**
 * Bedienpanel mit Sendernummer, Lautstärke-Slider und Tasten.
 *
 * Reihenfolge in _btns (= Index in handleKeys() und getButtons()):
 *   0 Speichernummer (Tippen = Mute ein/aus)  4 ">"  nächster Sender
 *   1 Lautstärke-Slider                       5 ">>" letzter belegter Speicher
 *   2 "<<" erster belegter Speicher           6 "store"  Startsender/-lautstärke speichern
 *   3 "<"  vorheriger Sender                  7 "recall" gespeicherte Werte laden
 */
class UiPanelRadio : public UiPanel
{
  public:
    UiPanelRadio(LGFX &lcd, int x, int y, int w, int h, int bgColor, bool hidden = true) :
      UiPanel(lcd, x, y, w, h, bgColor, hidden)
    {
      if (!_hidden) { show(); }
    }

    void show()
    {
      UiPanel::show();
      for (int i = 0; i < _btns.size(); i++)
      {
        _btns.at(i)->draw();
      }
    }

    void handleKeys(int x, int y, bool newPress);
    std::vector<UiButton *> getButtons() { return _btns; }

  private:
    int D = 5;   // Abstand zum linken Panelrand
    int d = 4;   // Abstand zwischen den Tasten

    UiButton  *_station  = new UiButton (this, _x + D,                 _y + 10,  40, 26, defaultTheme, "", "");
    UiHslider *_volume   = new UiHslider(this, _x + D + 1*d + 65,      _y + 60, 155,  8, TFT_GOLD, "Volume");
    UiButton  *_recall   = new UiButton (this, _x + D,                 _y + 50,  60, 26, "recall");
    UiButton  *_store    = new UiButton (this, _x + D,                 _y + 90,  60, 26, "store");
    UiButton  *_first    = new UiButton (this, _x + 2*D + 1*d + 60,    _y + 90,  40, 26, "<<", "");
    UiButton  *_previous = new UiButton (this, _x + 2*D + 2*d + 100,   _y + 90,  32, 26, "<",  "");
    UiButton  *_next     = new UiButton (this, _x + 2*D + 3*d + 133,   _y + 90,  32, 26, ">",  "");
    UiButton  *_last     = new UiButton (this, _x + 2*D + 4*d + 165,   _y + 90,  40, 26, ">>", "Stations");

    std::vector<UiButton *> _btns = { _station, _volume, _first, _previous, _next, _last, _store, _recall };
};

// Zeiger auf die Panels, angelegt in initPanels()
UiPanelTitle    *panelTitle    = nullptr;
UiPanelDateTime *panelDateTime = nullptr;
UiPanelMetaData *panelMetaData = nullptr;
UiPanelRadio    *panelRadio    = nullptr;

// Definition der statischen Klassenvariable aus UiComponents.h
std::vector<UiPanel *> UiPanel::panels;

/**
 * Liefert den Lautstärke-Slider (Index 1 im Bedienpanel).
 */
static UiHslider *volumeSlider()
{
  return static_cast<UiHslider *>(panelRadio->getButtons().at(1));
}


// ============================================================================
//  Wiedergabe und Senderwahl
// ============================================================================

/**
 * Startet die Audio-Kette und spielt den Senderspeicher station mit der
 * angegebenen Lautstärke ab. Leere Speicher werden nicht gestartet.
 */
void startPlaying(int station, float loudness)
{
  savedvol = loudness;
  volumeSlider()->slideToValue(loudness);
  pubVolume(loudness);
  pubMute();

  if (!stationValid(station))
  {
    log_it("Speicher %d ist leer", station + 1);
    return;
  }

  if (audioRunning) stopPlaying();   // nie zweimal begin() ohne end()
  setStage(ST_STREAM_START);
  i2s.begin(config);
  dec.begin();
  volume.begin(config);
  volume.setVolume(mute ? 0 : loudness);
  url.begin(stations[station].url, "audio/mp3");
  audioRunning   = true;
  streamLastData = millis();     // Stream-Überwachung ab jetzt
}

/**
 * Stoppt Stream, Decoder und I2S-Ausgabe.
 * Nur wenn die Kette läuft: AudioTools 0.9.6 setzt den I2S-Kanal in end()
 * nicht auf NULL; ein zweites end() gibt ihn noch einmal frei -> Absturz.
 */
void stopPlaying()
{
  if (!audioRunning) return;
  audioRunning = false;
  setStage(ST_STREAM_STOP);
  url.end();
  volume.end();
  dec.end();
  i2s.end();
}

/**
 * Spielt den Türgong: zwei abklingende Glockentöne ("Ding-Dong", E5 und C5),
 * jeweils aus Grundton und zwei Obertönen, auf beiden Kanälen. Der Ton wird
 * mit einer Sinustabelle, Phasenzählern und Festkomma-Abklingkurven erzeugt
 * (gleicher Code wie beim StreamPlayerHA). Der Gong läuft über dieselbe
 * Lautstärkeregelung wie das Radio (level wie der Schieberegler), dauert etwa
 * 2,5 s und blockiert loop() so lange (Watchdog: 30 s).
 */
static void playBell(int levelPercent)
{
  setStage(ST_BELL);
  const bool resume = audioRunning;  // Stream danach fortsetzen?
  if (audioRunning) stopPlaying();

  const int RATE = 44100;
  i2s.begin(config);
  volume.begin(config);
  AudioInfo info(RATE, 2, 16);       // Stereo, links = rechts
  volume.setAudioInfo(info);
  volume.setVolume(constrain(levelPercent, 1, 100) / 100.0f);

  // Sinustabelle (einmalig, 256 Werte)
  static int16_t sine[256];
  static bool    sineReady = false;
  if (!sineReady)
  {
    for (int i = 0; i < 256; i++) sine[i] = (int16_t)(32767.0f * sinf(i * 2.0f * PI / 256.0f));
    sineReady = true;
  }

  // Teiltöne: Frequenz, Anteil (von 1024), Abklingzeit in ms, Einsatz in ms
  struct Partial { float freq; int32_t amp; int tauMs; int startMs; };
  const Partial P[] =
  {
    { 659.25f, 1024, 700,   0 },  { 1318.5f, 400, 300,   0 },  { 1984.0f, 150, 150,   0 },  // Ding
    { 523.25f, 1024, 900, 650 },  { 1046.5f, 400, 400, 650 },  { 1574.0f, 150, 200, 650 },  // Dong
  };
  const int NP = sizeof(P) / sizeof(P[0]);
  uint32_t phase[NP] = {0}, step[NP];
  int64_t  env[NP];                  // Hüllkurve, Q30
  int64_t  decay[NP];                // Faktor je Sample, Q30
  int32_t  startSample[NP];
  for (int k = 0; k < NP; k++)
  {
    step[k]        = (uint32_t)(P[k].freq / RATE * 4294967296.0f);
    env[k]         = 1LL << 30;
    decay[k]       = (int64_t)(expf(-1000.0f / (P[k].tauMs * (float)RATE)) * (1LL << 30));
    startSample[k] = P[k].startMs * RATE / 1000;
  }

  const int32_t TOTAL  = RATE * 2400 / 1000;   // 2,4 s Gong
  const int32_t ATTACK = RATE * 5 / 1000;      // 5 ms Einschwingen gegen Knacken
  int16_t buf[2 * 128];                        // 128 Stereo-Samples
  for (int32_t n = 0; n < TOTAL; )
  {
    int cnt = min<int32_t>(128, TOTAL - n);
    for (int i = 0; i < cnt; i++, n++)
    {
      int64_t acc = 0;
      for (int k = 0; k < NP; k++)
      {
        int32_t t = n - startSample[k];
        if (t < 0) continue;
        int32_t s = sine[phase[k] >> 24];
        phase[k] += step[k];
        int64_t e = env[k];
        if (t < ATTACK) e = e * t / ATTACK;
        acc += (int64_t)s * P[k].amp * e >> 40;  // s * amp/1024 * e/2^30
        env[k] = env[k] * decay[k] >> 30;
      }
      acc = acc * 45 / 100;                       // Reserve: zwei Töne überlappen
      int16_t v = (int16_t)constrain(acc, -32767, 32767);
      buf[2 * i] = v;                             // links
      buf[2 * i + 1] = v;                         // rechts
    }
    volume.write((const uint8_t *)buf, cnt * 4);
  }

  // Stille nachschieben, damit der Ausklang den I2S-Puffer ganz verlässt
  memset(buf, 0, sizeof(buf));
  for (int i = 0; i < RATE / 4 / 128; i++) volume.write((const uint8_t *)buf, sizeof(buf));

  volume.end();
  i2s.end();
  esp_task_wdt_reset();

  if (resume) startPlaying(currentStation, currentVolume);   // Lautstärke und Stumm wie vorher
}

/**
 * Übernimmt currentStation: Anzeige und MQTT aktualisieren und, falls das
 * Radio an ist, den neuen Stream starten.
 */
static void switchToCurrentStation()
{
  streamRetries = 0;
  streamFailed  = false;
  if (power)
  {
    stopPlaying();
    startPlaying(currentStation, currentVolume);
  }
  showCurrent();
  pubStation();
}

/** Setzt currentStation auf s (falls gültig) und schaltet um. */
static void selectStation(int s)
{
  if (s < 0) return;
  currentStation = s;
  switchToCurrentStation();
}

void firstStation() { selectStation(firstValidStation()); }
void lastStation()  { selectStation(lastValidStation()); }
void nextStation()  { selectStation(stepStation(currentStation, +1)); }
void prevStation()  { selectStation(stepStation(currentStation, -1)); }

/**
 * Speichert aktuellen Sender und Lautstärke als Startwerte ("store").
 */
void storePreference()
{
  prefs.begin("SETTINGS");
  prefs.putInt("STATION", currentStation);
  prefs.putFloat("VOLUME", currentVolume);
  prefs.end();
}

/**
 * Lädt die gespeicherten Startwerte und spielt den Sender ab ("recall").
 */
void recallPreferences()
{
  prefs.begin("SETTINGS");
  int s         = prefs.getInt("STATION");
  currentVolume = prefs.getFloat("VOLUME");
  prefs.end();
  if (!stationValid(s)) s = firstValidStation();
  if (s >= 0) currentStation = s;
  switchToCurrentStation();
}

/**
 * Zeigt Nummer (1..10) und Namen des aktuellen Senders im Bedienpanel an.
 */
void showCurrent()
{
  UiButton *station = panelRadio->getButtons().at(0);
  station->updateValue(currentStation + 1);
  station->clearLabel();
  station->setLabel(stationValid(currentStation) ? stations[currentStation].name : "(leer)");

  log_it("Current Station: %d %s --> %s", currentStation + 1,
         stations[currentStation].name, stations[currentStation].url);
}

/**
 * Schaltet die Wiedergabe ein oder aus (Taster, Webseite und MQTT).
 * Im ausgeschalteten Zustand ist auch die Hintergrundbeleuchtung aus.
 */
static void setPower(bool on)
{
  if (on == power) { pubPower(); return; }
  power = on;
  if (on)
  {
    streamRetries = 0;
    streamFailed  = false;
    startPlaying(currentStation, currentVolume);
    lcd.setBrightness(255);
  }
  else
  {
    stopPlaying();
    lcd.setBrightness(0);
    mqttPub(T.title,  "");
    mqttPub(T.stream, "");
  }
  pubPower();
}

/**
 * Stummschalten bzw. Stummschaltung aufheben (Touch und MQTT).
 * Beim Aufheben wird die vorherige Lautstärke (savedvol) wiederhergestellt.
 */
static void setMute(bool on)
{
  float vol = on ? 0 : savedvol;
  volumeSlider()->slideToValue(vol);
  volume.setVolume(vol);
  mute = on;
  pubMute();
}

/**
 * Neue Lautstärke 0.0 .. 1.0 (MQTT); hebt eine Stummschaltung auf.
 */
static void setVolumeLevel(float vol)
{
  if (vol < 0) vol = 0;
  if (vol > 1) vol = 1;
  volumeSlider()->slideToValue(vol);
  volume.setVolume(vol);
  currentVolume = vol;   // bleibt beim Senderwechsel erhalten
  savedvol      = vol;   // Ziel für "Mute OFF"
  if (mute)
  {
    mute = false;
    pubMute();
  }
  pubVolume(vol);
}

/**
 * Nach einer Änderung der Senderspeicher: sichern, an HA melden und die
 * Wiedergabe anpassen.
 * @param changed     Bitmaske der geänderten Speicher (Name oder URL)
 * @param urlChanged  Bitmaske der Speicher mit geänderter URL
 */
static void stationsUpdated(uint16_t changed, uint16_t urlChanged)
{
  if (!changed) return;

  for (int i = 0; i < NUM_STATIONS; i++)
  {
    if (!(changed & (1 << i))) continue;
    saveStation(i);
    pubSlot(i);
  }
  if (client.connected()) haPublishStationSelect(client);   // neue Auswahlliste

  if (!stationValid(currentStation))
  {
    // aktueller Speicher wurde geleert -> nächsten belegten nehmen
    int s = firstValidStation();
    if (s >= 0) currentStation = s;
    switchToCurrentStation();
  }
  else if (urlChanged & (1 << currentStation))
  {
    switchToCurrentStation();   // neuer Stream für den laufenden Speicher
  }
  else
  {
    showCurrent();              // nur der Name hat sich geändert
    pubStation();
  }
}

/**
 * Ändert Name oder URL eines Speichers (aus Home Assistant).
 */
static void updateSlot(int i, const char *field, const char *value)
{
  bool isName = strcmp(field, "name") == 0;
  bool isUrl  = strcmp(field, "url")  == 0;
  if (!isName && !isUrl) return;

  xSemaphoreTake(stationMutex, portMAX_DELAY);
  if (isName) copyStr(stations[i].name, value, sizeof(stations[i].name));
  else        copyStr(stations[i].url,  value, sizeof(stations[i].url));
  xSemaphoreGive(stationMutex);

  stationsUpdated(1 << i, isUrl ? (1 << i) : 0);
}


/**
 * Kopiert Audiodaten und überwacht dabei den Stream. Bleiben die Daten
 * STREAM_STALL_MS lang aus (Server weg, WLAN-Aussetzer, Verbindung hängt),
 * wird der Stream neu aufgebaut. Nach STREAM_MAX_RETRIES Fehlversuchen gibt
 * das Radio auf und zeigt "Sender nicht erreichbar", bis ein Sender gewählt
 * oder das Radio aus- und eingeschaltet wird.
 */
static void copyAndWatchStream()
{
  if (!power || streamFailed || !stationValid(currentStation)) return;

  if (copier.copy() > 0)
  {
    streamLastData = millis();
    streamRetries  = 0;
    return;
  }

  if (millis() - streamLastData < STREAM_STALL_MS) return;

  if (streamRetries < STREAM_MAX_RETRIES)
  {
    streamRetries++;
    log_it("Stream: seit %lu ms keine Daten, Neustart %d/%d",
           STREAM_STALL_MS, streamRetries, STREAM_MAX_RETRIES);
    stopPlaying();
    startPlaying(currentStation, currentVolume);   // setzt streamLastData
  }
  else
  {
    log_it("Stream: aufgegeben");
    streamFailed = true;
    stopPlaying();
    panelMetaData->show();
    panelMetaData->panelText(5, 18, "Sender nicht erreichbar", TFT_RED, Calibri12pt8b);
    panelMetaData->panelText(5, 38, stations[currentStation].name, TFT_BLACK, Calibri8pt8b);
    mqttPub(T.title, "Sender nicht erreichbar");
  }
}


// ============================================================================
//  Callbacks
// ============================================================================

/**
 * Wird vom MQTT-Client für jede empfangene Nachricht aufgerufen (aus loop()).
 * Topic und Payload werden zuerst kopiert: PubSubClient benutzt denselben
 * Puffer auch zum Senden, ein publish() würde sie sonst überschreiben.
 */
void receivedCallback(char *topic, byte *payload, unsigned int length)
{
  char t[TOPIC_LEN + 16];
  char msg[STATION_URL_LEN + 1];
  copyStr(t, topic, sizeof(t));
  unsigned int n = (length < sizeof(msg) - 1) ? length : sizeof(msg) - 1;
  memcpy(msg, payload, n);
  msg[n] = '\0';

  auto is = [&t](const char *other) { return strcmp(t, other) == 0; };

  log_it("MQTT <- %s = %s", t, msg);

  // Home Assistant wurde (neu) gestartet -> alles neu anmelden
  if (is(HA_STATUS_TOPIC))
  {
    if (strcmp(msg, "online") == 0) haDiscoveryPending = true;
    return;
  }

  // Kurz nach dem Verbinden: retained Befehle verwerfen
  // (Differenz als long, damit auch der millis()-Überlauf richtig behandelt wird)
  if ((long)(millis() - mqttIgnoreUntil) < 0)
  {
    log_it("         *** ignored ***");
    return;
  }

  if (is(T.powerSet))
  {
    if (strcmp(msg, "ON")  == 0) setPower(true);
    if (strcmp(msg, "OFF") == 0) setPower(false);
  }
  else if (is(T.muteSet))
  {
    if (strcmp(msg, "ON")  == 0) setMute(true);
    if (strcmp(msg, "OFF") == 0) setMute(false);
  }
  else if (is(T.volumeSet))
  {
    setVolumeLevel(atof(msg) / 100.0f);
  }
  else if (is(T.stationSet))
  {
    int s = stationFromLabel(msg);
    if (s >= 0) selectStation(s);
    else        pubStation();         // unbekannt: HA auf den echten Wert zurücksetzen
  }
  else if (is(T.nextPress))
  {
    nextStation();
  }
  else if (is(T.prevPress))
  {
    prevStation();
  }
  else if (is(T.bellPress))
  {
    // HA-Taste sendet "PRESS"; eine Zahl 1..100 legt die Lautstärke fest
    int level = atoi(msg);
    bellRequest = (level >= 1 && level <= 100) ? level : BELL_VOLUME_DEFAULT;
  }
  else
  {
    // <base>/slot/<nr>/<feld>/set
    size_t pl = strlen(T.slotPrefix);
    int    nr;
    char   field[8];
    if (strncmp(t, T.slotPrefix, pl) == 0 &&
        sscanf(t + pl, "%d/%7[^/]/set", &nr, field) == 2 &&
        nr >= 1 && nr <= NUM_STATIONS)
    {
      updateSlot(nr - 1, field, msg);
    }
  }
}

/**
 * Wird von ICYStream aufgerufen, wenn neue Metadaten im Stream ankommen.
 * Der Titel hat meist die Form "Interpret - Titel" und wird auf zwei Zeilen
 * angezeigt. Titel und Stream-Name gehen zusätzlich an MQTT.
 */
void cbShowMetaData(MetaDataType info, const char *str, int len)
{
  String txt;
  String txt2;
  String data = String(str);
  int indexDash;

  switch (info)
  {
    case MetaDataType::Title:
      log_i("%s", str);
      data.trim();
      indexDash = data.indexOf(" -");
      panelMetaData->show();

      if (indexDash > 0)
      {
        // "Interpret - Titel": Interpret gross, Titel klein darunter
        txt  = data.substring(0, indexDash);
        txt2 = data.substring(indexDash + 2);
        txt2.trim();
        panelMetaData->panelText(5, 18, txt,  TFT_BLACK, Calibri12pt8b);
        panelMetaData->panelText(5, 38, txt2, TFT_BLACK, Calibri8pt8b);
      }
      else
      {
        // ohne Trenner: ganzer Text in einer Zeile
        panelMetaData->panelText(5, 18, data, TFT_BLACK, Calibri12pt8b);
      }

      mqttPub(T.title, data.c_str());   // unverändert an HA, z.B. "Interpret - Titel"
      break;

    case MetaDataType::Name:
      log_i("%s", str);
      mqttPub(T.stream, str);
      break;

    default:
      break;
  }
}

/**
 * Auswertung einer Berührung im Bedienpanel. Nur bei eingeschaltetem Gerät.
 */
void UiPanelRadio::handleKeys(int x, int y, bool newPress)
{
  if (!power) return;

  for (int i = 0; i < _btns.size(); i++)
  {
    if (!_btns.at(i)->touched(x, y)) continue;

    // Tasten lösen nur einmal pro Berührung aus, der Slider folgt dem Finger
    if (i != 1 && !newPress) continue;

    log_i("Key pressed: %d", i);
    switch (i)
    {
      case 0:   // Sendernummer: Mute umschalten
        setMute(!mute);
        break;

      case 1:   // Lautstärke-Slider
      {
        double loudness;
        UiHslider *slider = (UiHslider *)_btns.at(i);
        slider->slideToPosition(x);
        slider->getValue(loudness);
        if ((float)loudness == currentVolume) break;   // unverändert: nichts senden
        currentVolume = (float)loudness;
        savedvol      = currentVolume;
        volume.setVolume(currentVolume);
        pubVolume(currentVolume);
        break;
      }

      case 2: firstStation();      break;   // "<<"
      case 3: prevStation();       break;   // "<"
      case 4: nextStation();       break;   // ">"
      case 5: lastStation();       break;   // ">>"
      case 6: storePreference();   break;   // "store"
      case 7: recallPreferences(); break;   // "recall"
    }
  }
}

/**
 * Aktualisiert Uhrzeit und Datum aus der (per NTP gestellten) RTC.
 */
void UiPanelDateTime::updateDateTime()
{
  tm   rtcTime;
  char buf[12];

  getLocalTime(&rtcTime);
  strftime(buf, sizeof(buf), "%T", &rtcTime);         // hh:mm:ss
  _theTime->updateValue(buf);
  strftime(buf, sizeof(buf), "%d.%m.%Y", &rtcTime);   // TT.MM.JJJJ
  _theDate->updateValue(buf);
}


// ============================================================================
//  Eingaben der Webseite übernehmen
// ============================================================================

/**
 * Übernimmt in loop() die Eingaben der Konfigurationsseite (WebConfig.cpp),
 * deren Handler in einem anderen Task laufen.
 */
static void processWebRequests()
{
  // Senderspeicher
  if (webReq.stationsChanged)
  {
    uint16_t changed = 0, urlChanged = 0;
    xSemaphoreTake(stationMutex, portMAX_DELAY);
    webReq.stationsChanged = false;
    for (int i = 0; i < NUM_STATIONS; i++)
    {
      const Station &p = webReq.pendingStations[i];
      if (strcmp(p.name, stations[i].name) != 0) changed |= 1 << i;
      if (strcmp(p.url,  stations[i].url)  != 0) { changed |= 1 << i; urlChanged |= 1 << i; }
      stations[i] = p;
    }
    xSemaphoreGive(stationMutex);
    stationsUpdated(changed, urlChanged);
  }

  // Speicher abspielen (schaltet bei Bedarf ein)
  int s = webReq.playSlot;
  if (s >= 0)
  {
    webReq.playSlot = -1;
    if (stationValid(s))
    {
      currentStation = s;
      if (power) switchToCurrentStation();
      else       { showCurrent(); pubStation(); setPower(true); }
    }
  }

  // Türgong testen
  if (webReq.bell)
  {
    webReq.bell = false;
    bellRequest = BELL_VOLUME_DEFAULT;
  }

  // MQTT-Zugang / Gerätename: speichern und neu starten
  if (webReq.mqttChanged)
  {
    webReq.mqttChanged = false;
    mqttCfg = webReq.pendingMqtt;
    saveMqttConfig();
    restartAt = millis() + 1500;
  }

  // WLAN-Daten löschen und neu starten (-> AutoConnectAP)
  if (webReq.wifiReset)
  {
    webReq.wifiReset = false;
    prefs.begin("credentials");
    prefs.clear();
    prefs.end();
    restartAt = millis() + 1500;
  }

  if (restartAt && (long)(millis() - restartAt) >= 0)
  {
    if (client.connected())
    {
      client.publish(T.avail, "offline", true);
      client.disconnect();
    }
    ESP.restart();
  }

  // Anzeige auf der Webseite
  webStatus.mqttConnected  = client.connected();
  webStatus.power          = power;
  webStatus.currentStation = currentStation;
}


// ============================================================================
//  Initialisierung
// ============================================================================

/**
 * Konfiguriert die I2S-Ausgabe und registriert den Metadaten-Callback.
 */
void initAudio()
{
  AudioLogger::instance().begin(Serial, AudioLogger::Error);
  url.setMetadataCallback(cbShowMetaData);

  config = i2s.defaultConfig(TX_MODE);
  config.pin_bck  = I2S_BCKL;
  config.pin_ws   = I2S_WSEL;
  config.pin_data = I2S_DOUT;

  if (power) startPlaying(currentStation, currentVolume);
}

/**
 * Stellt Zeitzone und NTP-Server für die interne Uhr ein.
 */
void initRTC()
{
  configTzTime(TIME_ZONE, NTP_SERVER_POOL);
}

/**
 * Legt alle Panels an, zeigt sie an und setzt Sender und Lautstärke.
 */
void initPanels()
{
  panelTitle    = new UiPanelTitle   (lcd, 0,   0, lcd.width(), 35,                TFT_SKYBLUE, false);
  panelDateTime = new UiPanelDateTime(lcd, 0,  35, lcd.width(), 30,                DARKERGREY,  false);
  panelMetaData = new UiPanelMetaData(lcd, 0,  65, lcd.width(), 50,                TFT_SILVER,  false);
  panelRadio    = new UiPanelRadio   (lcd, 0, 115, lcd.width(), lcd.height() - 115, TFT_SKYBLUE, false);

  // Liste aller Panels, z.B. zum Neuzeichnen nach dem Schliessen des Keypads
  UiPanel::panels = { panelTitle, panelDateTime, panelMetaData, panelRadio };

  UiButton *station = panelRadio->getButtons().at(0);
  station->updateValue(currentStation + 1);
  station->setLabel(stationValid(currentStation) ? stations[currentStation].name : "(leer)");

  UiHslider *s = volumeSlider();
  s->setRange(0.0, 1.0);
  s->slideToValue(currentVolume);
}


// ============================================================================
//  setup() und loop()
// ============================================================================

void setup()
{
  captureLastStage();             // vor allem anderen: wo hing loop() vor dem Neustart?
  pinMode(buttonPin, INPUT);
  Serial.begin(115200);

  // Display initialisieren. Zum Kalibrieren des Touchpads stattdessen:
  // initDisplay(lcd, static_cast<uint8_t>(ROTATION::LANDSCAPE_USB_RIGHT), &defaultFont, calibrateTouchPad);
  initDisplay(lcd, static_cast<uint8_t>(ROTATION::LANDSCAPE_USB_LEFT));

  loadConfig();                                    // Senderspeicher, MQTT, Gerätename
  buildTopics();
  initPrefs();                                     // Startsender und -lautstärke
  if (!stationValid(currentStation))
  {
    int s = firstValidStation();
    currentStation = s >= 0 ? s : 0;
  }
  printPrefs();
  restoreRuntimeState();                           // nach Absturz/Neustart: vorherigen Zustand übernehmen

  initESP32AutoConnect(server, prefs, hostName);   // WLAN verbinden (ggf. Portal, wartet)
  WiFi.setSleep(false);                            // kein Modem-Sleep: gleichmäßiger Datenfluss beim Streamen
  initWebConfig(server);                           // Konfigurationsseite http://<IP>/
  Serial.printf("Konfiguration: http://%s/  MQTT-Basis: %s  Letzter Neustart: %s\n",
                WiFi.localIP().toString().c_str(), nodeId, resetReasonText());

  initPanels();
  lcd.touch()->init();
  initRTC();

  // MQTT: ein Verbindungsversuch, danach übernimmt loop() das Wiederverbinden
  client.setServer(mqttCfg.host, mqttCfg.port);
  client.setBufferSize(MQTT_BUFFER_SIZE);
  client.setSocketTimeout(5);                      // max. 5 s warten (Standard 15 s = Watchdog-Zeit)
  client.setCallback(receivedCallback);
  tryMqttConnect();

  // Audio vorbereiten. Nach dem Einschalten ist power == false (Radio aus);
  // nach einem Absturz/Neustart ggf. true, dann spielt der Sender sofort.
  initAudio();
  if (mute) volumeSlider()->slideToValue(0.0);      // wiederhergestellte Stummschaltung anzeigen
  lcd.setBrightness(power ? 255 : 0);

  mqttIgnoreUntil = millis() + MQTT_IGNORE_TIME;   // retained Befehle beim Start verwerfen
  waitDateTime.begin();

  // Watchdog erst jetzt: WLAN-Portal und Verbindungsaufbau dürfen dauern
  initWatchdog();
}


void loop()
{
  int x, y;
  unsigned long currentMillis = millis();

  // Ein/Aus-Taster: schaltet beim Loslassen um (Flanke HIGH -> LOW)
  setStage(ST_BUTTON);
  if (digitalRead(buttonPin) == HIGH)
  {
    BtnState = HIGH;
  }
  else if (BtnState == HIGH)
  {
    log_it("Pressed");
    BtnState = LOW;
    setPower(!power);
  }

  // Alle 10 s: Hintergrundbeleuchtung passend zu power setzen
  setStage(ST_STATUS);
  if (currentMillis - status_previousMillis >= status_interval)
  {
    status_previousMillis = currentMillis;
    lcd.setBrightness(power ? 255 : 0);
    log_it("Heap frei %u, groesster Block %u, minimal %u",
           ESP.getFreeHeap(), ESP.getMaxAllocHeap(), ESP.getMinFreeHeap());
  }

  // Jede Minute: IP und WLAN-Signal an HA
  static unsigned long lastDiag = 0;
  if (currentMillis - lastDiag >= DIAG_INTERVAL)
  {
    lastDiag = currentMillis;
    pubDiagnostics();
  }

  // Uhrzeit jede Sekunde aktualisieren
  setStage(ST_CLOCK);
  if (!panelDateTime->isHidden() && waitDateTime.isOver())
  {
    panelDateTime->updateDateTime();
  }

  // Touch auswerten, ohne loop() anzuhalten (sonst läuft der Audiopuffer leer).
  // Abfrage alle TOUCH_POLL_MS; eine Berührung gilt erst als beendet, wenn
  // TOUCH_RELEASE_MS lang nichts gemessen wurde (Prellen des Touch-Controllers).
  setStage(ST_TOUCH);
  static unsigned long lastTouchPoll = 0;
  static unsigned long lastTouchSeen = 0;
  static bool          touchActive   = false;
  if (currentMillis - lastTouchPoll >= TOUCH_POLL_MS)
  {
    lastTouchPoll = currentMillis;
    if (getMappedTouch(lcd, x, y))
    {
      bool newPress = !touchActive;
      touchActive   = true;
      lastTouchSeen = currentMillis;
      if (!panelRadio->isHidden()) panelRadio->handleKeys(x, y, newPress);
    }
    else if (touchActive && currentMillis - lastTouchSeen >= TOUCH_RELEASE_MS)
    {
      touchActive = false;
    }
  }

  // Audiodaten vom Stream zum Decoder kopieren
  setStage(ST_STREAM_READ);
  copyAndWatchStream();

  // MQTT: Verbindung halten und eingehende Nachrichten verarbeiten
  setStage(ST_MQTT_CONNECT);
  mqttReconnectIfNeeded();
  setStage(ST_MQTT_LOOP);
  client.loop();
  if (haDiscoveryPending && client.connected())
  {
    setStage(ST_DISCOVERY);
    haDiscoveryPending = false;
    haPublishDiscovery(client);
    publishAllStates();
  }

  // Eingaben der Konfigurationsseite
  setStage(ST_WEB);
  processWebRequests();

  // Türklingel (von MQTT oder Webseite angefordert)
  if (bellRequest > 0)
  {
    int level   = bellRequest;
    bellRequest = 0;
    playBell(level);
  }

  // Watchdog zurücksetzen
  saveRuntimeState();
  esp_task_wdt_reset();
}
