# ==============================================================================
# FILE:         docs/manual/ENSHARK_SPEC_AI_BRAIN_DE.md
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     EULNO
# PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
# MODULE:       Normative Binär- & Mathematik-Spezifikation (SBW2 v4 & PRV1)
# VERSION:      v2.1.1-beta
# DATE:         2026-12-28 
# ==============================================================================

# Normative Spezifikation: `models/shark_brain_<FP16>.bin` (`SBW2 v4` / `PRV1`)

## 1. Geltungsbereich, normative Konventionen & Grundprinzipien

Dieses Dokument definiert das binäre Containerformat, die rein ganzzahligen ($\mathbb{Z}$) neuronalen Inferenzgleichungen der 3D-Tetraeder-Pyramide, die 36-Sensoren-Merkmalsextraktion, das deterministische Standardmessverfahren `SBW2-IQ-BENCH-V1`, die kryptografische Integritätsprüfung sowie die `models/`-Governance für **enshark (`.elp8`)**.

Die Schlüsselwörter **„MUSS“**, **„DARF NICHT“**, **„ERFORDERLICH“**, **„SOLL“**, **„SOLL NICHT“** und **„OPTIONAL“** in diesem Dokument sind gemäß IETF RFC 2119 und RFC 8174 auszulegen.

### 1.1 Fundamentale Invarianzen
1. **Null-Float-Determinismus ($\mathbb{Z}$-reine Laufzeit-Inferenz):** Alle 36 Sensorextraktionen, Vorwärtspässe der 3D-Tetraeder-Pyramide, Nutzenbewertungen und Minimum-Description-Length-(MDL)-Schnittentscheidungen zur Laufzeit **MÜSSEN** ausschließlich mit vorzeichenbehafteter bzw. vorzeichenloser Ganzzahlarithmetik (`int32` / `int64` / `uint32` / `uint64`) arbeiten. IEEE-754-Gleitkommaoperationen (`float` / `double`) **DÜRFEN NICHT** während der Inferenz verwendet werden, um bit-identisches Routing auf x86-64-, ARM64- und RISC-V-Prozessoren zu garantieren.
2. **Strikte Bijektivität:** Jeder mathematische Operator (`OP_00..OP_22`) und jeder Entropie-Sammler (`COL_00..COL_06`) **MUSS** $\Phi^{-1}(\Phi(X)) = X$ für jede Bytefolge $X \in \{0,\dots,255\}^*$ erfüllen. Das eigenständige Entpacken (`-x`) **MUSS** ausschließlich auf selbstbeschreibenden `SP20`-Chunk-Headern basieren und **DARF NICHT** vom Vorhandensein einer `.bin`-Gewichtsdatei abhängen.
3. **Zero-Trust-Binärprüfung & Governance:** Jede Gewichtsdatei (`models/shark_brain_<FP16>.bin`) **MUSS** vor dem ersten Inferenzschritt Symlink-/Path-Traversal-Prüfungen, exakte Dateilängen- und Bereichsprüfungen, die `Q10`-Apex-Summenprüfung, den Architektur-Fingerprint-Abgleich (`FP16`), die `PRV1`-Manifestprüfung sowie die kryptografische `SHA-512`-Prüfung bestehen.

---

## 2. Binärformat-Spezifikation: `SBW2 v4` (`PRV1`-versiegelter Container)

Alle Mehrbyte-Ganzzahlfelder in `SBW2 v4` **MÜSSEN** in **Big-Endian (BE)** Netzwerk-Byte-Reihenfolge (`>4sHIIIQI3i`) gespeichert werden.

### 2.1 42-Byte-Big-Endian-Header (`Bytes 0..41`)

