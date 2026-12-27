# Dein Modell wird noch nicht unterstützt?

[English](ANALYSIS.md)

Mit einer Sicherung deines Geräts lässt sich herausfinden, was für dein Modell fehlt. Du brauchst ein kostenloses GitHub-Konto.

1. **Sicherung:** Die Diagnosefirmware von der [Installationsseite](https://helgek.github.io/venta-esphome/setup.html) erstellt sie. Sie steuert nichts an deinem Gerät.
2. **Privates Repository:** [Mit einem Klick anlegen](https://github.com/new?template_owner=helgek&template_name=venta-esphome-analysis&name=my-venta&visibility=private) und die Sicherung dort hochladen, am besten die Datei **ohne WLAN-Daten**.
3. **Analyse:** startet auf GitHub von selbst, mit Ghidra. Nach etwa drei Minuten steht das Ergebnis in den Issues deines Repositorys.
4. **Unterstützung:** Je nach Ergebnis wird die bestehende Firmware erweitert, oder dein Modell bekommt eine eigene. Siehe [So kommt ein neues Gerät dazu](NEW_DEVICE.md) (englisch).

## Privat um Hilfe bitten

Im Ergebnis stehen zwei Links: Mit dem einen lädst du `helgek` in dein privates Repository ein, mit dem anderen meldest du das Gerät, die Fakten sind schon ausgefüllt. Danach sprechen wir in den Issues deines Repositorys, die nur du und die Eingeladenen lesen können. Niemand braucht eine E-Mail-Adresse oder Telefonnummer.

## Selbst analysieren

Im Ergebnis steht auch ein Link, der die offenen Fragen an Claude übergibt. Dafür brauchst du einen bezahlten Claude-Tarif mit Claude Code. Jedes andere Werkzeug geht auch: Das Programm liegt als C-Text in deinem Repository.

## Gut zu wissen

- Unterstützung für ein Modell ist nicht versprochen.
- Das Programm gehört Venta. Veröffentliche weder die Sicherung noch das zurückübersetzte Programm.
- **Sicherung mit WLAN-Daten:** Wen du einlädst, der kann dein WLAN-Passwort lesen, und hochgeladene Dateien bleiben im Verlauf.
- Bewahre die Sicherung mit WLAN-Daten auch zu Hause auf. Sie ist für die Wiederherstellung deines eigenen Geräts.
