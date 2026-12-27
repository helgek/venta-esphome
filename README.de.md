# Venta ESPHome Firmware

[English](README.md) · [Projektseite](https://helgek.github.io/venta-esphome/) (11 Sprachen) · [Installationsseite](https://helgek.github.io/venta-esphome/setup.html) · [Gerät melden](https://github.com/helgek/venta-esphome/issues/new/choose)

Eine alternative Firmware für Luftbefeuchter von Venta mit WLAN. Sie basiert auf [ESPHome](https://esphome.io), bringt eine eigene Weboberfläche mit und bindet das Gerät direkt in Home Assistant ein. Für die Installation wird das Gerät nicht geöffnet, und die Venta Original Firmware bleibt als Rückweg darauf.

<p>
<img src="site/img/s_de_1.webp" width="260" alt="Weboberfläche mit Abbild des Displays, Luftfeuchte und Temperatur">
<img src="site/img/s_de_air.webp" width="260" alt="Verlauf von Luftfeuchte und Temperatur">
<img src="site/img/s_de_water.webp" width="260" alt="Einstellungen zum Nachfüllen">
</p>

*Die Bilder zeigen die Simulation mit Beispielwerten.*

> [!WARNING]
> **Nutzung auf eigene Gefahr.** Diese Firmware steuert ein netzbetriebenes Gerät mit Lüfter und Wasser. Getestet ist sie nur mit einem einzigen Gerät, einem Venta AH510 mit der Venta Original Firmware 1.0.0.6. Garantieansprüche können entfallen. Lies vor der Installation [Risiken und Rückweg](docs/SAFETY.md) (englisch).

## Das kann sie

- **Display ganz schwarz**, getrennt einstellbar für Betrieb, Schlafmodus und ausgeschaltet
- **Läuft nach dem Nachfüllen von selbst weiter** (wahlweise, ab Werk aus)
- **Weboberfläche auf dem Gerät**, ohne App und Cloud: Bedienung, Verlauf über 24 Stunden, Meldungen in ganzen Sätzen, Protokoll
- **Home Assistant** findet das Gerät von selbst, mit verschlüsselter Verbindung und Entitäten für alle Funktionen
- **[ha-venta](https://github.com/Michsior14/ha-venta) funktioniert weiter**, vorhandene Automationen lassen sich nach und nach umstellen
- Ausschalt-Timer, leise Automatik, Tastensperre, Messwertkorrektur, feste IP-Adresse

Was die Venta Original Firmware besser kann, zum Beispiel die App und die Unterstützung durch Venta, steht im [Vergleich](https://helgek.github.io/venta-esphome/#comparison).

## Welche Geräte?

| Gerät | Stand |
|---|---|
| Venta AH510 (Original Connect) mit 1.0.0.6 | unterstützt, an einem Gerät getestet |
| Typgleiches Gerät in anderer Größe oder andere Version der Venta Original Firmware | nicht getestet, auf eigene Gefahr möglich; die Bedienung bleibt gesperrt, bis du sie freischaltest |
| Geräte mit zusätzlichen Funktionen wie einem Luftreiniger | noch nicht unterstützt; die Diagnosefirmware erstellt eine Sicherung und einen Bericht für die Analyse |

Was am Gerät und was nur in der Simulation geprüft ist, steht im [Teststand](docs/TEST_STATUS.md). Du hast ein anderes Gerät? [Melde es bitte](https://github.com/helgek/venta-esphome/issues/new/choose), gern auf Deutsch. Programmieren musst du dafür nicht können. Mehr dazu: [Dein Modell wird noch nicht unterstützt?](docs/ANALYSIS.de.md)

## Installation

Die [Installationsseite](https://helgek.github.io/venta-esphome/setup.html) führt in fünf Schritten im Browser hindurch. Sie nutzt die Update-Seite, die in der Venta Original Firmware eingebaut ist. Die neue Firmware läuft zuerst 30 Minuten, danach kehrt das Gerät von selbst zurück. Ob sie länger bleibt, entscheidest nur du.

**Weg zurück:** in der Weboberfläche oder am Gerät, indem du Power 10 Sekunden lang gedrückt hältst.

Die weitere Dokumentation ist englisch, siehe [README](README.md#documentation).

## Lizenz

[GPL-3.0-or-later](LICENSE), wie der C++-Teil von ESPHome, der in der fertigen Firmware enthalten ist.

Unabhängiges Hobbyprojekt. Es besteht keine Verbindung zur Venta Luftwäscher GmbH. „Venta“ ist eine Marke dieses Unternehmens und wird hier nur genannt, um die unterstützten Geräte zu bezeichnen. Die Venta Original Firmware wird hier nicht veröffentlicht; bitte lade sie auch nie hoch.
