# ==============================================================================
# FILE:         commands/shark_abbrevs.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     EULNO
# PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
# MODULE:       Interactive CLI Abbreviation, Operator & Collector Glossary (-s)
# VERSION:      v2.1.0-beta
# DATE:         2026-12-23 07:30
#
# DESCRIPTION:  Self-contained 78-column CLI quick reference for all enshark
#               abbreviations, 6 C99 entropy collectors (COL_00..COL_06), and
#               23 bijective C99 mathematical operators (OP_00..OP_22). Supports
#               interactive page-by-page browsing (-s) and direct lookup (-s TERM).
# ==============================================================================

from __future__ import annotations

import difflib
import os
import sys

# Tuple layout: (page_no, short_code, ref_symbol, full_title, formula_or_spec, explanation)
ABBREV_CATALOG: tuple[tuple[int, str, str, str, str, str], ...] = (


    # --- Page 1: AI Architecture, Fixed-Point Math & Governance ---
    (1, "SBW2", "SBW2_FORMAT_VERSION=4", "Singing-Bowl Wave v2 (3D-Tetrahedron AI)",
     "36 sensors -> 64 ReLU (x >> 4) -> 162 actions (3 Experts + APEX)",
     "Pure-integer neural router predicting the optimal tool chain per chunk."),
    (1, "PRV1", "SBW2_PROOF_MAGIC=PRV1", "Proof-of-Verification Manifest Block",
     "Embedded audit log + 8-Domain GoldGate sealed under SHA-512",
     "Proves bijectivity & validation accuracy directly inside the .bin file."),
    (1, "Q10", "Quotient 2^10 = 1024", "Q10 Fixed-Point Integer Scaling",
     "1.0 == 1024 (bit-shift >> 10, zero floating point)",
     "Used for APEX node fusion weights & integer base-2 logarithms."),
    (1, "Q16", "Quotient 2^16 = 65536", "Q16 Fixed-Point Integer Scaling",
     "1.0 == 65536 (bit-shift >> 16, zero floating point)",
     "Used for neural weights & dyadic epoch cooling (shift 8..11)."),
    (1, "FP16", "ARCHITECTURE_FINGERPRINT_16", "16-Char SHA-512 Architecture Fingerprint",
     "SHA-512(sensors | neurons | depth | 23 ops | 6 cols)[:16]",
     "Binds shark_brain_<FP16>.bin strictly to its exact engine version."),
    (1, "SBW2-IQ", "SBW2-IQ-BENCH-V1", "Compression Resonance Quotient [70..170]",
     "70 + (40*Oracle + 30*Save + 15*Gate + 15*Vitality) // 1000",
     "Deterministic 20-vector C99 benchmark measuring true AI intelligence."),
    (1, "KI_NEG", "Tetrahedron Node 1", "Pessimistic Regret-Guard Expert",
     "Penalizes false gains on hard-negative & noisy streams",
     "Protects compressed archives against expansion and weak predictions."),
    (1, "KI_POS", "Tetrahedron Node 2", "Optimistic Exploration Expert",
     "Focuses on high-gain multi-step mathematical transforms",
     "Discovers deep structural & tensor savings across long chains."),
    (1, "KI_NEU", "Tetrahedron Node 3", "Neutral Equilibrium Expert",
     "Balanced baseline predictor across all 8 core domains",
     "Stabilizes routing decisions and anchors validation accuracy."),
    (1, "KI_APEX", "Tetrahedron Apex", "Q10 Meta-Router & Pareto Arbitrator",
     "Fuses NEG, POS, NEU with mode speed/size weights (Q10=1024)",
     "Selects the winning action for fast, balanced, max, or competition."),


    # --- Page 2: Container, Cryptography, Bundler & Information Theory ---
    (2, "ELP8", "RFC 88-Byte Header", "enshark Lossless Pack v8 Container",
     "88-byte Big-Endian header + Wheel-8 sector table + SHA-512",
     "Streaming binary archive format supporting parallel random-access -x."),
    (2, "SP20", "SP20 Chunk Frame", "Self-Describing 6-Byte Chunk Frame",
     "b'SP20' + n_ops(1B) + collector_id(1B) + ops[n_ops]",
     "Makes every chunk self-contained so -x works without any AI model."),
    (2, "ENSH", "ENSH v1 Bundler", "enshark Deterministic Directory Serializer",
     "Canonical sorted tree + metadata + SHA-512 file deduplication",
     "Packs whole folder hierarchies into one deterministic stream."),
    (2, "EZIP", "Pre-Inflate Wrapper", "Lossless ZIP / Office / JAR Container Expander",
     "Deflate unpack -> raw XML/bin compression -> bit-exact re-zip",
     "Exposes hidden redundancy inside DOCX, XLSX, APK, JAR, and ZIP files."),
    (2, "CDC", "Content-Defined Chunking", "Gear-Hash Macro-Deduplication (32-Byte Window)",
     "Rolling 32-byte Gear mask anchor (4 KiB .. 128 KiB blocks)",
     "Finds identical blocks across shifted files and VM/backup images."),
    (2, "AEAD", "RFC 8439 / Argon2id", "Authenticated Encryption with Associated Data",
     "Argon2id Key Derivation + XChaCha20-Poly1305 + HMAC-SHA512",
     "Protects encrypted .elp8 vaults against brute-force and tampering."),
    (2, "MDL", "Minimum Description Length", "Minimum Description Length Net-Gain Criterion",
     "Accept transform iff (compressed_bytes + header) < raw_bytes",
     "Mathematically forbids data bloat on incompressible segments."),
    (2, "LA", "Lookahead Probe (32 KiB)", "Fast 32-KiB Pre-Compression Confirmation",
     "Tests candidate pipeline on leading 32 KiB before full commit",
     "Prevents wasting CPU time on multi-step chains with zero real gain."),


    # --- Page 3: The 6 Fundamental Entropy Collectors (COL_00..COL_06) ---
    (3, "RAW_BYPASS", "COL_00_RAW_BYPASS_0D", "Collector 00: Zero-Overhead Raw Bypass",
     "Output = Input (0 bytes transform overhead)",
     "Used automatically for encrypted, already-compressed, or random data."),
    (3, "RANS16", "COL_01_TEXT_RANS_CTX (Scale 16)", "Collector 01: Range Asymmetric Numeral Systems (Scale 16)",
     "256-KiB Lempel-Ziv-Prediction (LZP) + 17-expert bit mixer (Scale 16)",
     "Fast Range Asymmetric Numeral Systems coder for text, JSON, and logs."),
    (3, "RANS64", "COL_01_TEXT_RANS_CTX (Scale 64)", "Collector 01: Range Asymmetric Numeral Systems (Scale 64)",
     "256-KiB Lempel-Ziv-Prediction (LZP) + 17-expert bit mixer (Scale 64)",
     "Deep Range Asymmetric Numeral Systems tables for balanced/max text."),
    (3, "PYRLZ", "COL_02_BINARY_PYRLZ_1D", "Collector 02: Pyramid Lempel-Ziv + 64-MiB Solid Dict",
     "Multi-scale Lempel-Ziv match engine + bit-range coder + solid window",
     "Primary binary collector for executables, DLLs, archives & mixed blobs."),
    (3, "WSONAR", "COL_03_WORD_SONAR_1D", "Collector 03: Word/XML Vault + Fast Walsh-Hadamard Sonar",
     "Self-learning 16K word/tag vocab + implicit space + FWHT digit sonar",
     "Tokenizes source code, XML/HTML tags, and numeric tables natively."),
    (3, "BWTCTX", "COL_04_BWT_CONTEXT_1D", "Collector 04: Burrows-Wheeler Transform + Move-To-Front + rANS",
     "32-KiB prefix-doubling Burrows-Wheeler sort + MTF + 2-state rANS",
     "Groups identical contexts together for deep block-level compression."),
    (3, "VORTEX", "COL_05_VORTEX_WAVE_1D", "Collector 05: Auto-Stride & Multi-Wave Cascade",
     "Stride 1..4 lane split + IEEE-754 Rotate-Left-1 + 1/4/16-wave deltas",
     "Built for multi-channel audio, sensor arrays, and FP32/BF16 tensors."),
    (3, "LDR22", "COL_06_LDR22_MAX_1D", "Collector 06: Log-Depth-Rank 22-Model Mixer + Probability Map",
     "22 context/match models + 4-stage Adaptive Probability Map (--mode max)",
     "Maximum-density neural bit-level entropy coder for competition/max."),


    # --- Page 4: Bijective C99 Operators Part 1 (OP_00..OP_11) ---
    (4, "IDENT", "OP_00_RAW_IDENT_0D", "Operator 00: Bijective Identity",
     "Phi(x) = x",
     "Leaves byte stream unchanged when direct collector coding is optimal."),
    (4, "CURV1", "OP_01_STRUCT_CURV1_S1", "Operator 01: 1st-Order Geodesic Delta (Stride 1)",
     "y[i] = (x[i] - x[i-1]) mod 256",
     "Flattens smooth 1-byte gradients, counters, and monotonic series."),
    (4, "CURV1_4", "OP_02_BINARY_CURV1_S4", "Operator 02: 1st-Order Delta (Stride 4)",
     "y[i] = (x[i] - x[i-4]) mod 256",
     "Decorrelates 32-bit integer arrays, RGBA pixels, and 4-byte records."),
    (4, "CURV1_8", "OP_03_BINARY_CURV1_S8", "Operator 03: 1st-Order Delta (Stride 8)",
     "y[i] = (x[i] - x[i-8]) mod 256",
     "Decorrelates 64-bit timestamps, pointers, and 8-byte struct rows."),
    (4, "CURV2", "OP_04_TENSOR_CURV2_S1", "Operator 04: 2nd-Order Curvature (Stride 1)",
     "y[i] = (x[i] - 2*x[i-1] + x[i-2]) mod 256",
     "Eliminates linear slopes in waveforms and smooth sensor curves."),
    (4, "CURV2_4", "OP_05_TENSOR_CURV2_S4", "Operator 05: 2nd-Order Curvature (Stride 4)",
     "y[i] = (x[i] - 2*x[i-4] + x[i-8]) mod 256",
     "Eliminates linear ramps across 32-bit tensor & geometry coordinates."),
    (4, "ZIGZAG", "OP_06_STRUCT_ZIGZAG_S1", "Operator 06: Signed Residual ZigZag Fold",
     "zz(d) = (d << 1) ^ (d >> 7) on signed int8 deltas",
     "Maps small negative/positive deltas (-1,+1,-2,+2) to tiny integers."),
    (4, "XOR4", "OP_07_BINARY_XOR_S4", "Operator 07: GF(2) Stride-4 XOR Difference",
     "y[i] = x[i] ^ x[i-4]",
     "Cancels unchanged bits across 32-bit bitfields and instruction words."),
    (4, "XOR8", "OP_08_BINARY_XOR_S8", "Operator 08: GF(2) Stride-8 XOR Difference",
     "y[i] = x[i] ^ x[i-8]",
     "Cancels unchanged bits across 64-bit frames and hash/flag tables."),
    (4, "GRAY3", "OP_09_TENSOR_GRAY_ROT3", "Operator 09: Gray-Code + 3-Bit Cyclic Rotation",
     "y = rotl8(x ^ (x >> 1), 3)",
     "Removes binary carry ripples and aligns low-order bit entropy."),
    (4, "HAAR", "OP_10_TENSOR_HAAR_INT8", "Operator 10: Integer Haar Wavelet S-Lifting",
     "d = (b - a) mod 256; s = (a + (d_signed >> 1)) mod 256",
     "Separates local averages (low-freq) from details (high-freq) losslessly."),
    (4, "E8E9", "OP_11_BINARY_E8E9_RING", "Operator 11: x86-64 CALL/JMP Relative-to-Absolute",
     "Translates E8/E9 rel32 targets to abs32 ring addresses",
     "Makes repeated function calls in .exe/.dll binaries identical."),


    # --- Page 5: Bijective C99 Operators Part 2 (OP_12..OP_22) ---
    (5, "FP32", "OP_12_TENSOR_IEEE754_FOLD", "Operator 12: Self-Inverse IEEE-754 Bit-Plane Fold",
     "Folds sign/exponent/mantissa lanes + byte-lane transpose",
     "Groups shared exponents of neural weights & scientific floats."),
    (5, "SIMPLEX2D", "OP_13_TENSOR_SIMPLEX_TRI", "Operator 13: 2D Simplex Triangle Predictor",
     "253-byte 2D planar prediction (x - left - top + top_left)",
     "Predicts 2D grids, heightmaps, matrices, and image tiles."),
    (5, "TETRA3D", "OP_14_TENSOR_TETRA_GRAD", "Operator 14: 3D Tetrahedron Volume Gradient",
     "560-byte 3D spatial gradient predictor across X/Y/Z neighbors",
     "Predicts volumetric tensors, 3D fields, and voxel grids."),
    (5, "HELIX3D", "OP_15_STRUCT_HELIX_CYL", "Operator 15: 3D Cylindrical Helix Predictor",
     "Helical pitch predictor over periodic record stride M=3..64",
     "Captures spiraling/periodic dependencies in structured tables."),
    (5, "BITPLANE", "OP_16_TENSOR_BITPLANE_Q8", "Operator 16: 8-Bitplane Orthogonal Projection",
     "Transposes 8 bytes into 8 bit-significance planes (MSB..LSB)",
     "Isolates sparse high bits from noisy low bits in quantized tensors."),
    (5, "NIBBLE", "OP_17_STRUCT_NIBBLE_Z16", "Operator 17: Z/16Z High/Low Nibble Split Delta",
     "Splits upper/lower 4-bit nibbles & applies modular delta",
     "Compresses BCD numbers, hex tables, and 4-bit packed flags."),
    (5, "AFFINE", "OP_18_TEXT_AFFINE_Z256", "Operator 18: Coprime Affine Ring Permutation",
     "y = (137 * x + 43) mod 256 (inverse: 169 * (y - 43) mod 256)",
     "Bijective ring automorphism breaking skewed byte-value clustering."),
    (5, "MTF256", "OP_19_TEXT_MTF_256", "Operator 19: Move-To-Front Recency Transform",
     "Replaces each byte by its dynamic recency rank [0..255]",
     "Converts local symbol repetition into runs of zeros and small ranks."),
    (5, "PRIME251", "OP_20_STRUCT_COPRIME_PERM", "Operator 20: Coprime-251 Stride Permutation",
     "Permutes block indices via step coprime to block length",
     "Breaks periodic phase alignment before BWT or LZP matching."),
    (5, "PHASE4", "OP_21_TENSOR_PHASE_S4", "Operator 21: 4-Byte Phase-Aligned Lane Delta",
     "De-interleaves 4 byte lanes (b0,b1,b2,b3) + lane delta",
     "Separates exponent/mantissa or RGBA channels into smooth lanes."),
    (5, "HOLOSPLIT", "OP_22_STRUCT_HOLOSPLIT_MTF", "Operator 22: 4-Lane Holospace Split + MTF",
     "4-way modular lane decomposition followed by local MTF",
     "Reveals hidden symmetry across interleaved multi-field structures."),
)

