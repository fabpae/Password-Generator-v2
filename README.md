<div align="center">

<img src="assets/password_generator_v2_logo.png" alt="Password Generator v2 Logo" width="92" />

# Password Generator v2

**Hardware-basierter Passwortgenerator als native Flipper Zero External App (`.fap`)**

[![Platform](https://img.shields.io/badge/Platform-Flipper%20Zero-ff8200?style=flat-square)](#build--installation)
[![Language](https://img.shields.io/badge/Language-C%20%28uFBT%29-00599C?style=flat-square)](#build--installation)
[![Display](https://img.shields.io/badge/UI-128x64%20UTF--8-374151?style=flat-square)](#bedienung--oberfläche)
[![AI-Assisted](https://img.shields.io/badge/AI--Assisted-ChatGPT-10a37f?style=flat-square)](#ki-hinweis--entwicklung)
[![License](https://img.shields.io/badge/License-MIT-2ea44f?style=flat-square)](#lizenz)

</div>

> **KI-Entwicklungshinweis:** Dieses Projekt wurde mithilfe von **ChatGPT** entworfen, programmiert und iterativ überarbeitet. Vor dem produktiven Einsatz – insbesondere in sicherheitskritischen Umgebungen – sollten Code, Manifest, Icons und Build-Ergebnisse eigenständig geprüft und getestet werden.

---

## Inhaltsverzeichnis

- [Überblick](#überblick)
- [KI-Hinweis & Entwicklung](#ki-hinweis--entwicklung)
- [Oberfläche & Architektur](#oberfläche--architektur)
- [Kryptografische Generierung & Filterlogik](#kryptografische-generierung--filterlogik)
- [Zeichensatz-Modi](#zeichensatz-modi)
- [Bedienung & Navigation](#bedienung--navigation)
- [Build, Installation & Deployment](#build-installation--deployment)
- [Projektstruktur](#projektstruktur)
- [Sicherheit, Grenzen & Kompatibilität](#sicherheit-grenzen--kompatibilität)
- [Fehlerbehebung & Wartung](#fehlerbehebung--wartung)
- [Lizenz](#lizenz)

---

## Überblick

`Password_generator_v2` ist eine externe Anwendung (`FlipperAppType.EXTERNAL`) für den Flipper Zero, die zufällige Passwörter vollständig lokal auf dem Gerät erzeugt. Der Fokus liegt auf einer reduzierten, gut lesbaren Oberfläche für das 128×64-Pixel-Display, klaren Tastenkürzeln und einer nachvollziehbaren Generierungspipeline ohne Netzwerkzugriff oder persistente Speicherung[cite: 1, 2, 5].

![UI Preview](assets/ui-preview.svg)

---

## KI-Hinweis & Entwicklung

- **Entstehung:** Code (`password_generator_v2.c`), App-Manifest (`application.fam`), Dokumentation (`README.md`) sowie Layout- und UI-Iterationen wurden mit Unterstützung von **ChatGPT** erstellt.
- **Verantwortung:** KI-generierter C-Code für Embedded-Ziele kann Annahmen enthalten, die nicht automatisch gegen jede Firmware-Version oder jeden SDK-Stand verifiziert sind.
- **Empfohlener Workflow:**
  1. Änderungen lokal mit `ufbt` gegen das Ziel-SDK kompilieren und auf Compiler-Warnungen prüfen.
  2. Die erzeugte `.fap` auf echter Hardware testen (inkl. Umlaut-Darstellung und Speicherverhalten).
  3. Eigene Security-Reviews vornehmen, bevor Passwörter für kritische Konten verwendet werden.

---

## Oberfläche & Architektur

Die Anwendung trennt Konfiguration und Ausgabe strikt in zwei Ansichten (`PageSettings` und `PageOutput`) und verwaltet den Zustand über eine `AppState`-Struktur innerhalb von `PasswordApp`[cite: 2, 5]:

- **Event-Queue & Viewport:** Eingaben aus `input_callback` werden über eine `FuriMessageQueue` entkoppelt und im Hauptloop von `password_generator_app` verarbeitet; danach wird der `ViewPort` aktualisiert[cite: 2].
- **Header & Branding:** Oben wird eine kompakte Lock-Grafik direkt gezeichnet (`draw_header_logo`), ergänzt durch den Titel `PW GENERATOR`[cite: 2, 5].
- **UTF-8-Zeilenumbruch:** Auf der Ausgabeseite wird das Passwort zeichengerecht (`utf8_next`) in bis zu zwei zentrierte Zeilen aufgeteilt (bis zu 16 Zeichen pro Zeile), damit mehrbytefähige Umlaute nicht mitten im Zeichen zerschnitten werden[cite: 2, 5].
- **Speicherbereinigung:** Beim Beenden werden `ViewPort`, Queue und `Gui`-Record sauber freigegeben und der `PasswordApp`-Speicher vor `free()` mit `memset` genullt[cite: 2].

---

## Kryptografische Generierung & Filterlogik

`generate_password()` arbeitet in mehreren Stufen[cite: 2]:

1. **Hardware-RNG:** Zufallswerte stammen aus `furi_hal_random_get()`[cite: 2, 5].
2. **Rejection Sampling (`secure_below`):** Verhindert Modulo-Bias, indem Werte unterhalb eines berechneten Schwellenwerts verworfen werden[cite: 2, 5].
3. **Klassen-Garantie:** Je nach aktivem Modus wird mindestens ein Zeichen aus jeder relevanten Zeichenklasse vorab ausgewählt[cite: 2, 5].
4. **Auffüllen & Mischen:** Verbleibende Stellen werden aus dem Modus-Pool ergänzt und anschließend per Fisher-Yates-Shuffle gemischt[cite: 2, 5].
5. **Offline-Filter (`is_blacklisted`):** Prüft Kandidaten gegen eine kleine integrierte Denylist, Wiederholungen (4+ gleiche Zeichen), auf-/absteigende 4er-ASCII-Sequenzen sowie bekannte schwache Fragmente. Nach maximal `MAX_GENERATION_ATTEMPTS` (128 Versuchen) wird im Fehlerfall kein Passwort angezeigt (`generated = false`)[cite: 2, 5].

---

## Zeichensatz-Modi

| Modus (UI) | Enum | Zeichenumfang | Pflichtklassen | Einordnung & Empfehlung |
| :--- | :--- | :--- | :--- | :--- |
| `ZAHLEN` | `ModeDigits` | `0–9` | Ziffern | Numerische Codes, PIN-ähnliche Strings |
| `BUCHST.` | `ModeLetters` | `a–z`, `A–Z` | Klein- & Großbuchstaben | Wenn Sonderzeichen und Ziffern unerwünscht sind |
| `ZAHL+TXT` | `ModeAlphaNum` | `0–9`, `a–z`, `A–Z` | Ziffern, Klein- & Großbuchstaben | Solide Basis-Kompatibilität |
| `TEXT+SZ` | `ModeSymbols` | `0–9`, `a–z`, `A–Z` + Sonderzeichen | Ziffern, Buchstaben, Sonderzeichen | Meist beste Wahl für Web-Logins und Systeme |
| `UML.+SZ` | `ModeGerman` | Wie `TEXT+SZ` + `äöüÄÖÜß` | Alle Klassen inkl. Umlaute | Standard-Startwert (Länge `20`, Bereich `8–32`)[cite: 1, 2, 5] |

---

## Bedienung & Navigation

### Einstellungsseite (`PageSettings`)
- **`UP` / `DOWN`:** Passwortlänge zwischen `8` (`PW_MIN`) und `32` (`PW_MAX`) ändern[cite: 2, 5].
- **`LEFT` / `RIGHT`:** Zeichensatz-Modus zyklisch wechseln[cite: 2, 5].
- **`OK`:** Passwort generieren und zur Ausgabeseite wechseln[cite: 2, 5].
- **`BACK`:** App beenden[cite: 2, 5].

### Ausgabeseite (`PageOutput`)
- **`OK` (`RENEW`):** Neues Passwort mit den aktuellen Einstellungen erzeugen[cite: 2, 5].
- **`LEFT` (`SETUP`):** Zurück zur Einstellungsseite wechseln[cite: 2, 5].
- **`BACK`:** App beenden[cite: 2, 5].

---

## Build, Installation & Deployment

1. **uFBT einrichten:** Installiere das offizielle Flipper Zero Microbuild Tool (`ufbt`) gemäß der Flipper-Dokumentation[cite: 5].
2. **Repository klonen:**
   ```bash
  git clone https://github.com/fabpae/Password-Generator-v2.git
   cd flipper-password-generator-v2