| Offset | Größe | Typ | Feldname | Normative Regel / Wert |
| :--- | :--- | :--- | :--- | :--- |
| `0` | `4 B` | `char[4]` | `magic` | **MUSS** ASCII `"SBW2"` (`0x53 0x42 0x57 0x32`) sein. |
| `4` | `2 B` | `uint16` | `format_version` | **MUSS** `4` (`SBW2 v4`) sein. |
| `6` | `4 B` | `uint32` | `sensor_count` | **MUSS** `36` (`SBW2_INPUT_SENSOR_COUNT`) sein. |
| `10` | `4 B` | `uint32` | `hidden_count` | **MUSS** `64` (`SBW2_HIDDEN_NEURON_COUNT`) sein. |
| `14` | `4 B` | `uint32` | `num_actions` | **MUSS** `1 <= num_actions <= 162` (`PYRAMID_ACTION_COUNT`) erfüllen. |
| `18` | `8 B` | `uint64` | `timestamp_unix` | UNIX-Erstellungs-/Versiegelungszeitstempel (Sekunden). |
| `26` | `4 B` | `uint32` | `sample_count` | Anzahl verifizierter Trainingsbeispiele im Modell. |
| `30` | `4 B` | `int32` | `apex_neg_q10` | `KI_APEX`-Gewicht für den `KI_NEG`-Pol ($\ge 0$). |
| `34` | `4 B` | `int32` | `apex_pos_q10` | `KI_APEX`-Gewicht für den `KI_POS`-Pol ($\ge 0$). |
| `38` | `4 B` | `int32` | `apex_neu_q10` | `KI_APEX`-Gewicht für den `KI_NEU`-Pol ($\ge 0$; `neg + pos + neu == 1024`). |

### 2.2 Drei-Experten-`Q16`-Tensor-Nutzdaten (`406.656 Bytes` bei `num_actions = 162`)
Direkt nach Byte `41` folgen die drei Basis-Experten des Tetraeders — **`KI_NEG`**, **`KI_POS`** und **`KI_NEU`** — lückenlos in Big-Endian `int32` Row-Major-Anordnung (`out_dim = num_actions * 3 = 486`):
1. **`W1` (`[64][36]` `int32` = `2.304` Werte = `9.216 Bytes`):** Begrenzt auf $[-32.767, +32.767]$.
2. **`W2` (`[486][64]` `int32` = `31.104` Werte = `124.416 Bytes`):** Begrenzt auf $[-131.072.000, +131.072.000]$.
3. **`B2` (`[486]` `int32` = `486` Werte = `1.944 Bytes`):** Begrenzt auf $[-131.072.000, +131.072.000]$.

Pro Experte: $9.216 + 124.416 + 1.944 = 135.576\text{ Bytes}$. Über alle 3 Experten: $3 \times 135.576 = 406.656\text{ Bytes}$. Loader **MÜSSEN** vor dem Auspacken `len(payload) >= 42 + expected_matrix_bytes` prüfen.

### 2.3 Optionaler `PRV1`-Gegenbeweisblock & abschließendes 64-Byte-`SHA-512`-Siegel
* **`PRV1`-Manifestblock (Optional):** Falls an Offset `42 + expected_matrix_bytes` vorhanden, **MUSS** er mit `b"PRV1"` (`4 B`) + `manifest_len` (`uint32` BE) beginnen, gefolgt von `manifest_len` UTF-8-Bytes mit eingebettetem `ARCHITECTURE_FINGERPRINT_16` (`FP16`) und dem 8-Domänen-GoldGate-Nachweis.
* **Abschließendes `SHA-512`-Integritätssiegel (`raw[-64:]`):** Die letzten 64 Bytes der Datei **MÜSSEN** exakt `SHA-512(raw[:-64])` entsprechen. Jede Ein-Bit-Verfälschung oder Kürzung **MUSS** zur sofortigen Abweisung der Datei führen.

---

## 3. Mathematische Definition des 36-Sensoren-Vektors ($\vec{x} \in [0, 1000]^{36}$)

