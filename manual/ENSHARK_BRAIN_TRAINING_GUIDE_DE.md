
# enshark (`v2.2.0-beta` · Legacy `SBW1`) — Trainings- & Telemetrie-Leitfaden für `shark_brain.bin` (`SBW1`)

Dieser kompakte Leitfaden beschreibt die Bedienung von `forge/brain_train.py` sowie die Bedeutung sämtlicher Spalten der Echtzeit-Mess- und Lern-Tabellen für das deterministische Ganzzahl-KI-Gehirn (**`SBW1`**, `28 → 32 ReLU → 90`, `Q16`, `0 Float`, `0 VRAM`).

*(Die formale Binärspezifikation des 128-Byte-`SHA-512`-Formats befindet sich in [`ENSHARK_SPEC_AI_BRAIN_DE.md`](ENSHARK_SPEC_AI_BRAIN_DE.md).)*

---

## 1. CLI-Parameter von `forge/brain_train.py`

| Parameter | Standard | Bedeutung & Einsatzweck |
| :--- | :---: | :--- |
| **`--roots <PFAD1> <PFAD2> ...`** | *(erforderlich beim Erstscan)* | Verzeichnisse oder Laufwerke, die **rein lesend** nach repräsentativen Dateien über alle 13 Daten-Cluster gescannt werden. |
| **`--per-ext <N>`** | `8` | Maximale Anzahl gesampelter Dateien pro Dateiendung (inkl. Dateien ohne Endung `<noext>`), um eine ausgewogene Cluster-Abdeckung zu sichern. |
| **`--retrain-only`** | `Aus` | Überspringt Dateiscan und Chunk-Messung, lädt alle bisher in `forge/lab_measurements.jsonl` gespeicherten Messdaten und trainiert daraus in ca. 15–30 Sekunden eine frisch `SHA-512`-versiegelte `shark_brain.bin`. |
| **`--rescan`** | `Aus` | Erneuert die Aufgabenliste (`forge/corpus_jobs.json`) für die angegebenen `--roots`, während bereits gesammelte Messdaten in `forge/lab_measurements.jsonl` vollständig erhalten bleiben. |
| **`--workers <K>`** | `Physische Kerne / 2` | Anzahl paralleler Worker-Prozesse für die Ground-Truth-Messung über alle 30 `(Gear, Transform, Scale)`-Aktionen. |
| **`--epochs <E>`** | `400` | Maximale Trainings-Epochen (meist greift vorher automatisch *Early Stopping* bei optimalem Validierungsfehler). |

### Typischer Arbeitsablauf (Pausieren & Fortsetzen ohne Datenverlust)
1. **Korpus-Training starten:**
   ```cmd
   python forge/brain_train.py --roots C:\ D:\data\ --per-ext 8
   ```
2. **Sauber pausieren (`Strg+C`):** Jeder abgeschlossene Job wird sofort in `forge/lab_measurements.jsonl` geschrieben. Bei einem späteren Neustart desselben Befehls setzt `brain_train.py` automatisch genau beim letzten unerledigten Job fort.
3. **Jederzeit einen fertigen Zwischenstand ziehen:**
   ```cmd
   python forge/brain_train.py --retrain-only
   ```
   Erzeugt sofort eine gültige, `SHA-512`-versiegelte `shark_brain.bin` im Hauptverzeichnis aus allen bisherigen Messungen.

---

## 2. Phase 1: Bedeutung der Mess-Tabelle (`SHANNON H0->H*`)

Während der Ground-Truth-Messung gibt `brain_train.py` alle 10 Zeilen den Tabellenkopf neu aus:

```text
PROGRESS       | CLUSTER            | EXT          |    SIZE | SHANNON H0->H* | WINNER ENGINE           | GAIN
```

