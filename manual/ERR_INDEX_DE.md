
# enshark (.elp8) v2.1.0-beta — Kanonisches Fehlercode-Register (`ERR_INDEX_DE.md`)

- **Projekt:** `enshark (.elp8)` — Deterministische Ganzzahl- & 3D-Tetraeder-Kompressions-Engine
- **Autor:** Robin Heilos (McCalm) `<mccalm@outlook.de>`
- **C99-Header:** `dll/shark_worker_internal.h` (`enum SHARK_ERR_*`)
- **Konvention:** Der Rückgabewert `0` (`SHARK_OK`) steht für eine exakte, verlustfreie Ausführung; jeder negative Rückgabewert `rc < 0` identifiziert eindeutig das betroffene Teilsystem und die Fehlerursache ohne Bereichsüberschneidungen.

---

## Übersicht der 100er-Fehlercode-Bereiche

| Code-Bereich | Modul / Schicht | Beispiel-Bezeichner (`SHARK_ERR_*`) |
| :---: | :--- | :--- |
| `0` | Alle Module | `SHARK_OK = 0` (Erfolg / exakt bitgenau rekonstruiert) |
| `-10 .. -99` | Allgemeine Parameter, Speicher & MDL | `SHARK_ERR_NULL_OR_BOUNDS = -10`, `SHARK_ERR_OOM = -11`, `SHARK_ERR_DST_CAP = -12`, `SHARK_ERR_MDL_BYPASS = -13` |
| `-100 .. -199` | `COL_01` (`dll/shark_col_01.c` — Context-rANS) | `SHARK_ERR_COL01_HDR = -101`, `SHARK_ERR_COL01_STREAM_TRUNC = -102`, `SHARK_ERR_COL01_RANS_END = -103` |
| `-200 .. -299` | `COL_02` (`dll/shark_col_02.c` — Pyramid-LZ) | `SHARK_ERR_COL02_MAGIC = -201`, `SHARK_ERR_COL02_DICT_MISMATCH = -202`, `SHARK_ERR_COL02_MATCH_OOB = -203`, `SHARK_ERR_COL02_EOF = -204`, `SHARK_ERR_COL02_MODE = -205` |
| `-300 .. -399` | `COL_03` (`dll/shark_col_03.c` — Word-Sonar) | `SHARK_ERR_COL03_MAGIC = -301`, `SHARK_ERR_COL03_VOCAB_EMPTY = -302`, `SHARK_ERR_COL03_VOCAB_CORRUPT = -303`, `SHARK_ERR_COL03_RANS_INV = -304`, `SHARK_ERR_COL03_TOK_OOB = -305`, `SHARK_ERR_COL03_LEN_MISMATCH = -306` |
| `-400 .. -499` | `COL_04` (`dll/shark_col_04.c` — 32K BWT) | `SHARK_ERR_COL04_HDR = -401`, `SHARK_ERR_COL04_CTX2_INV = -402`, `SHARK_ERR_COL04_BWT_INV = -403` |
| `-500 .. -599` | `COL_05` (`dll/shark_col_05.c` — Vortex Wave) | `SHARK_ERR_COL05_SUBHDR = -501`, `SHARK_ERR_COL05_STRIDE_FLAGS = -502`, `SHARK_ERR_COL05_RANS_DEC = -503`, `SHARK_ERR_COL05_ORDER1_ACC = -504` |
| `-600 .. -699` | `COL_06` (`dll/shark_col_06.c` — LDR22 Max) | `SHARK_ERR_COL06_HDR = -601`, `SHARK_ERR_COL06_BIT_TRUNC = -602`, `SHARK_ERR_COL06_RANK_OOB = -603`, `SHARK_ERR_COL06_RANS_END = -604` |
| `-700 .. -999` | Weitere DLLs (`shark_math`, `shark_vault`, `shark_deduplicate`, `shark_preinflate`) | `SHARK_ERR_MATH_*` (`-700..-799`), `SHARK_ERR_VAULT_*` (`-800..-899`), `SHARK_ERR_DEDUP_PREINF_*` (`-900..-999`) |

---

## 0. Erfolg & Allgemeiner Parameter-, Speicher- & MDL-Bereich (`0`, `-10` .. `-99`)

| Code | Kanonischer Bezeichner (`C99` / `Python`) | Modul | Diagnose-Bedeutung & Auslösebedingung |
| :---: | :--- | :--- | :--- |
| `0` | `SHARK_OK` | Alle | Operation erfolgreich; exakte Bijektion $\Phi^{-1}(\Phi(X)) = X$ verifiziert |
| `-10` | `SHARK_ERR_NULL_OR_BOUNDS` | Alle | `NULL`-Zeiger, negative Blocklänge oder `n > COL01_MAX_SAFE_N` / `SHARK_MAX_CHUNK` |
| `-11` | `SHARK_ERR_OOM` | Alle | Speicherallokation (`malloc`/`calloc`/`realloc`) für Arena oder LUT fehlgeschlagen |
| `-12` | `SHARK_ERR_DST_CAP` | Alle | Zielpuffer-Kapazität `dst_cap` für den Ausgabestrom zu klein |
| `-13` | `SHARK_ERR_MDL_BYPASS` | Alle | Shannon-MDL-Bypass: Komprimierte Größe $\ge$ Originalgröße (`COL_00`) |
| `-14` | `SHARK_ERR_INVALID_SCALE` | `COL_01`, `COL_03` | Ungültiger `table_scale`-Wert (erlaubt sind nur `{1, 2, 4, 16, 32, 64}`) |