Jedes Eingabe-Streamfenster wird deterministisch in reiner Ganzzahlarithmetik ($\mathbb{Z}$, `0 Float`) auf $\vec{x} = (x_0, x_1, \dots, x_{35})^\top$ in Promille $[0, 1000]$ abgebildet:
* **$x_0 \dots x_{31}$ (32 Stream-Geometrie- & Physik-Invarianten):** Logarithmisch skalierte Chunk-Größe, Shannon-Entropie 0. Ordnung $H_0$, bedingte Entropie 1. Ordnung $H_1$, Min-Entropie $H_\infty$, Rényi-Entropie $H_2$, Anteil eindeutiger Symbole, Spalten-Stride-Glattheit ($s \in \{1,2,4,8\}$), druckbares ASCII, Null-Byte-Dichte, RLE-Laufdichte, High-Bit-Dichte, Viertelblock-Stationaritätsdrift, Bit-Plane-Korrelation, Nibble-Skew-Index, x86-64-`E8/E9`-Call-Dichte, UTF-8-Mehrbyte-Anteil, IEEE-754-Exponenten-Regularität sowie Pipeline-Tiefenkodierung.
* **$x_{32} \dots x_{35}$ (4 kausale $\mathbb{Z}^4$-Stream-Baton-Features):** $(h_{0,\text{prev}}, h_{1,\text{prev}}, E_{\text{carried}}, \text{op}_{\text{prev}})$, die bijektiv über zusammenhängende Chunks weitergereicht und an Mischdaten- oder Wellengrenzen deterministisch zurückgesetzt werden.

---

## 4. 4-Knoten-3D-Tetraeder-Vorwärtspass (`Q16` / `Q10`)

Für jeden Basis-Experten $e \in \{\text{KI\_NEG}, \text{KI\_POS}, \text{KI\_NEU}\}$:
1. **Hidden-Schicht (`36 -> 64 ReLU`):**
   $$a^{(e)}_h = \max\!\left(0,\; \left(\sum_{j=0}^{35} W^{(1,e)}_{h,j} \cdot x_j\right) \gg 4\right), \qquad h \in \{0,\dots,63\}.$$
2. **Ausgangsschicht (`64 -> 486` Aktions-Köpfe):** Für jede Aktion $k \in \{0,\dots,161\}$ und jeden Kopf $m \in \{0,1,2\}$ ($o = 3k + m$):
   $$y^{(e)}_o = \left(b^{(2,e)}_o + \sum_{h=0}^{63} W^{(2,e)}_{o,h} \cdot a^{(e)}_h\right) \gg 16.$$
3. **`KI_APEX` `Q10`-Meta-Fusion (`wn + wp + wm == 1024`):**
   $$\widehat{y}_o = \left(w_{\text{neg}} \cdot y^{(\text{NEG})}_o + w_{\text{pos}} \cdot y^{(\text{POS})}_o + w_{\text{neu}} \cdot y^{(\text{NEU})}_o\right) \gg 10,$$
   woraus die prognostizierte Platzersparnis $\widehat{s}_k = \min(1000, \max(0, \widehat{y}_{3k}))$, die Pack-Latenz $\widehat{t}^{\text{enc}}_k = \max(1, \widehat{y}_{3k+1})$ und die Entpack-Latenz $\widehat{t}^{\text{dec}}_k = \max(1, \widehat{y}_{3k+2})$ für die Modus-Arbitrierung (`fast`, `balanced`, `max`, `competition`) hervorgehen.

---

## 5. Deterministisches Standardmessverfahren: `SBW2-IQ-BENCH-V1`

