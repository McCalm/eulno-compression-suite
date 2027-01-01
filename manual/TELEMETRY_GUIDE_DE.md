
# enshark (.esk) — Leitfaden zur CLI-Telemetrie & Statusausgabe

**Projekt:** enshark (`v2.2.0-beta`) — Deterministische Integer- & Neuronale Kompressions-Engine  
**Autor:** Robin Heilos (McCalm)  
**Lizenz:** GNU AGPLv3 / Commercial Enterprise  

Dieses Dokument erklärt alle Bereiche der Konsolen- und TUI-Telemetrie von `enshark` (`enshark_cli.exe` und `shark_pack.py`) in klarer, allgemeinverständlicher Sprache — sowohl für Endanwender als auch für Entwickler und System-Auditoren.

---

## 1. Der Start-Header (System- & Ressourcen-Übersicht)

Zu Beginn jedes Pack- oder Entpackvorgangs zeigt `enshark` einen 78 Zeichen breiten Statusblock mit allen aktiven Hardware-, Sicherheits- und KI-Parametern:

    ==============================================================================
     enshark v2.2.0-beta (.esk)  | License: GNU AGPLv3 / Commercial Enterprise
    ==============================================================================
     Timestamp         : Thu 2026-12-31 11:21:30
     Task              : Compress Directory
     Engine/Cores      : BALANCED (16x) | 16/16 Phys (32 Thr)
     CPU Cache         : L1: 32 KB/core | L2: 1.0 MB/core | L3: 128.0 MB
     AI-Binary         : SBW2 v4 [OFFICIAL] | b21688e3.. | 20,334 Samples
     Memory Pool       : 15.73/26.45 GB (59%) | Cores: 1/16 | OS: 4.7 GB
     Source            : d:\test\Testing
     Output            : d:\test\Testing.esk
     Current File      : (7372/7388) Finanzamt/Finanzamt2026/wstyle_base26.rcc 😉
    ==============================================================================


### Bedeutung der einzelnen Zeilen

| Feld | Bedeutung |
| :--- | :--- |
| **`Timestamp`** | Exakter Startzeitpunkt des Vorgangs (Wochentag, Datum, Uhrzeit). |
| **`Task`** | Art der aktuellen Aufgabe: `Compress File` (Einzeldatei packen), `Compress Directory` (Ordner inkl. Unterordner bündeln & packen) oder `Extract & Verify Archive` (Archiv entpacken & per SHA-512 prüfen). |
| **`Engine/Cores`** | Zeigt den gewählten Kompressionsmodus (`FAST`, `BALANCED`, `MAX`, `COMPETITION`), den internen Such-/Parallelitätsfaktor `(16x)` sowie die genutzten physischen CPU-Kerne (`16/16 Phys`) und logischen Threads (`32 Thr`). |
| **`CPU Cache`** | Erkannte L1-, L2- und L3-Cache-Größen des Prozessors. `enshark` richtet seine Block- und Wörterbuchgrößen automatisch daran aus, damit Daten möglichst im schnellen Prozessor-Cache bleiben. |
| **`AI-Binary`** | Status des neuronalen Routing-Modells (**S**hark **B**rain **W**eights v2): `[OFFICIAL]` = offiziell signiertes, per SHA-512 verifiziertes Modell (`[CUSTOM -u]` bei eigenen Trainingsgewichten); `b21688e3..` = verkürzter SHA-512-Fingerabdruck zum Schutz vor Manipulation; `20,334 Samples` = Anzahl der trainierten Datenmuster im Modell. |
| **`Memory Pool`** | Echtzeit-Überwachung des Arbeitsspeichers: `15.73/26.45 GB (59%)` = aktuell genutzter RAM gegenüber dem freigegebenen enshark-Budget; `Cores: 1/16` = aktuell aktiv rechnende C99-Worker-Kerne; `OS: 4.7 GB` = fest reservierter Sicherheits-Puffer für Windows (verhindert Auslagerung/Ruckeln). |
| **`Source` / `Output`** | Quell- und Zielpfad. Lange Ordnerpfade werden automatisch so gekürzt (`Ordner...\Dateiname.ext`), dass der vollständige Dateiname immer lesbar bleibt. |
| **`Current File` / `Current Plan`** | In der Live-TUI (`enshark_cli.exe`) wird hier live die aktuell verarbeitete Datei angezeigt. Im reinen Konsolenmodus (`python shark_pack.py`) steht hier stattdessen `Current Plan` mit der Gesamtbeschreibung der aktiven Phase. |

---

## 2. Die Live-Fortschrittszeile (Ticker)