_PAGE_TITLES: dict[int, str] = {
    1: "1/5 | AI Architecture, Fixed-Point Math & Governance",
    2: "2/5 | Container, Cryptography, Bundler & Information",
    3: "3/5 | 6 Fundamental Entropy Collectors (COL_00..COL_06)",
    4: "4/5 | Bijective C99 Operators Part 1 (OP_00..OP_11)",
    5: "5/5 | Bijective C99 Operators Part 2 (OP_12..OP_22)",
}

def _read_single_key() -> str:
    if os.name == "nt":
        import msvcrt
        raw = msvcrt.getch()
        if raw in (b"\x00", b"\xe0"):
            ext = msvcrt.getch()
            return "BACK" if ext in (b"H", b"K", b"I") else "NEXT"
        if raw in (b"\x03", b"\x1b", b"q", b"Q"):
            return "QUIT"
        if raw in (b"b", b"B", b"\x08"):
            return "BACK"
        if raw in (b"/", b"f", b"F"):
            return "FIND"
        return "NEXT"
    import termios
    import tty
    fd = sys.stdin.fileno()
    old = termios.tcgetattr(fd)
    try:
        tty.setraw(fd)
        c = sys.stdin.read(1)
        if c in ("\x03", "\x1b", "q", "Q"):
            return "QUIT"
        if c in ("b", "B", "\x7f"):
            return "BACK"
        if c in ("/", "f", "F"):
            return "FIND"
        return "NEXT"
    finally:
        termios.tcsetattr(fd, termios.TCSADRAIN, old)

