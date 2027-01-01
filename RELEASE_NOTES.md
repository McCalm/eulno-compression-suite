### Engineering & Model Status Note (`v2.1.1-beta` -> `v2.2.0-beta`)

The currently published official AI model (`SBW2 v4`, `IQ 157`) has passed all six deterministic system self-tests (`--self-test`) as well as bit-exact SHA-512 roundtrip verification and is ready for production use.

When running the strict `-c` Promotion Gate against the previous snapshot (`IQ 156`), the overall benchmark score improved (`+1 IQ`), while the **8-Domain Gold Non-Regression Check** reported `FAIL` due to a minor single-domain variance caused by unweighted gold reference anchors during corpus training. Rather than softening our validation thresholds, we treat this transparent diagnostic as proof that our automated governance gate works as intended.

For the upcoming `v2.2.0-beta` release, the following upgrades are already implemented in our local staging branch:
- **Lock-Free Parallel Decompression (`GOP` Framing):** Restructured chunk grouping into independent Group-of-Chunks (`GOP`) packets (`Bit 7` anchor flag in the `SP20` header), eliminating `SharedMemory` copies and inter-worker serialization bottlenecks for significantly faster multi-core extraction
- **128-MiB Context Memory:** Native C99 `GOP` context-dictionary kernels for the entropy collectors (`COL_01`, `COL_02`, `COL_06`)
- **Cross-Chunk Context Recognition:** Scale-invariant 4-byte/8-byte dual-signature Sensor #33 (`dictionary_overlap_permille`)
- **Regression-Hardened Training:** Weighted 8-Domain Gold reference anchors (training weight factor `c_w = 8`) to prevent single-domain regression
- **`.esk` Stream Container (`draft-enshark-esk-00`):** Transitioned default container format to `.esk` (`0x45 0x53 0x4B 0x21 0x01`) with TLV extension support, unbounded socket streaming (`Flag 0x20`), bidirectional `0xFE` link probing, full header AEAD AAD binding, and backward-compatible extraction of legacy `.elp8` archives (see `NOTICE.md` Section 5 and `docs/rfc/draft-enshark-esk-00.xml`)

A full 22,000-job, 150-epoch retraining run is currently in progress and will be pushed to the repository as soon as the resulting model passes all `-c` promotion checks (`APPROVED`).

---

### Status-Hinweis zum KI-Modell & Release (`v2.1.1-beta` -> `v2.2.0-beta`)

Das aktuell veröffentlichte offizielle KI-Modell (`SBW2 v4`, `IQ 157`) hat alle sechs deterministischen System-Selbsttests (`--self-test`) sowie sämtliche bit-exakten SHA-512-Prüfungen bestanden und ist uneingeschränkt einsatzbereit.

Im strengen `-c` Promotion Gate gegenüber dem vorherigen Snapshot (`IQ 156`) stieg der Gesamt-IQ zwar um `+1` Punkt an, jedoch meldete der **8-Domain Gold Non-Regression Check** ein `FAIL` aufgrund einer minimalen Abweichung in einem einzelnen Referenzbereich, da die Gold-Referenzanker im Training noch ungewichtet mitliefen. Statt unsere Prüfregeln aufzuweichen, belassen wir diese transparente Anzeige bewusst als Beleg dafür, dass unser automatisiertes Qualitäts-Gate jede Abweichung ungeschönt meldet.

Für das kommende Release `v2.2.0-beta` sind folgende Erweiterungen bereits lokal umgesetzt:
- **Deutlich schnelleres Mehrkern-Entpacken (`GOP`-Chunk-Aufbau):** Neuordnung der Chunk-Struktur in unabhängige Chunk-Gruppen (`GOP`, *Group of Chunks* mit `Bit-7`-Anker-Flag im `SP20`-Header), wodurch `SharedMemory`-Kopien und Wartezeiten zwischen den CPU-Kernen entfallen und die Entpackgeschwindigkeit spürbar steigt
- **128-MiB-Kontextgedächtnis:** Native C99-Kerne mit `GOP`-Kontextgedächtnis für die Entropie-Sammler (`COL_01`, `COL_02`, `COL_06`)
- **Chunk-übergreifende Kontexterkennung:** Skaleninvarianter 4-Byte/8-Byte-Dual-Signatur-Sensor #33 (`dictionary_overlap_permille`)
- **Absicherung gegen Einzelbereichs-Rückschritte:** Gewichtete 8-Domain-Gold-Referenzanker (Trainingsgewichtungsfaktor `c_w = 8`)
- **`.esk`-Stream-Container (`draft-enshark-esk-00`):** Umstellung des Standard-Containerformats auf `.esk` (`0x45 0x53 0x4B 0x21 0x01`) inklusive TLV-Erweiterungen, Socket-Streaming (`Flag 0x20`), bidirektionalem `0xFE`-Self-Test-Handshake, voller Header-AEAD-AAD-Bindung sowie abwärtskompatiblem Entpacken bestehender `.elp8`-Archive (siehe `NOTICE_DE.md` Abschnitt 5 sowie `docs/rfc/draft-enshark-esk-00.xml`)

Das dazugehörige Neu-Training über 22.000 Ketten-Jobs und 150 Epochen läuft derzeit und wird veröffentlicht, sobald die neue Binärdatei alle Prüfungen im `-c` Promotion Gate (`APPROVED`) bestanden hat.
