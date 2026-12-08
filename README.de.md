<p align="center">
  <a href="README.md"><img src="assets/readme/english.svg" alt="English" width="132" height="44"></a>
  <a href="README.es.md"><img src="assets/readme/spanish.svg" alt="Español" width="132" height="44"></a>
  <a href="README.ja.md"><img src="assets/readme/japanese.svg" alt="日本語" width="132" height="44"></a>
  <a href="README.fr.md"><img src="assets/readme/french.svg" alt="Français" width="132" height="44"></a>
  <a href="README.de.md"><img src="assets/readme/german.svg" alt="Deutsch" width="132" height="44"></a>
  <a href="README.pt.md"><img src="assets/readme/portuguese.svg" alt="Português" width="132" height="44"></a>
</p>

<p align="center"><img src="assets/readme-icon.jpeg" alt="NPS64 by lTunix" width="300"></p>

<h1 align="center">NPS64 by lTunix</h1>

<p align="center">Nintendo-64-Spiele auf PlayStation 4 bewahren.</p>

<p align="center">
  <a href="https://github.com/lTunix/NPS64/releases/latest"><img src="assets/readme/download-de.svg" alt="PKG herunterladen" height="44"></a>
  <a href="docs/RELEASE-00.77.md"><img src="assets/readme/notes-de.svg" alt="Versionshinweise" height="44"></a>
  <a href="https://github.com/lTunix/NPS64/issues"><img src="assets/readme/issue-de.svg" alt="Problem melden" height="44"></a>
  <a href="https://www.paypal.com/donate/?hosted_button_id=XMVFTFEQKX8Q8"><img src="assets/readme/donate-de.svg" alt="Mit PayPal spenden" height="44"></a>
</p>

<p align="center"><img src="assets/readme/features.svg" alt="PS4 · Vulkan · Native / 2x · 6 languages" width="672"></p>
<p align="center"><img src="assets/readme/pixel-signal.gif" alt="" width="880"></p>

**NPS64 ist eine Anwendung in Entwicklung**, mit der Nintendo-64-Spiele auf der PS4 gespielt werden können. Sie soll helfen, ihre Geschichten, Welten und Spielerlebnisse zu bewahren. Kompatibilität, Leistung und Bedienung werden weiter verbessert. Manche Spiele können Fehler oder Verlangsamungen zeigen.

<p align="center"><img src="assets/readme/divider.svg" alt="" width="880"></p>

## Download