def _read_pager_action(page_idx: int, total_pages: int) -> str:
    """Returns 'next', 'back', 'find', or 'quit' using standard pager keys."""
    if not (sys.stdout.isatty() and sys.stdin.isatty()):
        print("", flush=True)
        return "next"
    prompt = f" -- Page {page_idx}/{total_pages} | [Next: Any | Back: B | Find: / | Quit: Q] --"
    print(prompt, end="", flush=True)
    action = "next"
    try:
        key = _read_single_key()
        action = key.lower()
    except Exception:
        pass
    print("\r" + (" " * len(prompt)) + "\r", end="", flush=True)
    return action

def _print_single_lookup(q_clean: str) -> bool:
    q_up = q_clean.upper()
    exact = [e for e in ABBREV_CATALOG if e[1].upper() == q_up]
    matches = exact if exact else [
        e for e in ABBREV_CATALOG
        if q_up in e[1].upper() or q_up in e[2].upper() or q_up in e[3].upper()
    ]
    if not matches:
        all_codes = [e[1] for e in ABBREV_CATALOG]
        close = difflib.get_close_matches(q_up, all_codes, n=3, cutoff=0.45)
        hint = f" Did you mean: {', '.join(close)}?" if close else " Run 'shark_pack.py -s' to browse all."
        print(f"[enshark] Unknown abbreviation '{q_clean}'.{hint}")
        return False

    print("=" * 78)
    print(f" enshark v2.1.0-beta | Abbreviation Lookup: '{q_clean}' ({len(matches)} match{'es' if len(matches) > 1 else ''})")
    print("=" * 78)
    for _, code, ref_sym, title, formula, desc in matches:
        print(f" {code:<12} | {title}")
        print(f" Term         : {code} ({ref_sym})")
        print(f" Function     : {desc}")
        print(f" Formula/Spec : {formula}")
        print("-" * 78)
    return True

