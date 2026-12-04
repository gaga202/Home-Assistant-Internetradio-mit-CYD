/**
 * Datei        initPrefs.cpp
 *
 * Zweck        Laden und Anzeigen der gespeicherten Einstellungen
 *              (Sender und Lautstärke) im Namespace "SETTINGS" des Flash.
 *              Gespeichert werden sie mit der Taste "store" im Bedienpanel.
 */
#include <Arduino.h>
#include <Preferences.h>

extern Preferences prefs;
extern int   currentStation;
extern float currentVolume;


/**
 * Gibt die gespeicherten Einstellungen auf Serial aus.
 */
void printPrefs()
{
  prefs.begin("SETTINGS", true);   // nur lesen
  Serial.printf("STATION    %d\n",    prefs.getInt("STATION"));
  Serial.printf("VOLUME     %4.2f\n", prefs.getFloat("VOLUME"));
  prefs.end();
}

/**
 * Lädt Sender und Lautstärke aus dem Flash in currentStation/currentVolume.
 * Beim allerersten Start werden Standardwerte (Sender 0, Lautstärke 0.33)
 * gespeichert; die Variablen behalten dann ihre Vorbelegung aus dem Sketch.
 */
void initPrefs()
{
  prefs.begin("SETTINGS");

  if (!prefs.isKey("STATION"))
  {
    prefs.putInt("STATION", 0);
    prefs.putFloat("VOLUME", 0.33);
  }
  else
  {
    currentStation = prefs.getInt("STATION");
    currentVolume  = prefs.getFloat("VOLUME");
  }

  prefs.end();
  log_n("==> done");
}
