<div align="center">

<img src="assets/password_generator_v2_logo.png" alt="Logo" width="84" />

# Password Generator v2

**Native Flipper Zero External App (`.fap`) für hardwarebasierte Passwörter**

[![Platform](https://img.shields.io/badge/Platform-Flipper%20Zero-ff8200?style=flat-square)](#build--installation)
[![Language](https://img.shields.io/badge/Language-C%20%28uFBT%29-00599C?style=flat-square)](#build--installation)
[![License](https://img.shields.io/badge/License-MIT-2ea44f?style=flat-square)](LICENSE)

</div>

![UI Preview](assets/ui-preview.svg)

## Überblick

`Password_generator_v2` erzeugt Passwörter direkt auf dem Flipper Zero über den Hardware-RNG (`furi_hal_random_get`), Rejection Sampling gegen Modulo-Bias, Fisher-Yates-Mischung und eine Klassen-Garantie je Modus. Vor der Ausgabe läuft ein Offline-Filter gegen eine kleine Denylist sowie Wiederholungen (4+ gleiche Zeichen) und auf-/absteigende ASCII-Sequenzen (max. 128 Versuche)[cite: 1, 2, 5].

## Modi & Steuerung

| Modus | Zeichen | Steuerung | Aktion |
| :--- | :--- | :--- | :--- |
| `ZAHLEN` | `0–9` | `UP` / `DOWN` | Länge `8–32` (Standard: `20`) |
| `BUCHST.` | `a–z`, `A–Z` | `LEFT` / `RIGHT` | Zeichensatz wechseln |
| `ZAHL+TXT` | Ziffern + Buchstaben | `OK` (Setup) | Generieren & zur Ausgabe |
| `TEXT+SZ` | Ziffern + Buchstaben + Sonderzeichen | `OK` (Ausgabe) | Neu generieren (`RENEW`) |
| `UML.+SZ` | Zusätzlich `äöüÄÖÜß` (UTF-8) | `LEFT` (Ausgabe) / `BACK` | Setup / App beenden[cite: 2, 5] |

## Build & Installation

1. **uFBT** gemäß der offiziellen Flipper-Zero-Dokumentation installieren[cite: 5].
2. Im Repository `ufbt` ausführen.
3. Die erzeugte `.fap` nach `SD Card/apps/Tools/` kopieren (z. B. via qFlipper)[cite: 1, 5].
4. Auf dem Flipper Zero unter **Apps → Tools** starten[cite: 1, 5].

## Hinweise

- Die integrierte Offline-Denylist ersetzt keine vollständigen Leak-Datenbanken; die in früheren Notizen erwähnte `rockyou-30000.rule` ist eine Hashcat-Regeldatei und keine Passwortliste[cite: 2, 5].
- UTF-8-Umlaute werden nicht auf allen Systemen oder Tastaturen akzeptiert[cite: 5].
- Passwörter werden nicht dauerhaft gespeichert[cite: 5].