Zur objektiven, reproduzierbaren Bewertung und Vergleichbarkeit von `.bin`-Gewichtsmatrizen über alle CPU-Architekturen hinweg definiert **enshark** den rein ganzzahligen **`SBW2-IQ` (Compression Resonance Quotient)** auf einem 20-Vektor-C99-Prüfstand:
* **20 deterministische Referenz-Vektoren:** 8 kanonische Gold-Domänen (`G01..G08`), 8 unabhängige Struktur-Holdout-Vektoren (`H09..H16`) sowie 4 Anti-Overfitting-PRNG-Vektoren, deren Seed aus den ersten 64 Bit des `SHA-512`-Hashs der Kandidaten-Datei gebildet wird (`A17..A20`).
* **Vier gewichtete Promille-Säulen (`[0..1000]`):**
  1. `OracleEff_pm` (`40 %`): Erreichte C99-Netto-Byte-Ersparnis im Verhältnis zum erschöpfend gemessenen C99-Oracle-Optimum.
  2. `RealSave_pm` (`30 %`): Tatsächlich erzielte Byte-Reduktion durch `dll/shark_math.dll` und `dll/shark_worker.dll`.
  3. `GateAcc_pm` (`15 %`): Treffgenauigkeit bei der Trennung kompressibler Daten von inkompressiblen Hoch-Entropie-Strömen (`COL_00 RAW_BYPASS`).
  4. `Vitality_pm` (`15 %`): Anteil aktiver, nicht-nulliger Neuronen über alle 64 Hidden-Units in `KI_NEG`, `KI_POS` und `KI_NEU` (inkl. Sättigungsmalus oberhalb von `850 pm`).
* **Ganzzahl-Formel ($\mathbb{Z}$, `0 Float`):**
  $$\text{SBW2-IQ} = 70 + \left\lfloor \frac{40 \cdot \text{OracleEff}_{\text{pm}} + 30 \cdot \text{RealSave}_{\text{pm}} + 15 \cdot \text{GateAcc}_{\text{pm}} + 15 \cdot \text{Vitality}_{\text{pm}}}{1000} \right\rfloor \in [70, 170].$$

---

## 6. Kanonische `models/`-Governance & `GNU AGPLv3 § 7(b) & § 7(c)`-Schutz

1. **Kanonischer Speicherort & `.snap`-Historie:** Aktive Gewichte **MÜSSEN** ausschließlich unter `models/shark_brain_<FP16>.bin` liegen. Sobald `forge/shark_ai_train.py` ein aktualisiertes Modell versiegelt, wird eine bestehende `.bin` atomar nach `models/shark_brain_<FP16>_<YYYYMMDD_HHMMSS>.snap` archiviert.
2. **Einzelner Release-Anker & `-u` (`--use-binary`)-Sperre:** `commands/shark_config.py` verankert den einen offiziellen Community-Release-Hash (`OFFICIAL_SBW2_BRAIN_SHA512`). Jedes Modell, dessen Gesamtdatei-`SHA-512` davon abweicht, **MUSS** abgewiesen werden, sofern der Benutzer nicht ausdrücklich `-u` (`--use-binary`) angibt.
3. **Community-Promotion-Gate (`python forge/shark_ai_train.py -c`):** Ein aus der Community eingereichtes Kandidaten-Modell qualifiziert sich nur dann als neuer offizieller Standard, wenn es die Klangschalen-Symmetrieprüfung besteht, auf allen 8 Gold-Domänen strikt mindestens das Niveau des Vorgänger-Snapshots hält (*Non-Regression*) und den `SBW2-IQ` messbar steigert ($\Delta\text{IQ} \ge +1$).
4. **Fork-Differenzierung (`GNU AGPLv3 § 7(b) & § 7(c)`):** Abgeleitete Werke, die das `SBW2 v4` / `PRV1`-Binärlayout und die `36 -> 64 -> 162`-Topologie exakt einhalten, bleiben interoperabel. Jedes modifizierte Format, das Header, Sensorreihenfolge, Quantisierungs-Shifts oder Netztopologie verändert, **MUSS** einen eigenen binären Magic-Bezeichner verwenden und **DARF NICHT** unter `"SBW2"` oder `"PRV1"` verbreitet werden.


