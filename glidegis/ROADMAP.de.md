# GlideGIS · Roadmap

[Projekt](README.de.md) · [English](../ROADMAP.md) · [Diagramme und Poster](visuals/README.de.md) · [Messwerte](PERFORMANCE.md) · [Build und Tests](BUILD.md)

**Die Karte soll auf die nächste Eingabe reagieren, während sie noch zeichnet.** Im Mittelpunkt stehen wiederholtes Zoomen, Verschieben und Bearbeiten in großen Projekten. Entscheidend sind spürbare, wiederholbare Verbesserungen. Die Reihenfolge folgt den Messungen. Programmstart und kleine Einzelgewinne haben vorerst geringe Priorität.

## Woran wir als Nächstes arbeiten

**Parallel zur Optimierung klären wir die offenen Tests.** Der [Windows-Neubau](BUILD.md#validation-scope) von QGIS Desktop 3.44.17 gelang. Von 165 ausgewählten CTest-Einträgen bestanden 132, 33 schlugen fehl. Wir vergleichen die Fehler mit einem unveränderten Build unter denselben Bedingungen. Dabei trennen wir Probleme der Testumgebung von Abweichungen des Forks. Abstürze und ungeklärte Ergebnisunterschiede müssen vor einer Freigabe geklärt sein.

### 1. Große Luftbilder beim Herauszoomen

Beim schnellen Navigieren über zwölf überlagerte GeoTIFFs mit 10,81 GB soll zuerst eine brauchbare Vorschau erscheinen. Der nächste Versuch nutzt dafür eine zum Maßstab passende Rasterauflösung. Im Hintergrund folgt das exakte Kartenbild. Jede neue Eingabe soll überholte Aufträge abbrechen können.

| Bisheriger Versuch mit Rasterübersichten | Originalraster | Übersichten |
| --- | ---: | ---: |
| Wartezeit nach der letzten Verschiebung, Median | 4,31 s | 1,40 s |
| Längste Bedienpause je Lauf, Median | 51 ms | 115 ms |

Der Versuch verwendete die Übersicht auch für das Endbild. Bei 18,28 % der Pixel wich mindestens ein Farbkanal ab. **Diese Variante ist im Fork nicht enthalten.** Wie lange ein exaktes Endbild brauchen würde, ist noch offen. [Versuchsaufbau und Grenzen](PERFORMANCE.md#separate-experiment-and-open-work)

**Wir übernehmen den Ansatz, wenn** die Vorschau früher nutzbar ist, der Wechsel zum exakten Bild keine längeren Bedienpausen verursacht und Detailansicht, Analyse und Export mit der Referenz übereinstimmen.

### 2. Dichte Gebäudeebenen

Ein separater Test mit 13 Vektorebenen dauerte im Median 1,14 s. Ohne die 129.560 Wohngebäude waren es 0,52 s. Die Differenz zeigt, wo sich die Untersuchung lohnt. Wir messen Datenzugriff, Geometrieverarbeitung, Symbolzeichnung und Beschriftung getrennt. Im Vergleich bleiben alle Gebäude sichtbar, einschließlich Auswahl, Umrissen und Beschriftungen.

### 3. Bearbeiten, Tabellen und längere Vorgänge

- **Bearbeiten** · Auf echten Bildschirmen mit 125 %, 150 % und 200 % Skalierung mehrere Objekte nacheinander auswählen, verschieben und Änderungen rückgängig machen. Die erste sichtbare Reaktion und den vollständigen Bildaufbau getrennt messen.
- **Attributtabellen** · Bei 100.000 Objekten die Zeit bis zur ersten sichtbaren Zeile, Scrollen, Filtern und automatische Spaltenbreiten messen. Bei Bedarf auf eine Million Objekte erweitern. Datenzugriff und Zeichnen der Zellen getrennt auswerten.
- **Lange Vorgänge** · Beim Speichern, Lesen aus GeoPackages und Verknüpfen mit vollständiger Ausgabe Bedienbarkeit, Abbruch, Wiederherstellung und Speicherbedarf prüfen.

## Stand der acht Phasen

| Phase | Bisher erreicht | Nächster Nachweis |
| --- | --- | --- |
| 1 · Vergleichsbasis | [123 Vergleiche aus 14 Testgruppen](visuals/README.de.md) dokumentieren frühere Windows-Piloten. | Den aktuellen Neubau mit dem Original auf denselben Projekten vergleichen. |
| 2 · Build und Korrektheit | Desktop, PyQGIS und Processing gebaut. Das XXL-Projekt mit 25 Ebenen ließ sich öffnen, zoomen und verschieben. | Die 33 fehlgeschlagenen CTest-Einträge einordnen und betroffene Tests erneut ausführen. |
| 3 · Verknüpfungen | Trefferzählung und Indexwahl geändert. 254 lokale Prüfungen bestanden. | Vollständige Ausgaben und Abbruch bei großen Datenmengen prüfen. Die Zeit für den Indexaufbau getrennt ausweisen. |
| 4 · Kartenaufbau | Änderungen an Vorschau, Rasterzugriff, Bearbeitung und Beschriftung sind im Fork. 56 Bildvergleiche und 24 Abbruchversuche bestanden. | Rastervorschau und Gebäudeebenen wie oben prüfen. |
| 5 · Speicher und Tabellen | Gezielte Abfragen aus dem Zwischenspeicher und reine Trefferzählungen getestet. | Spitzenbedarf an RAM und temporärem Speicher bei vollständiger Ausgabe und langen Sitzungen messen. |
| 6 · Projektdateien | Erste QGS- und QGZ-Ladetests liegen vor. | Einlesen, Start der Datenanbieter und erste nutzbare Karte getrennt messen. Speichern, Wiederöffnen und unterbrochenes Speichern prüfen. |
| 7 · Kompatibilität | Der lokale Pilot wurde mit Projektkopien und gängigen Formaten getestet. | Im Neubau GeoPackage, Shapefile, GeoTIFF, Plugins, Processing-Modelle, Layouts, Druck und Export prüfen. PostGIS und WMS benötigen geeignete Testdienste. |
| 8 · Windows-Paket | Für frühere Piloten liegen lokale portable Pakete vor. | Den Neubau mit separatem Profil auf einem zweiten System prüfen. Rückkehr zum Original mit denselben Projektkopien testen. |

## Wann eine Änderung bleibt

- **Korrektheit zuerst.** Endbilder, Beschriftungen, Geometrien, Attribute und Trefferzahlen gegen bekannte Ergebnisse prüfen. Beabsichtigte Korrekturen bekommen einen eigenen Regressionstest.
- **Vergleichbare Läufe.** Testdaten, Einstellungen und Bibliotheken konstant halten. Die Reihenfolge von Original und Kandidat wechseln. Für neue Vergleichsreihen sind zwei Runden mit je einem Aufwärmlauf und fünf Messläufen pro Variante vorgesehen. Langsame Läufe bleiben sichtbar. Unbekannte Hintergrundlast wird ausgewiesen.
- **Bedienpausen sichtbar machen.** Für interaktive Szenarien mindestens 50 Aktionen anstreben. Median, 95. Perzentil, längste Pause und Zeit bis zum fertigen Bild ausweisen. Ein Qt-Timer misst die Ereignisverarbeitung. Die tatsächliche Anzeige prüfen wir zusätzlich am Bildschirm.
- **Orientierung für die Priorisierung.** Angestrebt sind in beiden Runden mindestens 20 % weniger Zeit im Median oder ein um 20 % niedrigerer Spitzenspeicherbedarf im untersuchten Fall. Wiederholte Verschlechterungen über 5 % in Kontrollfällen untersuchen. Für Korrekturen zählt der fachliche Nachweis. Die Ziele sind keine Leistungszusage.
- **Lokale Verarbeitung.** Die Optimierungen sollen keine KI-Funktion, Telemetrie, neuen Datenübertragungen oder zusätzliche dauerhafte Speicherung von Projektinhalten einführen. Bestehende Netzwerkfunktionen von QGIS bleiben verfügbar.

## Später prüfen

**GPU und OpenCL** sind ein Forschungsthema. Wenn die Berechnung den größten Anteil ausmacht, vergleichen wir zunächst Schummerung, Hangneigung und Exposition auf CPU und GPU. Initialisierung, Datentransfer, NoData-Werte und der Betrieb ohne GPU gehören zum Vergleich. Für die normale 2D-Karte ist ein GPU-Vorteil bisher offen.

**Pflege und Veröffentlichung.** GlideGIS hat jetzt einen eigenen Namen, ein [Windows-Symbol](../src/app/glidegis.ico) und ein [Startbild](../images/splash/glidegis.png). Willkommensseite und Info-Dialog nennen die QGIS-Basis. Bei einem Wechsel auf eine jüngere QGIS-LTR prüfen wir jede Anpassung erneut und entfernen bereits übernommene oder wirkungslos gewordene Änderungen.