---

## 1. `COL_01` — Kontextadaptiver rANS-256 Bit-Mixer (`-100` .. `-199`, `dll/shark_col_01.c`)

| Code | Kanonischer Bezeichner | Funktion | Diagnose-Bedeutung & Auslösebedingung |
| :---: | :--- | :--- | :--- |
| `-101` | `SHARK_ERR_COL01_HDR` | `col_01_..._inv` | Ungültige Symbolanzahl (`n_act`), Paaranzahl (`n_pairs`) oder abgeschnittener Header |
| `-102` | `SHARK_ERR_COL01_STREAM_TRUNC` | `col_01_..._inv` | Unterlauf beim rückwärtigen 16-Bit-rANS-Renormalisieren (`pos < hdr_len + 2`) |
| `-103` | `SHARK_ERR_COL01_RANS_END` | `col_01_..._inv` | Endzustand der rANS-Maschine `!= COL01_RANS_L` (`65536`) oder ungelesene Restbytes |

---

## 2. `COL_02` — Multi-Scale Pyramid-LZ & 64-MiB-Solid-Wörterbuch (`-200` .. `-299`, `dll/shark_col_02.c`)

| Code | Kanonischer Bezeichner | Funktion | Diagnose-Bedeutung & Auslösebedingung |
| :---: | :--- | :--- | :--- |
| `-201` | `SHARK_ERR_COL02_MAGIC` | `col_02_..._inv` | Fehlende `"EZF2"`-Kennung oder `orig_len != expected_n` |
| `-202` | `SHARK_ERR_COL02_DICT_MISMATCH` | `col_02_..._inv` | Abweichung der Solid-Wörterbuchlänge (`dict_len != d_len` in Modus `21`) |
| `-203` | `SHARK_ERR_COL02_MATCH_OOB` | `col_02_..._inv` | Match-Länge, Repeat-Offset, VIP-Slot oder Rückwärtsdistanz außerhalb gültiger Grenzen |
| `-204` | `SHARK_ERR_COL02_EOF` | `col_02_..._inv` | Range-Decoder hat über das Ende des komprimierten Stroms hinausgelesen (`eof_reads > 24`) |
| `-205` | `SHARK_ERR_COL02_MODE` | `col_02_..._inv` | Unbekanntes `EZF2`-Untermodus-Byte (erwartet: `0`, `20`, `21` oder `255`) |
| `-206` | `SHARK_ERR_COL02_LEN_OVERFLOW` | `col02_brc_decode_len` | Dekodierte Match-Länge überschreitet `COL02_MAX_MATCH` (`16.777.216`) |
| `-207` | `SHARK_ERR_COL02_ARENA_FAIL` | `col02_acquire_slot` | Begrenzter 16-Slot-Arena-Pool konnte Bitmodell- oder Hashtabellen nicht anlegen |

---

## 3. `COL_03` — Wort-/XML-Tag-Vault & 2D-Ziffern-Sonar (`-300` .. `-399`, `dll/shark_col_03.c`)

| Code | Kanonischer Bezeichner | Funktion | Diagnose-Bedeutung & Auslösebedingung |
| :---: | :--- | :--- | :--- |
| `-301` | `SHARK_ERR_COL03_MAGIC` | `col_03_..._inv` | Fehlende `"EWS3"`-Kennung, Längenabweichung oder ungültige Header-Rahmengröße |
| `-302` | `SHARK_ERR_COL03_VOCAB_EMPTY` | `col_03_..._fwd` | Keine wiederkehrenden Wörter/XML-Tags erreichten den minimalen MDL-Gewinn |
| `-303` | `SHARK_ERR_COL03_VOCAB_CORRUPT` | `col03_unpack_vocab` | Beschädigte Front-Coding-Wörterbuchtabelle (`vlen > 16384` oder Präfixüberlauf) |
| `-304` | `SHARK_ERR_COL03_RANS_INV` | `col_03_..._inv` | Innere `COL_01`-rANS-Dekompression des Token-Stroms fehlgeschlagen |
| `-305` | `SHARK_ERR_COL03_TOK_OOB` | `col_03_..._inv` | Token-Strom abgeschnitten, ungültiger 15-Bit-Code `r >= vlen` oder Ausgabeüberlauf |
| `-306` | `SHARK_ERR_COL03_LEN_MISMATCH` | `col_03_..._inv` | Dekodierte Gesamtlänge `dpos != orig_n` |