**[Aktuelle Version herunterladen](https://github.com/lTunix/NPS64/releases/latest)** · [Frühere Versionen](https://github.com/lTunix/NPS64/releases)

Lade die **PKG-Datei** herunter. Der Link öffnet immer die neueste veröffentlichte Version. Die Anwendung ist noch in Entwicklung; deine Tests helfen bei der Verbesserung.

## Neu in 00.77

- Stack-Korrektur im Updater: kleinere Puffer und expliziter Thread-Stack verhindern Abstürze. Bei Fehlern des alten Updaters das korrigierte PKG manuell installieren.
- Mupen64Plus-Next mit Ari64 und Vulkan integriert. PS4-Tests bestätigen deutliche Verbesserungen in Conker’s Bad Fur Day, Army Men und Mario Tennis.
- Asynchrone HLE-Grafikverarbeitung sowie optimierte Transformationen, Beleuchtung und Dreiecksausgabe bei erhaltener CPU/GPU-Synchronisation.
- Vulkan-Bibliothek mit bestätigten 60 FPS auf PS4: gestapelte 3D-Module, texturierte N64-Konsole, Einsteckanimation, Zoom, Überblendung und Ton.
- Sechs Sprachen: Englisch als Standard, Spanisch, Japanisch, Französisch, Deutsch und brasilianisches Portugiesisch; übersetzte Dokumentation.
- Regionale Cover passend zur ROM, UTF-8-Dateinamen und verbessertes Standardcover.
- Korrekturen für Mario Tennis VC, experimentelles SM64-Breitbild, Zustandswiederherstellung, Pausenmenü und GameShark. [Vollständige Hinweise](docs/RELEASE-00.77.md).

### Offene Arbeiten

Weitere Spiele und längere Sitzungen testen. Konstante 60 FPS werden nicht garantiert.

## Erste Schritte

1. Installiere das PKG auf einer PS4, die Community-Anwendungen ausführen kann.
2. Kopiere deine Nintendo-64-Spiele nach `/data/NPS64/games`.
3. Öffne **NPS64 by lTunix** und wähle ein Spiel mit **X**.

Unterstützte Formate: `.n64`, `.z64` und `.v64`. Spiele sind nicht enthalten; verwende deine eigenen Kopien.

Die Bibliothek lädt Cover von Libretro und speichert sie unter `/data/NPS64/covers` zur Offline-Nutzung. Gewählt wird die regionale ROM-Ausgabe, einschließlich verfügbarer japanischer, französischer, deutscher, spanischer und brasilianischer Cover, unabhängig von der Menüsprache. Bekannte ROM-Header helfen auch bei umbenannten Dateien. Fehlt ein Cover, kannst du ein PNG mit maximal 1024 × 1024 Pixeln hinzufügen. Verwende den Dateinamen des Spiels und ersetze dessen Endung durch `.png`.

Im Spiel öffnet **L3 + R3** das Pausenmenü. Dort kannst du Spielzustände speichern oder laden, die Darstellung ändern und zur Bibliothek zurückkehren. In der Bibliothek beendet **Options** NPS64; im Spiel dient die Taste weiterhin als Nintendo-64-Starttaste.

Rumble-Pak-Spiele können den Controller vibrieren lassen. Dies ist für alle vier Spieler standardmäßig aktiviert. Unter **Zubehör** im Pausenmenü kannst du Rumble Pak, Memory Pak oder keines wählen; die Auswahl wird gespeichert. Beim Pausieren oder bei der Rückkehr zur Bibliothek stoppt die Vibration.

## Sprache

Die Standardsprache ist **Englisch**. Unter **Einstellungen → Sprache** stehen **English**, **Español**, **日本語**, **Français**, **Deutsch** und **Português** (Brasilien) zur Auswahl. Änderungen gelten sofort und werden gespeichert. Vorhandene Spracheinstellungen bleiben erhalten. Die Auswahl betrifft die NPS64-Oberfläche, nicht die Sprache deiner ROMs. Alle sechs Sprachen sind in 00.76 enthalten.

## Anzeigeeinstellungen

Öffne **Spieleinstellungen** in der Bibliothek oder **L3 + R3** im Spiel. Die Einstellungen werden für jedes Spiel getrennt gespeichert.

| Format | Verhalten |
|---|---|
| **4:3** | Ursprüngliches Seitenverhältnis. |
| **16:9 (gestreckt)** | Streckt das Bild auf einen Breitbildschirm. |
| **16:9 experimentell** | Wendet eine spielspezifische Projektionskorrektur an und zeigt das Ergebnis in 16:9. |

Experimentelles Breitbild unterstützt derzeit **Super Mario 64 USA Rev 0** und **Super Smash Bros. USA Rev 0**. NPS64 prüft Header-CRC, Region, Revision und ROM-Größe; bei nicht unterstützten Versionen wird die Option übersprungen. Das Format lässt sich unabhängig von Cheats umschalten und wird beim Fortsetzen aktualisiert. Einige Szenen oder HUD-Elemente können weiterhin Darstellungsfehler zeigen. Ocarina of Time gehört nicht zu diesem ersten Katalog.

Die interne Auflösung **nativ / 2×** lässt sich ebenfalls direkt im Pausenmenü wechseln, ohne die ROM neu zu laden. Beim ersten Wechsel können kurz GPU-Ressourcen vorbereitet werden; die Auswahl gilt beim Fortsetzen.

Die **Sichtweite** wird global eingestellt: **Standard** oder **Erweitert (experimentell)**, auch während des Spiels im Pausenmenü. Das erste Profil vergrößert ausschließlich den Ein- und Ausblendradius der Münzformationen in **Super Mario 64 USA Rev 0**. Andere Objekte und Spiele bleiben unverändert. Diese Option wurde auf der PS4 getestet.

## Cheats (experimentell)

NPS64 enthält die GameShark-Datenbank von Mupen64Plus. Einträge werden anhand von Header-CRC und Ländercode gewählt, nicht anhand des Dateinamens. Öffne **Spieleinstellungen → Cheats** in der Bibliothek oder **Cheats** im **L3 + R3**-Pausenmenü. Mit **X** schaltest du einen Code um, mit **L1/R1** wechselst du die Seite, **Quadrat** deaktiviert alle und **Kreis** führt zurück. Im Spiel dient **R2** als GameShark-Taste für entsprechende Codes.

Alle Cheats sind standardmäßig aus. Die Auswahl wird je ROM gespeichert; Varianten desselben Codes schließen sich aus. Bis zu 32 Einträge können aktiv sein. Der Katalog enthält Parameteroptionen und lässt 29 fehlerhafte oder nicht unterstützte Einträge aus. Manche Codes erfordern einen Neustart. Das Deaktivieren kann bereits erfolgte Änderungen, einschließlich gespeicherter Änderungen, nicht immer rückgängig machen. ROM-Sprache und ROM-Datei werden nicht verändert.

## Updates

Beim Start sucht NPS64 auf GitHub nach neuen Versionen. Ein Dialog bietet den Download an; nach Bestätigung wird das PKG unter `/data/pkg` gespeichert. Über **Nach Updates suchen** in den Einstellungen oder im Pausenmenü kannst du die Suche auch selbst starten. Der Fortschritt wird angezeigt. Installiere das fertige PKG mit dem Paketinstallationsprogramm deiner PS4.

## Aktuelle Funktionen

- [x] HD-Bibliothek und Pausenmenüs mit geglättetem Text.
- [x] Automatische Cover mit Offline-Cache sowie eigene PNG-Cover.
- [x] `.n64`, `.z64`, `.v64` und bis zu vier Controller.
- [x] Auf PS4 bestätigte Rumble-Pak-Vibration in kompatiblen Spielen; Memory Pak oder kein Zubehör wählbar.
- [x] Spielstände und acht Zustandsspeicherplätze pro Spiel.
- [x] Pause, Rückkehr zur Bibliothek, Seitenverhältnis und Bildfilter.
- [x] Konfigurierbare FPS-/Detailanzeige und Bibliothekseinstellungen.
- [x] Automatische und manuelle Update-Suche sowie geprüfte Downloads nach `/data/pkg`.
- [x] Vulkan mit Mesa RADV, auf echter PS4-Hardware getestet.
- [x] Live-Wechsel zwischen nativer und 2×-Auflösung mit Speicherung je Spiel.
- [x] Optionale experimentelle 16:9-Profile für unterstützte ROM-Versionen.
- [x] Verbesserte Kompatibilität und Leistung in anspruchsvollen Spielen.

Seit **00.70** enthält das öffentliche PKG den auf PS4 getesteten Vulkan-Renderer. Er verbessert flüssige Darstellung, 2×-Ausgabe und Audiokontinuität. Die Leistung hängt von Spiel und Szene ab; konstante 60 FPS sind nicht garantiert. Bibliothek und Menüs nutzen 16:9; Spieleinstellungen werden getrennt gespeichert.

## Kompatibilität: Majora’s Mask

In PS4-Tests hatte **The Legend of Zelda: Majora’s Mask aus der GameCube Collector’s Edition** langsamen, verzerrten und unterbrochenen Ton und lief weniger flüssig als die Modulversion. **Wir empfehlen einen eigenen Dump der regulären Nintendo-64-Modulversion.** Allgemeine Audioverbesserungen garantieren keine Lösung der Probleme der Collector’s Edition.



## Umstieg von Vulkan-Testversionen

**00.76 verwendet Mupen64Plus-Next.** Normale `.srm`-Spielstände behalten ihr Format. Zustände des alten ParaLLEl-Kerns sind mit Next inkompatibel. Eine Sicherung behalten und über den Spielstand im Spiel fortsetzen. Testordner werden nicht automatisch migriert.

00.70 aktualisiert die ursprüngliche Anwendung **NPSX00064** und verwendet `/data/NPS64/saves`, `/data/NPS64/settings.cfg` und `/data/NPS64/game-settings`. Die Testversionen **NPSV00064** nutzten `vulkan-test-*`-Ordner. Ihre Spielstände und Einstellungen bleiben erhalten, werden jedoch nicht automatisch übernommen. Sichere beide Bestände und schließe die Anwendung, bevor du Dateien manuell verschiebst.

## NPS64 verbessern helfen

[Erstelle bei Problemen ein Issue](https://github.com/lTunix/NPS64/issues) und nenne Spiel, NPS64-Version und Fehlerbeschreibung. Bilder oder Videos können helfen.

<p align="center"><img src="assets/readme/divider.svg" alt="" width="880"></p>

## Bewahrung und Gemeinschaft

Ein Spiel zu bewahren bedeutet auch, es weiterhin spielen zu können. NPS64 trägt dazu mit einem offenen Projekt bei, das mit der Gemeinschaft wachsen kann.

Erstellt von **lTunix**, aufbauend auf den in den [Credits](docs/CREDITS.md) genannten Projekten und Mitwirkenden.

[Lizenz](LICENSE) · [Quellcode](https://github.com/lTunix/NPS64)
