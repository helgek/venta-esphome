# Dein Modell wird noch nicht unterstützt?

[English](ANALYSIS.md)

Jedes Venta-Gerät mit WLAN, dessen Venta Original Firmware die Venta ESPHome Firmware laden kann, kann eine Sicherung und einen technischen Bericht liefern, auch Geräte mit zusätzlichen Funktionen wie einem Luftreiniger. **Lass die Bedienung gesperrt**: Der Lüfterschutz ist für dein Modell nicht geprüft.

Für beide Wege brauchst du ein kostenloses GitHub-Konto und zwei Dateien von der Weboberfläche deines Geräts:

| Datei | Wofür |
|---|---|
| **Sicherung: nur das Programm** (`venta-original-app.zip`) | für die Analyse. Enthält keine WLAN-Daten und keine Einstellungen |
| **Technischer Bericht** | Chip, Speicheraufteilung, Rückweg |

Lade außerdem **Sicherung: komplett, mit deinen Einstellungen** herunter und bewahre sie zu Hause auf. Sie ist für die Wiederherstellung deines eigenen Geräts, kann dein WLAN-Passwort enthalten und gehört nie auf GitHub, auch nicht in ein privates Repository.

## Selbst analysieren

Die [Vorlage](https://github.com/helgek/venta-esphome-analysis/blob/main/README.de.md) ist ein vorbereiteter Arbeitsplatz: Werkzeuge, Aufgabe für Claude und ein Formular für die Ergebnisse. Du legst deine eigene private Kopie an, lädst die zwei Dateien hoch und startest die vorbereitete Aufgabe. Für die Analyse mit Claude brauchst du einen bezahlten Claude-Tarif mit Claude Code. Die Werkzeuge gehen auch ohne Claude.

**[Vorlage öffnen und den Schritten folgen](https://github.com/helgek/venta-esphome-analysis/blob/main/README.de.md#1-private-kopie-anlegen)**

## Privat um Hilfe bitten

Lege dieselbe private Kopie an, lade die zwei Dateien hoch und lade `helgek` ein. Danach sprecht ihr in den Issues deiner Kopie, die nur ihr beide lesen könnt. Niemand braucht eine E-Mail-Adresse oder Telefonnummer.

**[Vorlage öffnen und den Schritten folgen](https://github.com/helgek/venta-esphome-analysis/blob/main/README.de.md#privat-um-hilfe-bitten)**

## Wie geht es weiter?

Die Ergebnisse zeigen, ob Display, Sensor und Lüfter wie beim AH510 angeschlossen sind. Erst wenn Lüfter, Schutzsignale und Rückweg verstanden sind, folgt ein kurzer beaufsichtigter Versuch, und du entscheidest, ob du mitmachst. Unterstützung für ein Modell ist nicht versprochen.

Die Venta Original Firmware gehört Venta. Veröffentliche sie nie, weder als Datei noch als zurückübersetzten Programmcode.
