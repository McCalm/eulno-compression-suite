
# enshark (.esk) — Leitfaden zur KI-Training- & Forge-Telemetrie

**Projekt:** enshark (`v2.2.0-beta`) — Deterministische Ganzzahl- & Neuronale Kompressions-Engine  
**Autor:** Robin Heilos (McCalm)  
**Lizenz:** GNU AGPLv3 / Commercial Enterprise  

Dieser Leitfaden erklärt jeden Abschnitt der Konsolen-Telemetrie, die von der `enshark`-KI-Trainingspipeline (`forge/shark_job_builder.py` und `forge/shark_ai_train.py`) ausgegeben wird, in klarer, verständlicher Sprache – geschrieben für Entwickler, Forscher und System-Auditoren gleichermaßen.

---

## 1. Korpus-Builder & Start-Header (System- & Ressourcenübersicht)

Vor dem Trainingsstart scannt `shark_job_builder.py` die konfigurierten Laufwerke (`C:\` und `D:\`), um variable 4er-Staffelstab-Ketten (`Baton Chains` in `shark_jobs.json`) zusammenzustellen. Beim Start gibt `shark_ai_train.py` einen 78-Spalten-Statusblock mit allen aktiven Architektur- und Hardware-Parametern aus:

    ==============================================================================
     enshark v2.2.0-beta | SBW2 v4 AI TRAINING FORGE (FP=ffac90e6a48ad1e2)
    ==============================================================================
     Architecture      : 36 Sensors -> 64 ReLU -> 162 Actions (3 Experts + APEX)
     Corpus Catalog    : 22,000 Jobs across 12,916 Variable-Length Baton Chains
     Worker Allocation : 16 Active Workers (>= 50% Cores reserved for User)
     Priority Class    : Windows IDLE_PRIORITY_CLASS (Background Safe)
     Target Brain      : models/shark_brain_ffac90e6a48ad1e2.bin
     Training Policy   : 150 Epochs | Pure-Integer Q16 | Gold Anchor Weight c_w=8
    ==============================================================================

### Feld-Referenz

| Feld | Beschreibung |
| :--- | :--- |
| **`Architecture`** | Neuronale Topologie der 3D-Tetraeder-Pyramiden-KI: `36` reine Ganzzahl-Sensoren (`0 float`), `64` versteckte Singing-Bowl-ReLU-Neuronen und `162` kombinierte Aktionen, die von drei Experten-Köpfen (`KI_NEG`, `KI_POS`, `KI_NEU`) bewertet und durch `KI_APEX` fusioniert werden. |
| **`Corpus Catalog`** | Gesamtanzahl der Trainings-Abschnitte (`22,000 Jobs`), organisiert in zusammenhängende Mehr-Chunk-Sequenzen (`Baton Chains`) sowie künstliche dateiübergreifende `MIXED`-Übergänge. |
| **`Worker Allocation`** | Anzahl der parallelen C99-Mess-Threads (`-w`). Standardmäßig auf 50 % der logischen CPU-Threads begrenzt, damit der Rechner während langer Trainingsläufe flüssig bedienbar bleibt. |
| **`Priority Class`** | Prozess-Priorität im Betriebssystem (`IDLE_PRIORITY_CLASS` unter Windows), sodass Vordergrundprogramme jederzeit Vorrang vor dem Hintergrund-Training haben. |
| **`Target Brain`** | Ausgabepfad der versiegelten `PRV1`-Gewichtsdatei, verknüpft über ihren 16-stelligen SHA-512-Architektur-Fingerabdruck (`FP=ffac90e6a48ad1e2`). |
| **`Training Policy`** | Anzahl der Q16-Trainingsepochen (`150`), deterministische Festkomma-Arithmetik und der Anker-Gewichtungsfaktor (`c_w = 8`) für die 8-Domain-Gold-Referenztests. |

---

## 2. Live-Messausgabe (`[RUN]` & `[JOB]`)

Während der Korpus-Vermessung gibt jeder Job eine `[RUN]`-Startzeile, gefolgt von einer `[JOB]`-Telemetriezeile und dem schrittweisen Operator-Rollout aus:

    [RUN  01374/22000] +01374/22000 | J01393 | .txt     ( 131072 B) -> Measuring 6 C99 Collectors...
    [JOB  01374/22000] +01374/22000 | J01393 (Ch 3/3 | BatonE= 347) | TEXT -> C02_SOURCE_CODE | .txt ( 131072 B) | H0=632 H1=805 | D=1 | BestSave=958pm | LA=PASS | 9262ms | ETA 4480:48
     └─ Step 01/01 : IDENT+RANS64                                 | Save=958pm
        └─ Stop-Reason: DirectCollector (IDENT optimal)

### 2.1 Job-Header & Baton-Chain-Telemetrie

| Feld | Beschreibung |
| :--- | :--- |
| **`01374/22000`** | Gesamtfortschritt im Korpus (`abgeschlossen / Gesamtjobs`), gefolgt von `+01374/22000` (in der aktuellen Sitzung verarbeitete Jobs). |
| **`J01393`** | Eindeutige, anonymisierte Job-ID aus `shark_jobs.json`. |
| **`(Ch 3/3)`** | Position innerhalb der aktuellen **Baton Chain** (`Kettenposition / Kettenlänge`). `Ch 1/y` startet kalt ohne vorheriges Wörterbuch; `Ch 2..4/y` erbt den Kontextpuffer (`dict_buf`) sowie Sensor #33 (`dictionary_overlap_permille`) von den vorherigen Abschnitten derselben Datei. |
| **`BatonE= 347`** | Mitgeführte **Baton-Energie** (`carried_energy` in Promille `0..1000‰`), die vom vorherigen Chunk (`Ch 2/3`) an den aktuellen Chunk (`Ch 3/3`) übergeben wurde. `500` = neutraler Kaltstart; `< 400` (z. B. `347`) = ruhiger, hochgradig vorhersagbarer Vorgängerstrom; `> 700` = turbulenter oder entropiereicher Vorgängerstrom. |
| **`TEXT -> C02_SOURCE_CODE`** | Erkannte Struktur-Domäne (`TEXT`, `BINARY`, `TENSOR`, `STRUCT`, `MIXED` oder `RAW_BYPASS`) und zugeordneter Benchmark-Cluster (`C01..C08`). |
| **`.txt ( 131072 B)`** | Dateiendung der Quelldatei und exakte Abschnittsgröße in Bytes (`4 KiB` bis `2 MiB`; Ketten-Folgejobs `Ch 2..4` starten ab `64 KiB`). |

### 2.2 Entropie-, Tiefen- & Lookahead-Kennzahlen

| Kennzahl | Bereich | Beschreibung |
| :--- | :--- | :--- |
| **`H0=632`** | `0..1000‰` | **Shannon-Entropie 0. Ordnung** in Promille. Misst die reine Byte-Häufigkeitsverteilung (`0` = konstantes Einzelbyte; `1000` = gleichverteiltes, unkomprimierbares Rauschen). Niedrigere Werte zeigen starke Zeichenhäufungen an (z. B. ASCII-Text). |
| **`H1=805`** | `0..1000‰` | **Bedingte Shannon-Entropie 1. Ordnung** in Promille. Misst, wie stark jedes Byte von seinem unmittelbar vorangehenden Byte abhängt (Digramm-/Kontextvorhersagbarkeit). |
| **`D=1`** | `1..16` | **Rollout-Pipeline-Tiefe** (`Depth`). Anzahl der hintereinandergeschalteten bijektiven C99-Operatoren bis zur Minimum-Description-Length-Sättigung (`MDL`). |
| **`BestSave=958pm`** | `0..1000‰` | **Netto-Kompressionsgewinn** in Promille (`958pm` = `95,8 %` Größenreduktion inklusive Container-Header). `0pm` kennzeichnet einen unkomprimierbaren Block (`RAW_BYPASS`). |
| **`LA=PASS` / `SKIP`** | `PASS` / `SKIP` | **32-KiB-Lookahead-Verifikation**: `PASS` bestätigt, dass die auf den ersten 32 KiB gewählte Operator-Kette auch über den gesamten Abschnitt Netto-Bytes einspart; `SKIP` verwirft spekulative Ketten ohne Gesamtgewinn. |
| **`9262ms` \| `ETA`** | Zeit | Gemessene Wanduhrzeit für alle 6 C99-Sammler über alle Rollout-Tiefen, gefolgt von der geschätzten Restlaufzeit (`MM:SS`). |

### 2.3 Rollout-Schrittbaum (`Step 01/01` & `Stop-Reason`)
* **`Step 01/01 : IDENT+RANS64 | Save=958pm`**: Zeigt den gewählten bijektiven Operator (`OP_00..OP_22`, z. B. `IDENT`, `CURV1_4`, `E8E9`, `GRAY3`) zusammen mit dem optimalen Entropie-Sammler (`RANS16`, `RANS64`, `PYRLZ`, `SONAR`, `BWT`, `VORTEX`, `LDR22`) und der kumulierten Promille-Ersparnis auf dieser Stufe.
* **`Stop-Reason`**: Erklärt, warum der Rollout auf Tiefe `D` beendet wurde:
  * `DirectCollector (IDENT optimal)`: Kein Vorfilter war auf Tiefe 0 besser als die direkte Sammler-Kodierung.
  * `MDL Saturation (< min_gain)`: Eine weitere Operator-Verkettung brachte weniger als 2 Netto-Bytes Gewinn.
  * `Incompressible (RAW_BYPASS)`: Keine Aktion schlug die unkomprimierte Speicherung (`BestSave=0pm`); setzt `BatonE` zurück und leert `active_dict_buf`.

---

## 3. Epochen-Training & Periodische Checkpoint-Ausgabe

Alle 25 Jobs (sowie beim regulären Abschluss oder bei einer Pause per `Strg+C`) führt `shark_ai_train.py` die Q16-Trainingsschleife über alle bisherigen Messungen aus und gibt einen Checkpoint-Bericht aus:

    [EPOCH 150/150] TrainLoss= 142 | HardReplay= 1842 | ValHit= 941pm | Gold8= PASS
    [SAVED] models/shark_brain_ffac90e6a48ad1e2.bin (416,636 B | SBW2-IQ: 159)

* **`TrainLoss`**: Reiner Ganzzahl-Vorhersagefehler (Q16) über alle 3 Experten (`KI_NEG`, `KI_POS`, `KI_NEU`).
* **`HardReplay`**: Anzahl schwieriger Muster (`regret >= 40pm`), die mit erhöhtem Gewicht wiederholt wurden, um Entscheidungsgrenzen zu schärfen.
* **`ValHit`**: Validierungs-Trefferquote auf ungesehenen Testdaten in Promille (`941pm` = `94,1 %` innerhalb von `35pm` zum C99-Orakel¹).
* **`Gold8`**: Bestätigt, dass alle 8 kanonischen Referenz-Domänen (`C01_TEXT` bis `C08_RAW`) die Nicht-Regressions-Prüfung bestanden haben (`PASS`).

> **¹ Fußnote — Was bedeutet „C99-Orakel“?**  
> Während des Trainings probiert der native C99-Kern (`shark_worker.dll`) alle 162 Kombinationen aus Operatoren und Sammlern erschöpfend an jedem Datenblock aus, um das mathematisch bestmögliche Kompressionsergebnis („das Orakel“) als Referenzwert zu ermitteln. Im späteren Produktivbetrieb hingegen entscheidet die KI anhand der 36 Sensoren in einem einzigen Durchgang (< 1 ms), ohne alle 162 Kandidaten durchrechnen zu müssen. Ein **`ValHit`-Wert von `941pm` (`94,1 %`)** sagt vorausschauend aus, dass die KI auf völlig unbekannten Dateien in über 9 von 10 Fällen aus dem Stand eine Kompressionsrate erreicht, die höchstens `3,5 %` (`35pm`) vom theoretischen Bestmaß abweicht.

---

## 4. CLI-Prüf- & Freigabebefehle (`-b`, `-c`, `-v`)

Nach Abschluss des Trainings stehen drei reine Lese-Parameter zur Inspektion und Freigabe der erzeugten Binärdatei bereit:

| Befehl | Zweck |
| :--- | :--- |
| **`python forge\shark_ai_train.py -b`** | Zeigt den kompakten `PRV1`-Binärheader, die SHA-512-Fingerabdrücke, den `SBW2-IQ`-Wert, die Anzahl trainierter Samples, die `KI_APEX`-Q10-Fusionsgewichte und die Singing-Bowl-Sättigung. |
| **`python forge\shark_ai_train.py -c`** | Führt das **SBW2-IQ Promotion Gate** gegen den vorherigen `.snap`-Snapshot aus (`Singing-Bowl Symmetry Check` + `8-Domain Gold Non-Regression Check`). Gibt `Promotion Verdict : APPROVED` sowie die exakte `OFFICIAL_SBW2_BRAIN_SHA512`-Konstante für `commands/shark_config.py` aus. |
| **`python forge\shark_ai_train.py -v`** | Gibt das vollständige eingebettete kryptografische Gegenbeweis-Manifest aus, inklusive der Einzelergebnisse über alle 8 Gold-Benchmarks und der Operator-Nutzungsstatistik. |