Während der Verarbeitung aktualisiert sich die untere Statuszeile alle 0,5 Sekunden in einem festen 78-Zeichen-Spaltenraster (ohne Springen der Trennstriche oder Abschneiden von Bezeichnungen):

    [COMPRESS]  26.9% (36...35/830) | 887.3s |  17.32 MB/s | 16/16c | C5:Mix-32K

* **`[COMPRESS]` / `[EXTRACT]`**: Kennzeichnet, ob gerade gepackt oder entpackt wird.
* **`26.9%`**: Gewichteter Gesamtfortschritt über alle Phasen hinweg (berücksichtigt sowohl die Vorbereitung/Bündelung als auch die unterschiedliche Rechendauer der einzelnen Datenblöcke).
* **`(36...35/830)`**: `36` = Datenblock (Chunk), an dem aktuell gearbeitet wird; `...` = 4-Takt-Aktivitätsanimation (` ` → `.` → `..` → `...`); `35/830` = bereits fertiggestellte Datenblöcke von insgesamt 830 Blöcken. *(In Phase 1 steht hier stattdessen im festen 11-Zeichen-Feld z. B. `6401f...` oder `scanning...`.)*
* **`887.3s`**: Bisher verstrichene Laufzeit in Sekunden.
* **`17.32 MB/s`**: Real gemessener Gesamtdurchsatz (verarbeitete Originaldaten geteilt durch bisherige Laufzeit).
* **`16/16c`**: Aktiv rechnende C99-Worker-Kerne gegenüber dem freigegebenen Kern-Budget.
* **`C5:Mix-32K` / `Prepare File` / `Restore File`**: Kompakt-Kennung des aktuell dominierenden Kompressions-Spezialisten (`C0:RawBypass` .. `C5:Mix-32K`) bzw. der aktiven Verarbeitungsphase.

---

## 3. Die Abschluss-Telemetrie (Ergebnis & KI-Bilanz)

Nach Abschluss des Laufs gibt `enshark` die vollständige Kompressions-, Performance- und KI-Bilanz aus:

    Status            : Archive created successfully : PASS
    Original size     : 16,110,049,969 Bytes
    ESK size          : 7,438,718,485 Bytes (46.17% | Saved: +53.83%)
    Total time        : 1734.92 s (8.86 MB/s)
    Winning Cores     : [RawBypass] CORE_00_RAW_ENTROPY    x361 (RAW_BYPASS)
                        [Bin-PyrLZ] CORE_02_BINARY         x157 (IDENT+PYRLZ)
                        [Mix-32K  ] CORE_05_MIXDATA        x120 (IDENT+RANS)
                        [Text-rANS] CORE_01_TEXT           x106 (IDENT+RANS)
                        [Mix-32K  ] CORE_05_MIXDATA        x39 (IDENT+LDR22)
                        [Helix-Str] CORE_04_STRUCT         x22 (IDENT+PYRLZ)
                        [Mix-32K  ] CORE_05_MIXDATA        x11 (E8E9+LDR22)
                        [Mix-32K  ] CORE_05_MIXDATA        x4 (E8E9+E8E9+LDR22)
                        [Tensor-3D] CORE_03_TENSOR         x3 (IDENT+PYRLZ)
                        [Mix-32K  ] CORE_05_MIXDATA        x3 (E8E9+RANS)
                        [Tensor-3D] CORE_03_TENSOR         x1 (GRAY3+PYRLZ)
                        [Bin-PyrLZ] CORE_02_BINARY         x1 (E8E9+PYRLZ)
                        [Text-rANS] CORE_01_TEXT           x1 (E8E9+RANS)
                        [Mix-32K  ] CORE_05_MIXDATA        x1 (HELIX3D+RANS)
    AI Brain Cortex   : S=56.5% | L=100.0% | R=0.0% | 469/830 | Anchor: 0
    Wheel-8 Anchor    : S0 = Sector 2 | Chunks: 830 | SHA-512 Verified


### 3.1 Größen- und Zeitwerte
* **`Original size`**: Exakte Gesamtgröße der Quelldaten in Bytes.
* **`ESK size`**: Größe der fertigen `.esk`-Archivdatei in Bytes, dahinter die verbleibende Restgröße (`46.17%`) und die tatsächliche Platzersparnis (`Saved: +53.83%`).
* **`Total time`**: Gesamtlaufzeit vom Start bis zur fertigen Verifikation inklusive durchschnittlicher Gesamtgeschwindigkeit (`8.86 MB/s`).

### 3.2 `Winning Cores` / `Champion Core` (Die 6 Core-Klassen & Pipelines)
Ohne `-p` (`--protocol`) zeigt `Champion Core` den häufigsten Gewinner; mit `-p` listet `Winning Cores` alle eingesetzten Spezial-Pipelines nach Häufigkeit (`x361`, `x157` usw.) auf:

| Core-Klasse | Kurz-Tag | Spezialgebiet |
| :--- | :--- | :--- |
| **`CORE_00_RAW_ENTROPY`** | `[RawBypass]` | Bereits komprimierte oder verschlüsselte Daten (z. B. ZIP, JPG, MP4). Werden ohne CPU-Verschwendung 1:1 durchgereicht (`RAW_BYPASS`). |
| **`CORE_01_TEXT`** | `[Text-rANS]` | Quellcode, JSON, XML, Logs, HTML und natürliche Texte. |
| **`CORE_02_BINARY`** | `[Bin-PyrLZ]` | Ausführbare Programme (`.exe`, `.dll`), Datenbanken und allgemeine Binärdaten. |
| **`CORE_03_TENSOR`** | `[Tensor-3D]` | Audio-Waveforms (`.wav`), Rohbilder, 3D-Geometrien und mehrdimensionale Mess-/KI-Daten. |
| **`CORE_04_STRUCT`** | `[Helix-Str]` | Tabellen, CSV-Dateien und strukturierte Datensätze mit fester Satzlänge. |
| **`CORE_05_MIXDATA`** | `[Mix-32K]` | Gemischte Container und heterogene Datenblöcke. |

#### Aufbau der Pipeline-Bezeichnung in Klammern, z. B. `(E8E9+LDR22)`
1. **Vorfilter / Operator (vor dem `+`):** Bereitet die Daten mathematisch auf: `IDENT` = Identity (unverändert), `E8E9` = x86/x64-Sprungadressen-Filter für `.exe`/`.dll`, `GRAY3` = Farbkanal-Dekorrelation für 24-Bit-Bilder, `HELIX3D` = mehrdimensionaler Delta-/Geometriefilter für Tensor- und Audiodaten.
2. **Entropie-Coder / Kollektor (nach dem `+`):** Verdichtet den vorbereiteten Datenstrom verlustfrei: `PYRLZ` = mehrstufiger Wörterbuch-LZ-Kompressor, `RANS` = Kontext-modelliertes Asymmetric Numeral Systems (`rANS`), `LDR22` = Deep-Context-Range-Coder.

### 3.3 `AI Brain Cortex` & `Wheel-8 Anchor`
* **`S` (Steer / Autonomie-Quote):** Anteil der Datenblöcke, bei denen die KI direkt die beste Pipeline bestimmt hat (`469/830` Blöcke; die übrigen 361 waren `RAW_BYPASS`).
* **`L` (Learn / Trefferquote):** Prozentuale Genauigkeit der KI-Vorhersage (`100.0%` = optimale Pipeline getroffen).
* **`R` (Reset / Fallback-Quote):** Anteil der Blöcke mit klassischer Probesuche (`0.0%` = kein Fallback nötig).
* **`Anchor`:** Anzahl der Sicherheits-Resets während des Laufs (`0` = durchgehend stabil).
* **`Wheel-8 Anchor`**: Startsektor (`S0`) des 8-Sektor-Rotationsankers, Blockanzahl (`Chunks: 830`) und Gesamt-Integritätsnachweis (`SHA-512 Verified`).

---

## 4. Die 5-Punkte-Integritätsprüfung (`[1/5]` bis `[5/5]`)

    [1/5] RFC 88B Container & Big-Endian Framing     : PASS
    [2/5] Vault & Cryptographic Integrity            : PASS (RFC Standard Plain)
    [3/5] --mode balanced (Scale 16x | 16 Cores)     : PASS (14 active pipelines)
    [4/5] Boundary & Size Invariant                  : PASS (16,110,049,969 B | 0B)
    [5/5] Directory ENSH v1 Archive (7398 entries)   : PASS

1. **`[1/5]` Container & Framing:** Prüft den 88-Byte- (bzw. 152-Byte-) RFC-Header und die Big-Endian-Blockgrenzen.
2. **`[2/5]` Vault & Cryptographic Integrity:** Bestätigt den gewählten Schutzmodus (`RFC Standard Plain`, `HMAC-SHA512` oder `XChaCha20-Poly1305` mit `Argon2id`).
3. **`[3/5]` Modus & Parallelität:** Bestätigt Modus (`--mode`), Kern-Skalierung und Anzahl der genutzten Pipelines (`14 active pipelines`).
4. **`[4/5]` Boundary & Size Invariant:** Garantiert bit-genaue Längentreue (`Originalgröße == Entpackte Größe`, inklusive `0-Byte`-Dateien).
5. **`[5/5]` Stream- / Verzeichnis-Invariante:** Bestätigt bei Einzeldateien den atomaren SHA-512-Stream bzw. bei Ordnern die lückenlose Wiederherstellung aller Dateien, Unterordner und Metadaten (`ENSH v1`).