def print_shorts_glossary(query: str = "") -> bool:
    """Prints either the full 5-page interactive glossary or a targeted lookup for 'query'."""
    q_clean = (query or "").strip()
    if not q_clean or q_clean == "__ALL__":
        total_pages = len(_PAGE_TITLES)
        p_no = 1
        while 1 <= p_no <= total_pages:
            print("=" * 78)
            print(f" enshark v2.1.0-beta | Quick Glossary ({_PAGE_TITLES[p_no]})")
            print("=" * 78)
            page_items = [e for e in ABBREV_CATALOG if e[0] == p_no]
            for idx_e, (_, code, _, title, _, desc) in enumerate(page_items):
                print(f" {code:<12} | {title}")
                print(f"              -> {desc}")
                if idx_e < len(page_items) - 1:
                    print("")
            print("=" * 78)
            act = _read_pager_action(p_no, total_pages)
            if act == "quit":
                break
            if act == "back":
                p_no = max(1, p_no - 1)
            elif act == "find":
                try:
                    term = input(" Lookup term (e.g. RANS16, GRAY3, MDL): ").strip()
                except (EOFError, KeyboardInterrupt):
                    break
                if term:
                    print("")
                    _print_single_lookup(term)
                    ret_msg = f" -- Press any key to return to Page {p_no}/{total_pages} (Q to quit) --"
                    print(ret_msg, end="", flush=True)
                    try:
                        k_ret = _read_single_key()
                    except Exception:
                        k_ret = "NEXT"
                    print("\r" + (" " * len(ret_msg)) + "\r", end="", flush=True)
                    if k_ret == "QUIT":
                        break
            else:
                if p_no >= total_pages:
                    break
                p_no += 1
        return True

    return _print_single_lookup(q_clean)