---

## 4. `COL_04` — 32-KiB Prefix-Doubling BWT + MTF + 2-State-Markov-rANS (`-400` .. `-499`, `dll/shark_col_04.c`)

| Code | Kanonischer Bezeichner | Funktion | Diagnose-Bedeutung & Auslösebedingung |
| :---: | :--- | :--- | :--- |
| `-401` | `SHARK_ERR_COL04_HDR` | `shark_worker_col_04_..._inv` | Kachel-Header ungültig (`sub_n > 32768`, `i0 >= sub_n` oder Längenabweichung) |
| `-402` | `SHARK_ERR_COL04_CTX2_INV` | `col04_ctx2_dec` | 2-State-Markov-rANS-Stromunterlauf oder ungültiger Endzustand nach Renormalisierung |
| `-403` | `SHARK_ERR_COL04_BWT_INV` | `col04_bwt_mtf_inv` | Ungültiger primärer BWT-Index `i0` bei der Last-to-First-(LF)-Rücktransformation |
| `-404` | `SHARK_ERR_COL04_TABLE_CORRUPT` | `col04_unpack_table` | Bitmasken-Frequenztabelle beschädigt oder normierte Summe `!= 4096` |

---

## 5. `COL_05` — Stitched-Stride, IEEE-754 ROL1 & Wellen-Kaskade (`-500` .. `-599`, `dll/shark_col_05.c`)

| Code | Kanonischer Bezeichner | Funktion | Diagnose-Bedeutung & Auslösebedingung |
| :---: | :--- | :--- | :--- |
| `-501` | `SHARK_ERR_COL05_SUBHDR` | `shark_worker_col_05_..._inv` | Subblock-Anzahl, Modus-Byte (`0`/`1`) oder Spur-Nutzlastlänge ungültig |
| `-502` | `SHARK_ERR_COL05_STRIDE_FLAGS` | `shark_worker_col_05_..._inv` | Ungültiger Stride (`nicht in 1..4`), gesetzte Reserve-Bits (`0xE0`) oder Tail-Länge |
| `-503` | `SHARK_ERR_COL05_RANS_DEC` | `shark_worker_col_05_..._inv` | Statische `shark_rans256_dec`-Dekompression einer Datenspur fehlgeschlagen |
| `-504` | `SHARK_ERR_COL05_ORDER1_ACC` | `col05_order1_bwd` | Prüfsummen-Endbyte der Order-1-Integration stimmt nicht (`buf[n - 1] != final_acc`) |
| `-505` | `SHARK_ERR_COL05_TRAIL_MISMATCH` | `shark_worker_col_05_..._inv` | Ungelesene Restbytes im Subblock oder `dst_pos != expected_n` |

---

## 6. `COL_06` — 22-Experten Log-Depth-Rank & 4x Logit-APM Mixer (`-600` .. `-699`, `dll/shark_col_06.c`)

| Code | Kanonischer Bezeichner | Funktion | Diagnose-Bedeutung & Auslösebedingung |
| :---: | :--- | :--- | :--- |
| `-601` | `SHARK_ERR_COL06_HDR` | `shark_worker_col_06_..._inv` | Ungültiges aktives Alphabet (`n_act`), Paartabelle (`n_pairs`) oder abgeschnittener Header |
| `-602` | `SHARK_ERR_COL06_BIT_TRUNC` | `shark_worker_col_06_..._inv` | Rückwärtiger rANS-Unterlauf beim Dekodieren der Log-Depth-Rank-Bits |
| `-603` | `SHARK_ERR_COL06_RANK_OOB` | `shark_worker_col_06_..._inv` | Rekonstruierter Log-Depth-Rank `rec_r >= n_act` |
| `-604` | `SHARK_ERR_COL06_RANS_END` | `shark_worker_col_06_..._inv` | Endzustand der rANS-Maschine `!= COL01_RANS_L` (`65536`) oder ungelesene Strombytes |

---

## 7. Reservierte Bereiche weiterer nativer Bibliotheken (`-700` .. `-999`)

| Code-Bereich | Domäne | Native Bibliothek | Status |
| :---: | :--- | :--- | :--- |
| `-700` .. `-799` | Bijektive Operatoren (`OP_00..OP_22`) & Physik-Sensorik | `dll/shark_math.c` (`shark_math.dll`) | Reserviert für `OP_*`-Audit-Abgleich |
| `-800` .. `-899` | Argon2id-KDF & XChaCha20-Poly1305 AEAD Vault | `dll/shark_vault.c` (`shark_vault.dll`) | Reserviert für `VAULT_*`-Audit-Abgleich |
| `-900` .. `-999` | Gear-Hash-CDC-Deduplizierer & Pre-Inflate | `dll/shark_deduplicate.c`, `dll/shark_preinflate.c` | Reserviert für `DEDUP`/`PREINF`-Abgleich |