| Spalte | Bedeutung | Interpretation für Analyse & Forschung |
| :--- | :--- | :--- |
| **`PROGRESS`** | `[00350/23273]` bzw. `[ALIVE HH:MM]` | Abgeschlossene Jobs / Gesamtjobs (bzw. 10-Sekunden-Herzschlag mit Fortschritt in `%`). |
| **`CLUSTER`** | `C01_MONOTONE` .. `C13_MIXED` | Erkannter physikalischer Daten-Cluster des Chunks (z. B. Text, Code, Float32-Tensor, 3D-Feld, Entropie-Strom). |
| **`EXT`** | `.xml`, `.dll`, `<noext>`, … | Dateiendung der gemessenen Quelle (`<noext>` = Dateien ohne Endung wie `enwik8`/`enwik9`). |
| **`SIZE`** | `8.00M` | Größe des gemessenen Daten-Chunks in MiB. |
| **`SHANNON H0->H*`** | `7.98 -> 5.12b` | **Shannon-Entropie 0. Ordnung (H₀)** vs. **minimale kausale Richtungs-/Stride-Entropie (\(H^*\))** in Bit/Byte (`0.00` bis `8.00b`). Zeigt sofort, ob der Chunk reiner Zufall (`8.00 -> 8.00b`) oder strukturiert komprimierbar ist. *(In `[ALIVE]`-Zeilen steht hier der Gesamtdurchsatz in `M/s`.)* |
| **`WINNER ENGINE`** | `G12_PYRAMID_RESONATOR`, `G0_RAW`, … | Diejenige der 30 `(Gear, Transform, Scale)`-Aktionen mit der höchsten real gemessenen Netto-Ersparnis. *(In `[ALIVE]`-Zeilen: aktive Worker & längste Laufzeit.)* |
| **`GAIN`** | `223pm` (oder `1.4G` in `[ALIVE]`) | **MDL-Kompressionsgewinn in Promille (`pm`)** (`223pm` = `22,3 %` Ersparnis; `0pm` = Durchreichung via `G0_RAW`). In `[ALIVE]`-Zeilen: bisher insgesamt verarbeitetes Datenvolumen in GiB. |

---

## 3. Phase 2: Bedeutung der Lern-Tabelle & Overfitting-Schutz

Nach der Mess-Phase (oder sofort bei `--retrain-only`) trainiert `brain_train.py` das kompakte `28 → 32 ReLU → 90` MLP:

```text
EPOCH      | TRAIN-LOSS (MSE) | VAL-LOSS (MSE) | TOP-1 ACC | MDL REGRET | STATUS
```

| Spalte | Bedeutung | Was ein guter Verlauf zeigt |
| :--- | :--- | :--- |
| **`EPOCH`** | `[208/400]` | Aktueller Trainingsdurchlauf über alle Trainings-Chunks. |
| **`TRAIN-LOSS (MSE)`** | `0.4791` | Mittlerer quadratischer Vorhersagefehler auf den Trainingsdaten (85 % Split). Sollte stetig fallen. |
| **`VAL-LOSS (MSE)`** | `0.4548` | Vorhersagefehler auf **ungesehenen Validierungsdaten** (15 % Split). Maßgebliche Kennzahl gegen Übertraining (*Overfitting*). |
| **`TOP-1 ACC`** | `36.9%` | Anteil der Validierungs-Chunks, bei denen die allererste Wahl (`Top-1`) exakt die beste der 30 Aktionen trifft. |
| **`MDL REGRET`** | `0.50%` | **Tatsächlicher Kompressionsverlust** der KI-Wahl gegenüber dem theoretischen Orakel. Ein Wert unter `1.00 %` bedeutet, dass das Modell über **99 %** der maximal möglichen Datenreduktion erreicht. |
| **`STATUS`** | `BEST MODEL *` / `patience 22/30` | Markiert neue Bestwerte beim `VAL-LOSS` oder zählt die Epochen ohne Verbesserung bis zum automatischen *Early Stopping* (`30/30`). |

### Vierfacher Schutz gegen Übertraining (*Overfitting*)
1. **Strikte 85 % / 15 % Train-Validation-Trennung:** 15 % der Chunks fließen niemals in die Gewichtsaktualisierung ein, sondern steuern das automatische *Early Stopping* (Wiederherstellung der besten Epoche).
2. **Kompakte Netzarchitektur (`3.866` Parameter):** Mit nur `32` versteckten Neuronen kann das Netz keine Einzeldateien auswendig lernen, sondern bildet allgemeine physikalische Regeln.
3. **Inverse-Frequency Cluster-Gewichtung:** Seltene Datenklassen werden automatisch höher gewichtet als häufige, damit keine einzelne Dateiart das Modell dominiert.
4. **Deterministische Neu-Initialisierung (`0x45554C4E4F534231`):** Jeder `--retrain-only`-Lauf trainiert sauber ab dem festen Seed über den gesamten kumulierten Datensatz (`forge/lab_measurements.jsonl`), sodass älteres Wissen niemals verloren geht.
