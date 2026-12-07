# Home-Assistant Internetradio mit CYD

![Radio Lala – Internetradio mit CYD](Bauanleitung/bilder/projektbild.png)

Internetradio auf dem **ESP32-2432S028R** („Cheap Yellow Display", CYD) mit Touch-Bedienung, 10 Senderspeichern, Konfigurationsseite im Browser und vollständiger **Home-Assistant-Einbindung per MQTT-Autodiscovery**.

Der MP3-Stream eines Senders wird aus dem Internet geladen, auf dem ESP32 dekodiert und über I2S an einen externen DAC bzw. Verstärker ausgegeben. Interpret und Titel (ICY-Metadaten) erscheinen auf dem Display und in Home Assistant.

**Nachbau:** Eine ausführliche Bauanleitung mit Fotos, Schaltplan, Stückliste und 3D-Druck-Gehäuse liegt im Ordner [Bauanleitung](Bauanleitung/) ([PDF](Bauanleitung/Radio_Lala_Bauanleitung.pdf)).

Das Projekt basiert auf dem Internetradio von **Charles Geiser** (<https://www.dodeka.ch>) und der Bibliothek **arduino-audio-tools** von **Phil Schatzmann**, siehe [Danksagung](#danksagung-und-quellen).

---

## Inhalt

1. [Funktionen](#funktionen)
2. [Teileliste](#teileliste)
3. [Verdrahtung](#verdrahtung)
4. [Software einrichten](#software-einrichten)
5. [Hochladen](#hochladen)
6. [Erste Inbetriebnahme](#erste-inbetriebnahme)
7. [Bedienung am Gerät](#bedienung-am-gerät)
8. [Konfigurationsseite im Browser](#konfigurationsseite-im-browser)
9. [Home Assistant](#home-assistant)
10. [MQTT-Topics](#mqtt-topics)
11. [Sender finden und eintragen](#sender-finden-und-eintragen)
12. [Anpassungen im Quelltext](#anpassungen-im-quelltext)
13. [Fehlersuche](#fehlersuche)
14. [Danksagung und Quellen](#danksagung-und-quellen)

---

## Funktionen

- MP3-Internetradio (HTTP-Streams) mit Ausgabe über I2S an einen externen DAC
- Touch-Bedienung: Senderwahl, Lautstärke, Stummschalten, Startsender speichern
- Anzeige von Uhrzeit/Datum (NTP) sowie Interpret und Titel des laufenden Stücks
- **10 frei belegbare Senderspeicher**, änderbar auf der Webseite des Radios und in Home Assistant
- **Einrichtungsportal**: Beim ersten Start werden WLAN, Gerätename und MQTT-Zugang im Browser eingegeben – kein Eintrag im Quelltext nötig
- **Konfigurationsseite** `http://<IP-des-Radios>/` für Sender, MQTT und WLAN
- **Home Assistant**: Alle Bedienelemente und Anzeigen erscheinen automatisch als Gerät (MQTT-Discovery)
- **Türklingel**: Auf Befehl aus Home Assistant spielt das Radio einen Gong, auch wenn es aus oder stumm ist (siehe [Türklingel durchleiten](#türklingel-durchleiten))
- Optionaler Ein/Aus-Taster
- Robustheit: Stream-Überwachung mit automatischem Neuaufbau, Task-Watchdog, Last-Will-Verfügbarkeit in HA, Anzeige des letzten Neustartgrunds samt Programmstelle; nach einem Absturz läuft das Radio mit Sender, Lautstärke und Ein/Aus-Zustand wie vorher weiter

---

## Teileliste

| Anzahl | Teil | Bemerkung |
|---|---|---|
| 1 | ESP32-2432S028R („CYD") | Version mit Micro-USB oder USB-C, 2,8"-Display ILI9341, Touch XPT2046 |
| 1 | I2S-DAC bzw. -Verstärker | **entweder** UDA1334A (Kopfhörer/Line-Out) **oder** 1–2 × MAX98357A (Lautsprecher direkt) |
| 1–2 | Lautsprecher 4–8 Ω, 3 W | nur mit MAX98357A |
| 1 | Taster (Schließer) + Widerstand 10 kΩ | optional, Ein/Aus |
| – | Kabel, Stecker für CN1/P3 | die CYDs werden meist mit passenden JST-1.25-Kabeln geliefert |
| 1 | Netzteil 5 V, ≥ 1 A | über USB |

Der **interne DAC** des ESP32 kann nicht genutzt werden: Sein Ausgang GPIO 25 ist auf dem CYD der Takt des Touch-Controllers.

---

## Verdrahtung

### I2S-Signale

| Signal | ESP32-GPIO | Anschluss auf dem CYD | UDA1334A | MAX98357A |
|---|---|---|---|---|
| BCLK (Bittakt) | **27** | Stecker **CN1** | BCLK | BCLK |
| WS / LRCLK (Kanaltakt) | **4** | Pad der **roten RGB-LED** (siehe unten) | WSEL | LRC |
| DOUT (Daten) | **22** | Stecker **P3** oder **CN1** | DIN | DIN |
| 3,3 V | – | CN1 | Vin | – |
| 5 V | – | USB-5V / Pad „VIN" | – | Vin |
| GND | – | CN1 / P3 | GND | GND |

**Warum GPIO 4 für WS?** Auf dem CYD sind fast alle Pins belegt (Display, Touch, SD-Karte, RGB-LED). GPIO 21 auf P3 steuert die Hintergrundbeleuchtung und darf **nicht** für I2S benutzt werden. GPIO 4 ist die Kathode der roten LED (über einen Vorwiderstand, aktiv LOW). An das Pad des Vorwiderstands auf der Rückseite der Platine lässt sich ein dünner Draht löten.
- Die rote LED glimmt dann im Takt von WS leicht mit. Das ist harmlos.
- Wer das nicht möchte, entfernt den Vorwiderstand und lötet am ESP32-seitigen Pad an.
- GPIO 4 ist kein Strapping-Pin und beeinflusst den Bootvorgang nicht.

### MAX98357A (Lautsprecher)

Für Stereo werden zwei Module benötigt, beide an denselben drei I2S-Leitungen. Der Kanal wird über einen Widerstand am Pin **SD** gewählt:

| Modul | Widerstand von 5 V nach SD | Kanal |
|---|---|---|
| 1 | 560 kΩ | rechts |
| 2 | 180 kΩ | links |

Mit nur einem Modul ohne Widerstand wird (L+R)/2, also Mono, ausgegeben. Der Pin **Gain** kann offen bleiben (9 dB).

### UDA1334A (Kopfhörer / Line-Out)

Die drei I2S-Leitungen wie in der Tabelle anschließen. Vin an 3,3 V, GND an GND. Der Ton kommt an der 3,5-mm-Klinkenbuchse des Moduls heraus.

### Ein/Aus-Taster (optional)

GPIO 35 (Stecker **P3**) ist ein reiner Eingang ohne internen Pull-Widerstand:

```
3,3 V ──[ Taster ]──┬── GPIO 35
                    │
                  [10 kΩ]
                    │
                   GND
```

Gedrückt = HIGH. Umgeschaltet wird beim Loslassen.

### Belegung der CYD-Stecker (zur Orientierung)

| Stecker | Pins |
|---|---|
| P3 | GND, GPIO 35, GPIO 22, GPIO 21 (Hintergrundbeleuchtung – nicht verwenden!) |
| CN1 | GND, GPIO 22, GPIO 27, 3,3 V |

Pinout-Übersicht: <https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/main/PINS.md>

---

## Software einrichten

### 1. Arduino IDE und ESP32-Boardpaket

1. **Arduino IDE 2.x** installieren.
2. *Datei → Einstellungen → Zusätzliche Boardverwalter-URLs*:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. *Werkzeuge → Board → Boardverwalter*: **„esp32" von Espressif Systems** installieren, Version **3.x** (getestet mit **3.3.12**).

### 2. Bibliotheken

Über *Werkzeuge → Bibliotheken verwalten* bzw. als ZIP von GitHub (*Sketch → Bibliothek einbinden → .ZIP-Bibliothek hinzufügen*):

| Bibliothek | getestete Version | Quelle |
|---|---|---|
| **audio-tools** (arduino-audio-tools) | 0.9.6 | <https://github.com/pschatzmann/arduino-audio-tools> (ZIP) |
| **libhelix** (arduino-libhelix) | 0.1 | <https://github.com/pschatzmann/arduino-libhelix> (ZIP) |
| **LovyanGFX** | 1.2.x | Bibliotheksverwalter |
| **ESP Async WebServer** (ESP32Async) | 3.12.0 | Bibliotheksverwalter |
| **Async TCP** (ESP32Async) | 3.5.0 | Bibliotheksverwalter (wird mit dem WebServer vorgeschlagen) |
| **PubSubClient** (Nick O'Leary) | 2.8 | Bibliotheksverwalter |
| **ArduinoJson** (Benoit Blanchon) | 7.x | Bibliotheksverwalter |

Hinweise:
- Bei ESP Async WebServer und Async TCP die Varianten von **ESP32Async** nehmen, nicht die älteren Forks von „me-no-dev". Die ESP8266-Bibliothek *ESPAsyncTCP* wird nicht benötigt.
- **Nicht** benötigt werden TFT_eSPI, lvgl oder XPT2046_Touchscreen: Display und Touch laufen über LovyanGFX.
- Wird `AudioCodecs/CodecMP3Helix.h` beim Kompilieren nicht gefunden, zeigt der Sketchbook-Ordner in den IDE-Einstellungen nicht auf den Ordner, in dem die Bibliotheken liegen.

### 3. Board-Einstellungen (Menü *Werkzeuge*)

| Einstellung | Wert |
|---|---|
| Board | **ESP32 Dev Module** |
| Partition Scheme | **Huge APP (3MB No OTA/1MB SPIFFS)** – zwingend, das Programm ist ca. 1,3 MB groß |
| Upload Speed | 921600 (bei Problemen 460800) |
| Erase All Flash Before Sketch Upload | **Disabled** (sonst gehen WLAN, Sender und MQTT-Daten verloren) |
| Port | COM-Port des CYD (USB-Chip CH340 – ggf. Treiber installieren) |

---

## Hochladen

1. Das Projekt in den Sketchbook-Ordner holen. **Der Ordner muss `CYD_InternetRadio` heißen** – genau wie die `.ino`-Datei, sonst verweigert die Arduino IDE das Öffnen. Beim Klonen deshalb den Zielordner angeben:
   ```
   git clone https://github.com/gaga202/Home-Assistant-Internetradio-mit-CYD.git CYD_InternetRadio
   ```
   Beim Herunterladen als ZIP den entpackten Ordner entsprechend umbenennen.
2. `CYD_InternetRadio.ino` in der Arduino IDE öffnen.
3. Optional die Anpassungen aus [Anpassungen im Quelltext](#anpassungen-im-quelltext) vornehmen.
4. **Hochladen** (Pfeil-Symbol). Kompilieren dauert beim ersten Mal einige Minuten.
5. Optional den seriellen Monitor mit **115200 Baud** öffnen. Dort erscheinen die IP-Adresse, die MQTT-Basis und der Grund des letzten Neustarts.

**Zugangsdaten müssen nicht in den Quelltext.** In `Config.cpp` stehen für den MQTT-Zugang nur leere Platzhalter (`DEFAULT_MQTT_HOST`, `DEFAULT_MQTT_USER`, `DEFAULT_MQTT_PASS`). Alles Nötige wird beim ersten Start im Browser eingegeben und im Flash des ESP32 gespeichert. Diese Daten bleiben auch bei späterem Hochladen einer neuen Version erhalten.

---

## Erste Inbetriebnahme

### 1. Einrichtungsportal

Beim allerersten Start (noch keine WLAN-Daten gespeichert) öffnet das Radio einen offenen Access Point. Auf dem Display steht eine Anleitung.

1. Mit dem Handy oder Laptop mit dem WLAN **`AutoConnectAP`** verbinden.
2. Im Browser **<http://192.168.4.1>** öffnen.
3. Ausfüllen:

   | Feld | Bedeutung |
   |---|---|
   | SSID | dein WLAN aus der Liste (nur 2,4 GHz; das WLAN muss ein Passwort haben) |
   | Password | WLAN-Passwort |
   | Gerätename | Name in Home Assistant, z.B. `Wohnzimmer Radio`. Daraus werden auch der WLAN-Hostname (`Wohnzimmer-Radio`) und die MQTT-Basis (`wohnzimmer_radio`) gebildet. Umlaute und Sonderzeichen werden dabei zu Trennzeichen, also besser vermeiden. |
   | Broker | IP oder Hostname des MQTT-Brokers, z.B. `192.168.1.10`. **Leer lassen = ohne MQTT/Home Assistant.** |
   | Port | normalerweise `1883` |
   | Benutzer / Passwort | Zugang zum Broker (leer = anonym) |

4. **Absenden.** Das Radio speichert die Daten, startet neu und verbindet sich mit dem WLAN.

### 2. IP-Adresse herausfinden

- Sie steht im seriellen Monitor (115200 Baud) in der Zeile „Konfiguration: http://…/",
- oder in der Geräteliste des Routers (Hostname = Gerätename),
- oder in Home Assistant beim Gerät unter *Diagnose → IP-Adresse*.

Am besten vergibst du im Router eine feste IP für das Radio.

### 3. Sender prüfen

Beim ersten Start sind 7 deutsche Sender vorbelegt. Auf **http://&lt;IP&gt;/** lassen sie sich ändern (siehe [Konfigurationsseite](#konfigurationsseite-im-browser)).

### 4. Einschalten

Nach dem Einstecken startet das Radio **ausgeschaltet** (Display dunkel). Nach einem Absturz oder einem Neustart durch die Software (z.B. nach Änderung der MQTT-Einstellungen) läuft es dagegen mit demselben Sender, derselben Lautstärke und demselben Ein/Aus-Zustand weiter wie vorher. Einschalten auf eine dieser Arten:
- mit dem Ein/Aus-Taster,
- in Home Assistant mit dem Schalter *Ein/Aus*,
- auf der Konfigurationsseite mit ▶ neben einem Sender.

---

## Bedienung am Gerät

Display im Querformat, USB-Buchse links:

```
┌──────────────────────────────────────┐
│ Titelzeile                           │
├──────────────────────────────────────┤
│ 12:34:56                  01.12.2026 │
├──────────────────────────────────────┤
│ Interpret                            │
│ Titel                                │
├──────────────────────────────────────┤
│ [ 3 ] Sendername                     │
│ [recall]   ───────●───────  Volume   │
│ [store] [<<] [<] [>] [>>]  Stations  │
└──────────────────────────────────────┘
```

| Element | Funktion |
|---|---|
| **[ 3 ]** (Speichernummer) | Antippen = Stummschalten ein/aus |
| **Volume**-Regler | Lautstärke (mit dem Finger ziehen) |
| **<** / **>** | vorheriger / nächster belegter Senderspeicher (leere Speicher werden übersprungen) |
| **<<** / **>>** | erster / letzter belegter Speicher |
| **store** | aktuellen Sender und Lautstärke als Startwerte speichern |
| **recall** | gespeicherte Startwerte wieder laden |

Der Touch reagiert nur bei eingeschaltetem Radio.

Ist ein Sender nicht erreichbar, versucht das Radio den Stream bis zu dreimal neu aufzubauen (nach je 10 s ohne Daten). Danach zeigt es **„Sender nicht erreichbar"**. Ein Senderwechsel oder Aus/Ein startet einen neuen Versuch.

---

## Konfigurationsseite im Browser

**http://&lt;IP-des-Radios&gt;/** (in Home Assistant auch über *Gerät → Besuchen*)

- **Senderspeicher 1–10**: Name und Stream-URL eintragen und mit *Sender speichern* übernehmen. Ein Speicher ohne URL gilt als leer. Mit **▶** wird ein Speicher sofort abgespielt (das Radio schaltet sich dabei ein). Der aktuell laufende Speicher ist hervorgehoben.
  - **🔔** neben *Sender speichern* spielt den Türgong zum Testen.
  - Bei einer `https://`-URL erscheint eine Warnung mit einem Knopf, der die URL auf `http://` umstellt (siehe [Fehlersuche](#fehlersuche)).
- **MQTT / Home Assistant**: Gerätename, Broker, Port, Benutzer, Passwort. Ein leeres Passwortfeld behält das gespeicherte Passwort. Nach dem Speichern startet das Radio neu.
- **WLAN**: *WLAN neu einrichten* löscht die WLAN-Daten. Das Radio startet dann wieder als `AutoConnectAP` (siehe [Erste Inbetriebnahme](#erste-inbetriebnahme)).

Die Seite hat keinen Passwortschutz. Sie ist nur im eigenen Heimnetz erreichbar und sollte nicht ins Internet freigegeben werden.

---

## Home Assistant

### Voraussetzungen

- Ein MQTT-Broker, z.B. das Add-on **Mosquitto broker**
- Die Integration **MQTT** in Home Assistant mit aktivierter Discovery (Standard)
- Broker, Benutzer und Passwort im Radio eingetragen (Portal oder Konfigurationsseite)

Nach dem Verbinden meldet sich das Radio **automatisch** an. Unter *Einstellungen → Geräte & Dienste → MQTT* erscheint ein Gerät mit dem gewählten Gerätenamen. Startet Home Assistant neu, sendet das Radio seine Anmeldung von selbst erneut. YAML-Einträge in der `configuration.yaml` sind **nicht** nötig.

### Entitäten

| Entität | Typ | Funktion |
|---|---|---|
| Ein/Aus | Schalter | Radio ein- und ausschalten |
| Stumm | Schalter | Stummschalten |
| Lautstärke | Zahl 0–100 % | Lautstärke |
| Sender | Auswahl | Liste der belegten Senderspeicher |
| Nächster / Vorheriger Sender | Taste | Senderwechsel |
| Türklingel | Taste | Türgong abspielen (siehe unten) |
| Titel | Sensor | „Interpret - Titel" aus dem Stream |
| Stream | Sensor | Sendername laut Stream |
| IP-Adresse, WLAN-Signal, Letzter Neustart | Sensoren (Diagnose) | Zustand des Geräts |
| Speicher 1–10 Name / URL | Text (Konfiguration) | Senderspeicher direkt in HA bearbeiten |

Ist das Radio stromlos oder nicht verbunden, werden alle Entitäten als *nicht verfügbar* angezeigt (MQTT Last Will).

### Türklingel durchleiten

Die Taste *Türklingel* spielt einen Gong (Ding-Dong, ca. 2,4 s) mit 80 % Lautstärke:

- Das Radio ist **aus**: Der Gong klingt, das Radio bleibt danach aus.
- Das Radio **spielt**: Der Sender wird angehalten und nach dem Gong mit derselben Lautstärke fortgesetzt.
- Das Radio ist **stumm**: Der Gong klingt trotzdem, danach bleibt es stumm.
- In Home Assistant ändert sich am Zustand nichts.

Beispiel für eine Automation. `binary_sensor.turklingel` durch die eigene Klingel ersetzen, die Entitäts-ID der Taste unter *Einstellungen → Geräte* prüfen. Mehrere Radios (z. B. auch ein StreamPlayerHA) lassen sich in derselben Aktion auflisten:

```yaml
alias: Türklingel auf dem Radio
triggers:
  - trigger: state
    entity_id: binary_sensor.turklingel
    to: "on"
actions:
  - action: button.press
    target:
      entity_id:
        - button.cyd_radio_turklingel
```

Eine andere Lautstärke für den Gong geht per MQTT, z. B. `mqtt.publish` mit Topic `cyd_radio/bell/press` und Inhalt `60`.

### Dashboard-Beispiel

Mit den eingebauten Kachel-Karten (Dashboard → Karte hinzufügen → Manuell). Die Entitäts-IDs hängen vom Gerätenamen ab. Prüfe sie unter *Einstellungen → Geräte → (dein Radio)* und passe sie an; im Beispiel heißt das Gerät „CYD-Radio".

```yaml
type: vertical-stack
cards:
  - type: tile
    entity: switch.cyd_radio_ein_aus
    name: Radio
    icon: mdi:radio
    tap_action:
      action: toggle
  - type: markdown
    content: |
      ### {{ states('select.cyd_radio_sender') }}
      {{ states('sensor.cyd_radio_titel') }}
    visibility:
      - condition: state
        entity: switch.cyd_radio_ein_aus
        state: "on"
  - type: tile
    entity: select.cyd_radio_sender
    hide_state: true
    features:
      - type: select-options
  - type: tile
    entity: number.cyd_radio_lautstarke
    features:
      - type: numeric-input
        style: slider
  - type: horizontal-stack
    cards:
      - type: tile
        entity: button.cyd_radio_vorheriger_sender
        name: Zurück
        hide_state: true
        vertical: true
        tap_action:
          action: perform-action
          perform_action: button.press
          target:
            entity_id: button.cyd_radio_vorheriger_sender
      - type: tile
        entity: switch.cyd_radio_stumm
        name: Stumm
        vertical: true
        tap_action:
          action: toggle
      - type: tile
        entity: button.cyd_radio_nachster_sender
        name: Vor
        hide_state: true
        vertical: true
        tap_action:
          action: perform-action
          perform_action: button.press
          target:
            entity_id: button.cyd_radio_nachster_sender
```

Alle Karten in einem gemeinsamen Rahmen: Mit **Stack In Card** aus HACS `type: vertical-stack` durch `type: custom:stack-in-card` und `mode: vertical` ersetzen.

---

## MQTT-Topics

Basis ist der aus dem Gerätenamen abgeleitete Name (`<basis>`, z.B. `cyd_radio`). Damit lässt sich das Radio auch ohne Home Assistant steuern, etwa mit Node-RED oder `mosquitto_pub`.

| Topic | Richtung | Inhalt |
|---|---|---|
| `<basis>/availability` | → | `online` / `offline` (retained, Last Will) |
| `<basis>/power/set`, `/state` | ← / → | `ON` / `OFF` |
| `<basis>/volume/set`, `/state` | ← / → | `0` … `100` |
| `<basis>/mute/set`, `/state` | ← / → | `ON` / `OFF` |
| `<basis>/station/set`, `/state` | ← / → | Sendername wie in der Auswahlliste |
| `<basis>/next/press`, `<basis>/prev/press` | ← | beliebiger Inhalt = nächster/vorheriger Sender |
| `<basis>/bell/press` | ← | Türgong; Inhalt `1` … `100` = Lautstärke in %, sonst 80 % |
| `<basis>/title/state` | → | „Interpret - Titel" |
| `<basis>/stream/state` | → | Sendername laut Stream |
| `<basis>/ip/state`, `/rssi/state`, `/reset/state` | → | Diagnose |
| `<basis>/slot/<1..10>/name/set`, `/state` | ← / → | Name eines Senderspeichers |
| `<basis>/slot/<1..10>/url/set`, `/state` | ← / → | URL eines Senderspeichers (leer = Speicher löschen) |

Beispiel:

```
mosquitto_pub -h 192.168.1.10 -u benutzer -P passwort -t cyd_radio/power/set -m ON
```

Befehle, die in den ersten 3 Sekunden nach dem Verbinden eintreffen, werden ignoriert. So schalten alte *retained* Nachrichten das Radio beim Start nicht ungewollt um. Befehle deshalb **ohne** Retain senden.

---

## Sender finden und eintragen

- Das Radio spielt **MP3-Streams über HTTP**. AAC- und HLS-Streams (`.m3u8`) werden nicht unterstützt.
- **Kein HTTPS verwenden.** Die Verschlüsselung überlastet den ESP32 ohne PSRAM: Es gibt Aussetzer, keine Titelanzeige und Abbrüche der MQTT-Verbindung. Fast alle Sender liefern denselben Stream auch über `http://`. Dazu einfach das `s` entfernen.
- Playlist-Dateien (`.m3u`, `.pls`) sind keine Stream-URLs. Öffne sie in einem Texteditor und trage die darin stehende URL ein.
- Gute Quelle für Stream-URLs: <https://www.radio-browser.info> (nach „MP3" filtern).

Beispiele (vorbelegt):

```
NDR2 Niedersachsen  http://icecast.ndr.de/ndr/ndr2/niedersachsen/mp3/128/stream.mp3
1LIVE               http://wdr-1live-live.icecast.wdr.de/wdr/1live/live/mp3/128/stream.mp3
```

---

## Anpassungen im Quelltext

Alles Wichtige steht am Anfang der jeweiligen Datei:

| Was | Wo |
|---|---|
| Text der Titelzeile | `DISPLAY_TITLE` in `CYD_InternetRadio.ino` |
| Zeitzone, NTP-Server | `TIME_ZONE`, `NTP_SERVER_POOL` in `CYD_InternetRadio.ino` |
| I2S-Pins | `I2S_BCKL`, `I2S_WSEL`, `I2S_DOUT` in `CYD_InternetRadio.ino` |
| Pin des Ein/Aus-Tasters | `buttonPin` in `CYD_InternetRadio.ino` |
| Display-Drehung | `initDisplay(...)` in `setup()` |
| Vorbelegte Sender beim ersten Start | `DEFAULT_STATIONS` in `Config.cpp` |
| MQTT-Standardwerte (Platzhalter) | `DEFAULT_MQTT_*` in `Config.cpp` |
| Debug-Ausgaben auf Serial | `debug = true` in `CYD_InternetRadio.ino` |
| Touch kalibrieren | Hinweis in `setup()` und `initDisplay.cpp` |
| Umlaut-Fonts neu erzeugen | Hinweis im Kopf von `CYD_InternetRadio.ino` |

Die vorbelegten Sender und MQTT-Standardwerte gelten nur, solange im Flash noch nichts gespeichert ist, also beim allerersten Start oder nach dem Löschen des Flash.

---

## Fehlersuche

| Problem | Ursache / Lösung |
|---|---|
| `CodecMP3Helix.h: No such file` | libhelix bzw. audio-tools fehlen, oder der Sketchbook-Ordner in der IDE zeigt nicht auf die Bibliotheken |
| „Sketch too big" | Partition Scheme **Huge APP** wählen |
| Display bleibt dunkel | Das Radio startet ausgeschaltet. Einschalten über Taster, HA oder ▶ auf der Webseite. |
| Kein Ton | I2S-Verdrahtung prüfen (BCLK 27, WS 4, DIN 22, GND). Beim MAX98357A die 5-V-Versorgung prüfen. |
| Kurze Aussetzer | WLAN-Empfang prüfen (*WLAN-Signal* in HA, besser als −70 dBm). HTTPS-URLs vermeiden. |
| Sender mit 48 kHz (z. B. NDR) klingen etwas zu tief und zu langsam | Firmware vor Dezember 2026: Ein Fehler in libhelix 0.1 verschluckte den Wechsel der Abtastrate. Aktuelle Version aufspielen, die Korrektur steckt im Sketch (`FixedMP3DecoderHelix`). |
| „Sender nicht erreichbar" | URL im Browser oder VLC testen. Viele Sender ändern ihre URLs gelegentlich. |
| Keine Titelanzeige | Der Sender schickt keine ICY-Metadaten, oder die URL ist `https://` |
| Gerät erscheint nicht in HA | Broker-Daten auf der Konfigurationsseite prüfen (Status „verbunden"?). MQTT-Integration und Discovery in HA prüfen. |
| WLAN gewechselt | Auf der Konfigurationsseite *WLAN neu einrichten* wählen. Ist die Seite nicht mehr erreichbar: Kommt das Radio nicht ins gespeicherte WLAN, öffnet es von selbst wieder das Portal `AutoConnectAP`. |
| Radio zeigt nach Stromausfall das Portal | Das Radio war schneller als der Router und kam nach drei Versuchen nicht ins WLAN. Sind WLAN-Daten gespeichert, startet es nach 5 Minuten ohne Eingabe von selbst neu und versucht es erneut; die gespeicherten Daten bleiben erhalten. Schneller geht es durch Aus- und Einstecken, sobald das WLAN läuft. |
| Alles zurücksetzen | In der IDE *Erase All Flash Before Sketch Upload: Enabled* und hochladen. Danach die Einstellung wieder auf *Disabled* stellen. |
| Unerwartete Neustarts | Sensor *Letzter Neustart* in HA bzw. Ausgabe im seriellen Monitor. *Task-Watchdog* bedeutet, dass `loop()` länger als 30 s hing; in Klammern steht, wo, z.B. *Task-Watchdog (Stream lesen)*. Das Radio startet sich dann selbst neu und läuft wie vorher weiter. Stürzt es mehr als dreimal hintereinander ab, ohne zwei Minuten stabil zu laufen, bleibt es aus, damit es nicht endlos neu startet. |

---

## Danksagung und Quellen

- **Charles Geiser**, <https://www.dodeka.ch> – ursprüngliches CYD-Internetradio, ESP32AutoConnect, UiComponents, Wait
- **Phil Schatzmann** – [arduino-audio-tools](https://github.com/pschatzmann/arduino-audio-tools) und [arduino-libhelix](https://github.com/pschatzmann/arduino-libhelix), [Volume Control](https://github.com/pschatzmann/arduino-audio-tools/wiki/Volume-Control)
- **lovyan03** – [LovyanGFX](https://github.com/lovyan03/LovyanGFX), [Beispiel zur Board-Konfiguration](https://github.com/lovyan03/LovyanGFX/blob/master/examples/HowToUse/2_user_setting)
- **ESP32Async** – [ESPAsyncWebServer](https://github.com/ESP32Async/ESPAsyncWebServer) und [AsyncTCP](https://github.com/ESP32Async/AsyncTCP)
- **Nick O'Leary** – [PubSubClient](https://github.com/knolleary/pubsubclient)
- **Benoit Blanchon** – [ArduinoJson](https://arduinojson.org)
- Anregungen für das WLAN-Portal: [ESPAsyncWiFiManager](https://github.com/alanswx/ESPAsyncWiFiManager), [Random Nerd Tutorials](https://randomnerdtutorials.com/esp32-wi-fi-manager-asyncwebserver), [ESPAutoWifi](https://github.com/aliffathoni/ESPAutoWifi)
- Fonts: [FontConvert](https://github.com/KrisKasprzak/FontConvert), [Video-Anleitung](https://www.youtube.com/watch?v=L8MmTISmwZ8), <http://oleddisplay.squix.ch/>
- [MAX98357A-Datenblatt](https://www.analog.com/media/en/technical-documentation/data-sheets/MAX98357A-MAX98357B.pdf)
- [Home Assistant MQTT Discovery](https://www.home-assistant.io/integrations/mqtt/#mqtt-discovery)
- CYD-Community: [ESP32-Cheap-Yellow-Display](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display)

Für die verwendeten Bibliotheken gelten deren jeweilige Lizenzen.
