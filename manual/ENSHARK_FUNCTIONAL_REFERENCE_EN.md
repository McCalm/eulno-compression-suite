
# Release v2.1.0-beta: enshark — Smart AI-Powered Lossless File Archiver & Compressor (`.elp8`)

##### (`CODENAME: EULNO`)

**Functional Reference & User Guide**

* **Software Version:** `enshark` Engine & CLI Suite `v2.1.0-beta` (`.elp8`)
* **Standardization:** Compliant with IETF Internet-Draft `draft-heilos-eulno-elp8-00`
* **Author & Project Lead:** Robin Heilos (McCalm)
* **Project Portals:** https://enshark.org | https://eulno.org | Hugging Face | GitHub
* **License:** GNU Affero General Public License v3.0 (`GNU AGPLv3`) / Commercial Enterprise License
* **Document Status:** English Reference Edition (December 2026 · Release `v2.1.0-beta` · `SBW2 v4`)

---

## CHAPTER 1: THE FOUNDATION – LOSSLESSNESS & THE 256-HOUR CLOCK

### 1.1 The Mental Picture: Why Computers Must Calculate on a Clock

Imagine opening a digital file on your computer—a crystal-clear vacation photo, your favorite song, an important contract document, or a modern AI model. To our eyes and ears, these are colors, melodies, and sentences. Yet for the processor inside your computer, none of that exists. To the CPU, every file in the world consists of a single, seemingly endless string of tiny building blocks: so-called bytes.

What lies behind a single byte? Picture a small control panel with eight light switches side by side—those are 8 bits. Each individual switch knows only two states: OFF (`0`) or ON (`1`). If you systematically try every possible switch combination, you arrive at exactly 256 distinct patterns (from "all eight switches OFF" to "all eight switches ON"). Therefore, every byte in a file is nothing more than a clean, ordinary whole number between `0` and `255`. Nothing more, nothing less.

![Figure 1](images/en_abb_01.png)

*Figure 1A: From File to Number – Every byte corresponds to an 8-bit switch panel with exactly 256 possible switch states (`0` to `255`).*

Here lurks a treacherous trap common to many conventional calculation methods: they leave the safe realm of whole numbers and calculate with floating-point decimals instead—for example, using the famous circle constant π (Pi ≈ 3.14159265…) or repeating fractions like 1/3 (= 0.333333…). Such numbers possess infinitely many decimal places and never terminate. Because a computer's memory is finite, it must eventually truncate and round off such infinite decimals. That is like repeatedly converting currencies, where rounding up and down suddenly makes a cent vanish into thin air. What might only appear as a tiny color tint in a photograph would mean instant total loss in a compressed archive or executable code: a single bit flipped by rounding is enough to crash a program or render your entire archive unopenable forever.

![Figure 2](images/en_abb_02.png)

*Figure 1B: Floating-Point Rounding Collapse vs. Exact Integer Domain – While decimal numbers (such as π) are truncated at memory boundaries and flip bits, **enshark**  operates exclusively with exact integers from `0` to `255`.*

This is precisely where **enshark**  enforces two ironclad fundamental laws:

- **1. No floating-point decimals, ever!**
  Across **enshark**'s entire computational engine, there is not a single floating-point number. Everything—literally every single arithmetic step during compression and decompression—is executed exclusively with exact integers. Where no rounding occurs, no rounding error can ever arise.

- **2. Calculating on a Clock Dial (The 256-Hour Clock):**
  When adding or subtracting whole numbers, a new problem quickly appears: what happens when you are at `254` and add `3`? The result would be `257`—but the number `257` no longer fits into a byte (which ends at `255`)! And what happens when you subtract `254` from the number `1`? You land at `−253`—a large negative number.

  **enshark** solves this with an elegant technique from number theory: instead of calculating on an infinite number line, **enshark** places all numbers onto the dial of a circular clock with 256 hours (from `0` to `255`).

  - **The Forward Path (Compression):** Imagine a pixel in an image has brightness value `254` and the pixel right next to it has value `1`. Instead of storing the huge jump from `254` to `1` as `"−253"`, **enshark** looks at the clock: from `254` across `255` and `0` to `1` is only `3` tiny steps forward (`+3`)! **enshark** therefore records only the small number `+3`.
  - **The Return Path (Decompression):** When the decompressor later restores the file, it reads the first pixel (`254`) and the stored step (`+3`). On the 256-hour clock, it simply advances `3` steps from `254`: `255 → 0 → 1`. And the exact value `1` is restored!

![Figure 3](images/en_abb_03.png)

*Figure 1C: The 256-Hour Clock (ℤ/256ℤ) in Action – Starting at `254`, the hand advances by exactly `3` steps past `255` and `0` to reach `1` (forward step `+3`) and finds its exact way back during decompression. Jumps across the `255/0` boundary remain completely reversible without overflow or rounding error.*

Because every path on this clock can be traversed forward and backward with absolute uniqueness, **enshark** behaves like a jigsaw puzzle: every piece of the original file is uniquely mapped to a piece inside the archive—and placed back into its exact original spot during decompression.

![Figure 4](images/en_abb_04.png)

*Figure 1D: The Exact Puzzle (Bijection) & the SHA-512 Guardian – Every byte returns to its exact origin via the inverse function (Φ⁻¹), while the SHA-512 fingerprint inside the archive header monitors 100% bit-identity.*

So you can rely on this blindly, **enshark** additionally computes an incorruptible digital fingerprint (`SHA-512`) of your original file before compressing and embeds it inside the archive's vault header. During decompression, the program automatically verifies whether the reconstructed file has the exact same fingerprint. If even a single bit differs, **enshark** immediately raises an alarm.

### 1.2 Executive Summary for Researchers (Mathematical Notation & Structural Principles)

For mathematicians, physicists, and computer scientists, **enshark**'s  elegance lies in formulating data compression not as a heuristic approximation, but as a strictly deterministic, algebraically closed system over discrete structures:

- **Bijectivity and Strict Information Conservation (Losslessness):**
  Let Σ := {0, 1, …, 255} ≅ ℤ/256ℤ be the byte alphabet and Σ* be the set of all finite byte streams (including the empty file of length |X| = 0). The codec defines a strictly bijective mapping between Σ* and the image set of all well-formed ELP8 container archives A_ELP8 := Φ(Σ*) ⊂ Σ*:

  Φ : Σ* ↔ A_ELP8

  For every valid input file X ∈ Σ*, there exists a unique, deterministic inverse mapping Φ⁻¹ without loss of total information content (analogous to a discrete conservation law):

  Φ⁻¹(Φ(X)) = X   ∀ X ∈ Σ*

- **Arithmetic Purity and Strict IEEE-754 Prohibition:**
  All transformations and predictors operate exclusively over the integers (ℤ) and within the finite commutative residue class ring modulo 256, whose canonical representative system is the byte alphabet Σ. `IEEE 754` floating-point operations are excluded without exception throughout the entire encoder and decoder pipeline. **enshark** thereby eliminates every form of rounding noise, catastrophic cancellation, or platform-dependent non-associativity. Every forward difference Δᵢ between two bytes xᵢ₋₁, xᵢ ∈ Σ is bit-identically invertible on any CPU architecture:

  Forward (Residual):         Δᵢ ≡ (xᵢ − xᵢ₋₁)  (mod 256)

  Inverse (Reconstruction):   xᵢ ≡ (xᵢ₋₁ + Δᵢ)  (mod 256)

- **Geodesic Ring Difference & Parity ZigZag Bijection:**
  On the discrete circle ℤ/256ℤ, any two bytes x₀, x₁ ∈ Σ always have two connecting paths. **enshark** selects the shortest signed ring distance (geodesic) in the symmetric interval around the zero pole (`0`), completely avoiding artificial boundary jumps across the wrap-around point (`255 ↔ 0`):

  d_signed ≡ x₁ − x₀  (mod 256)   with   d_signed ∈ [−128, +127]

  Subsequently, the parity-based bijection ζ_ring : [−128, +127] ↔ Σ losslessly maps these signed distances back into unsigned byte values:

  ζ_ring(0)  = 0

  ζ_ring(+k) = 2k       (even numbers for positive steps k ∈ {1, …, 127})

  ζ_ring(−k) = 2k − 1   (odd numbers for negative steps k ∈ {1, …, 128})

  Through this mapping, small local variations remain tightly concentrated around zero without wrap-around artifacts, generating a maximally compressible probability distribution for downstream entropy coding.

- **Cryptographic Integrity Invariant (`SHA-256` / `SHA-512`):**
  To protect mathematical bijectivity against physical memory corruption or tampering, the encoder computes the cryptographic hash H₀ of the source file X prior to transformation and anchors it in the container header:

  H₀ = Hash(X) ∈ {0, 1}²⁵⁶ ∪ {0, 1}⁵¹²

  During decoding, the decoder computes in linear time 𝒪(|X|) the hash H₁ = Hash(Φ⁻¹(C)) over the reconstructed data stream and verifies the integrity invariant via a constant-time (𝒪(1)) bit comparison:

  H₁ = H₀

  If even a single bit deviates from the original state, the output stream is immediately discarded.

---

## CHAPTER 2: THE 7-GEAR TRANSMISSION (THE MDL AUTO-ROUTER G0 TO G6)

### 2.1 The Mental Picture: An Intelligent Automatic Transmission & the 32-KiB Test Drive

Thousands of different file formats exist in the digital world. Yet viewed through the lens of mathematics, virtually all data can be traced back to four fundamental structural types—illustrated here by four everyday examples:

- **Recurring Character and Word Patterns:** A text document, a configuration file, or source code consists of repeatedly occurring letters, commands, and words.
- **Continuous Signals and Smooth Curves:** An uncompressed music file (`WAV`), a raw image (`BMP`/`RAW`), or a measurement series consists of smooth, rising and falling waves without abrupt jumps.
- **Ordered Tables and Number Matrices:** An AI model or a database consists of millions of finely graded numerical values organized in fixed columns and layers.
- **Apparent Random Noise (Maximum Entropy):** By contrast, an already compressed `ZIP` archive, an `MP4` video, or an encrypted file consists of thoroughly scrambled bytes in which no patterns remain.

![Figure 5](images/en_abb_05.png)

*Figure 2.1: Four Fundamental Structural Types of Digital Data (Real-World Disk Examples) – Why **enshark** needs a 7-gear transmission: recurring character patterns (e.g., text & code), smooth signal waveforms (e.g., WAV audio & raw images), ordered numerical matrices (e.g., AI models & databases), and high-entropy noise (e.g., ZIP, MP4 & encrypted files).*

A single tool cannot possibly be optimal for all of these different worlds at the same time. A hammer is ideal for a nail, yet completely unsuitable for a screw.

That is why **enshark** operates like a state-of-the-art 7-gear automatic transmission (Gears `G0` to `G6`). Before compressing a file, **enshark** splits it into manageable 1-MiB blocks (`1,048,576 bytes` each). For every individual block, the transmission evaluates the appropriate gears and decides strictly according to a single criterion—the so-called MDL principle (*Minimum Description Length*): whichever gear writes the fewest bytes to disk always wins.

![Figure 6](images/en_abb_06.png)

*Figure 2.2: From File to 1-MiB Block & the 7-Gear Competition – **enshark** divides every file into manageable 1-MiB chunks (`1,048,576 bytes`), sends Gears `G0` through `G6` into the race, and selects the smallest output for disk storage according to the MDL principle.*

To ensure this competition runs at lightning speed even on huge files (such as a 70 MB audio track or a 2 GB AI model), **enshark** uses two clever shortcuts:

- **1. The Noise Detector (Instant Neutral Gear):**
  Before engaging a single gear, a fast mathematical test inspects the first `16 KiB` of a block to determine whether any structure exists at all. To do this, **enshark** measures not only how mixed the byte values are, but also subtracts every byte from its immediate predecessor. Only when both the bytes themselves and their neighbor-to-neighbor distances are completely chaotic (like rolling dice) does **enshark** classify the block as genuine random noise. In that case, the transmission immediately shifts into neutral (Gear `G0`) and copies the block `1:1` with zero wasted time. This mathematically guarantees that an already compressed file is never artificially inflated.

![Figure 7](images/en_abb_07.png)

*Figure 2.3: The 16-KiB Noise Detector (Quick Sample) – **enshark** performs a dual check on the first `16,384 bytes` (`1/64` of a 1-MiB block) for value distribution (`H₀`) and neighbor differences (`H₁`): if both exhibit pure random noise like rolling dice, the transmission immediately shifts into neutral (Gear `G0`) and copies the block `1:1` without expansion.*

- **2. The 32-KiB Test Drive (Split-Probe):**
  The two ultra-fast baseline gears (Gear `G1` and Gear `G6`) run directly across the entire 1-MiB block. By contrast, the four more compute-intensive specialist gears (Gears `G2` through `G5`) first take a brief "test drive" on a 32-KiB test track. Rather than simply sampling the very beginning of the block—since many audio tracks start with several seconds of digital silence, which would skew the test—**enshark** concatenates `16 KiB` from the start of the block with `16 KiB` from the exact center of the block. Only the single specialist gear that beats both baseline gears on this test track is permitted to process the full 1-MiB block.

![Figure 8](images/en_abb_08.png)

*Figure 2.4: The 32-KiB Test Drive (Split-Probe) – **enshark** combines `16 KiB` from the start of the block and `16 KiB` from the middle of the block into a `32,768-byte` test track so digital silence at the start of a file does not distort the result. Only the specialist gear (`G2` to `G5`) that beats both baseline gears (`G1` and `G6`) here is allowed to process the full 1-MiB block.*

### 2.2 The 7 Gears in Detail: What Happens Inside – and How Does It Reverse?

- **Gear G0 – Direct Gear (Raw Bypass):**
  **enshark**'s safety anchor. Whenever no other gear can shrink the block, the block is stored unmodified.

![Figure 9](images/en_abb_09.png)

*Figure 2.6: Gear G0 – Direct Gear (Raw Bypass) – When a 1-MiB data block is already optimally packed and cannot be reduced by any other gear, **enshark** takes the direct bypass lane and stores the unmodified original data (raw bytes) `1:1` without any expansion.*

- **Gear G1 – Turbo-ZigZag (The Universal Difference Artist):**
  Gear `G1` is **enshark**'s versatile workhorse and comes into play whenever data is not purely chaotic, exhibiting smooth transitions, trends, or recurring intervals—such as in audio files, sensor readings, images, or AI tables. Instead of storing each byte as a large standalone value, Turbo-ZigZag computes the intervals (differences) between neighboring values and arranges small positive and negative deviations neatly around zero.

![Figure 10](images/en_abb_10.png)

*Figure 2.7: Gear G1 – Turbo-ZigZag (The Universal Difference Artist) Overview – Through targeted difference calculation and dynamic striding, **enshark** transforms correlated raw data into a highly compressible stream of small deviations and achieves the smallest possible block for the `.elp8` archive.*

  Three simple everyday examples illustrate exactly how this works:

  Imagine driving steadily along a highway and recording your odometer reading every 6 minutes: `10 km`, `20 km`, `30 km`, `40 km` (so you are traveling at an exact `100 km/h`). Instead of storing these steadily growing odometer readings, you simply record how far you drove since the previous measurement (constant speed, order `k = 1`): `+10`, `+10`, `+10`. Rising numbers turn into a monotonous sequence of identical numbers—a dream for any compression algorithm!

![Figure 11](images/en_abb_11.png)

*Figure 2.8: Gear G1 (Order `k = 1`) – The Odometer Principle: Instead of storing continuously growing odometer readings (`10 km`, `20 km`, `30 km`, `40 km`) at fixed time intervals, **enshark** records only the distance traveled since the previous reading (`+10`, `+10`, `+10`) and turns a rising staircase into a flat line.*

  What if you accelerate steadily, so that your distance-time curve rises smoothly on a chart (order `k = 2`)? Consider the measurement series: `10`, `12`, `16`, `22`.

  - **On the first subtraction (velocity):** We obtain `2`, `4`, `6` (still increasing).
  - **Now subtracting a second time (acceleration / curvature):** We obtain `2`, `2`! Suddenly, even the curved trajectory becomes completely flat!

![Figure 12](images/en_abb_12.png)

*Figure 2.9: Gear G1 (Order `k = 2`) – Flattening a Curve: By subtracting twice, the rising distance-time curve (`10`, `12`, `16`, `22`) is reduced via velocity (`2`, `4`, `6`) into a completely flat line (`+2`, `+2`), while the two stored initial values (anchors `10` and `2`) guarantee bit-exact reconstruction.*

  Yet how does **enshark** find its way back from these flattened numbers to the exact original curve during decompression? Simply by reversing the process and summing the stored values twice in succession using the two initial anchors (`10` and `2`):

![Figure 13](images/en_abb_13.png)

*Figure 2.10: Gear G1 (Order `k = 2`) – The Return Path (Decompression): From the two stored anchors (`10` and `2`) together with the flat differences (`+2`, `+2`), **enshark** sums twice in succession to reconstruct first the velocity (`2`, `4`, `6`) and then bit-identically the original curve (`10`, `12`, `16`, `22`).*

  In a real file, however, related numbers do not always sit directly side by side. Picture a multidimensional data block (such as a photo, a 3D model, or an AI matrix) as a Rubik's cube composed of many individual rows and stacked slices. Because a computer's memory only knows a single linear sequence, all rows and slices of the cube are unrolled into memory like one long measuring tape. So that **enshark** can still look left (stride `s = 1`), up (`s = 32`), or an entire 3D layer backward (`s = 512` or `1024`), Gear `G1` tests multiple stride distances `s`.

![Figure 14](images/en_abb_14.png)

*Figure 2.11: The Strided Memory Principle – Left: A spatial 3D data cube with neighbors along width (`s = 1`), height (`s = 32`), and depth (`s = 512`). Right: Inside linear computer memory, all bytes lie sequentially like a measuring tape, enabling **enshark** to look three-dimensionally through the file via targeted strides (`s`).*

  So the decompressor never has to guess which stride `s` and how many difference orders `k` were used during compression, **enshark** places a tiny blueprint at the very beginning of the compressed block: a 3-byte profile header (`2 bytes` for stride `s`, `1 byte` for order `k`) followed by the very first `s · k` initial values stored unchanged as anchors. Only after those come the flattened differences. Upon opening the block, the decoder immediately holds every starting anchor and the exact reconstruction blueprint in its hands.

![Figure 15](images/en_abb_15.png)

*Figure 2.12: Gear G1 – The 3-Byte Header & Anchor Values (Block Layout) – Top: Every compressed G1 block begins with a 3-byte profile header (stride `s` and order `k`) plus the unmodified `s · k` initial anchors, followed by the flattened differences. Bottom: How the decompressor reads this blueprint step by step to reconstruct the block bit-identically.*

  And so that no value ever drops below zero or exceeds the byte limit of `255` during subtraction and re-summation, all arithmetic steps of Gear `G1` operate closed inside our 256-hour clock (`ℤ/256ℤ`). Regardless of how many difference orders **enshark** applies during compression, the decoder simply advances the hand around the exact same dial by the exact same steps during decompression, restoring every single byte bit-identically.

![Figure 16](images/en_abb_16.png)

*Figure 2.13: Gear G1 on the 256-Hour Clock (`ℤ/256ℤ`) – Left (Compression): All difference steps (`k = 1` and `k = 2`) execute closed on the dial from `0` to `255`, preventing negative numbers or overflows. Right (Decompression): During reconstruction, the hand advances using the stored anchors by the exact same steps, restoring every original byte value bit-identically.*

- **Gear G2 – Hex-Nibble Transposition (The 64-Column Trick):**
  Every byte (8 light switches) can be cleanly split into two half-bytes of 4 light switches each—so-called nibbles (values from `0` to `15`). **enshark** arranges these half-bytes into a table with 64 columns and then reads them column-by-column from top to bottom rather than row-by-row. Why? Because in binary files or AI tables, the exact same sign or exponent bits frequently appear at the exact same column offset. Reading down columns suddenly aligns hundreds of identical values consecutively! During decompression, the table is simply transposed back.

![Figure 17](images/en_abb_17.png)

*Figure 2.14: Gear G2 – Hex-Nibble Transposition (The 64-Column Trick) – **enshark** splits every byte into its coarse high nibble and fine low nibble and aligns them vertically across 64 columns, grouping identical half-bytes into long, highly compressible runs.*

  Yet how does **enshark** remember inside the compressed file which half-bytes belong together without wasting extra storage space? Quite simply: because two 4-bit half-bytes combine back into one full 8-bit byte, **enshark** packs two transposed high nibbles together into a new byte—followed immediately by two transposed low nibbles. The total byte count prior to entropy coding therefore remains identical (first half: all high nibbles; second half: all low nibbles). Inside the tiny block header of the `.elp8` archive, **enshark** records only the tag "Gear G2" and the original block length `N`. During decompression, the decoder splits the stream cleanly down the middle, reverses the 64-column transposition, and reassembles every high and low nibble bit-identically into its original byte.

![Figure 18](images/en_abb_18.png)

*Figure 2.15: Gear G2 – Packing & Reassembly (The Return Path) – Top: Inside the archive, pairs of transposed high nibbles (first half `N/2`) and pairs of low nibbles (second half `N/2`) are packed into full bytes with zero overhead and tagged via the block header `(G2 | Length N)`. Bottom: During decompression, the decoder splits the stream at the midpoint, reverses the 64-column transposition, and recombines every high and low nibble bit-identically into its original byte.*

- **Gear G3 – The 3D Tetrahedron Space (Sparse-rANS – The Spatial Block Sorter):**
  Many modern files—from 3D models and medical tomographic scans to the internal numerical spaces of artificial intelligences (the so-called *Latent Space*)—are not structured one-dimensionally like a long sentence, but possess a genuine spatial structure along multiple axes (width `X`, height `Y`, and depth `Z`). If an archiver simply read such data rigidly row by row, spatially adjacent values would be torn apart. Gear `G3` therefore treats the data block as a three-dimensional structure and reorders related neighbors in space before actual compression begins.

![Figure 19](images/en_abb_19.png)

*Figure 2.16: Gear G3 – Tetra3D (The Spatial Block Sorter) Overview – **enshark** maps the data block into a three-dimensional coordinate space (`X, Y, Z`), groups spatially adjacent values via tetrahedron clusters, and produces a highly ordered, 100% losslessly reversible data stream.*

  - **1. The 3D Data Space & the Bridge to AI Latent Space (`X, Y, Z`):**
    Picture a cube made of many tiny building blocks (voxels)—just like a 3D-printed model or the stacked slices of a CT scan. Modern AI models likewise store their knowledge in precisely such multidimensional numerical spaces (tensors and latent spaces), where related features such as "color," "shape," or "meaning" lie spatially close together. Because a computer's memory only knows a single flat chain of bytes, Gear `G3` virtually folds this one-dimensional stream back into a three-dimensional coordinate grid of width (`X`), height (`Y`), and depth (`Z`) in its first step. This immediately reveals which values are true direct neighbors in space.

![Figure 20](images/en_abb_20.png)

*Figure 2.17: From Single Voxel to 4-Point Pyramid (Tetrahedron) – A voxel is the three-dimensional counterpart to a picture element (pixel). By connecting a voxel with its three direct neighbors along width (`X`), height (`Y`), and depth (`Z`), **enshark** forms a compact 4-point pyramid (tetrahedron) that captures all three spatial directions simultaneously.*

  Yet why does **enshark** choose a pyramid with exactly four corner points—rather than a small cube with eight points? Behind this lies a simple yet decisive law of geometry:

  - **For a one-dimensional line, 2 points suffice.**
  - **For a flat two-dimensional plane, 3 points suffice (a triangle).**
  - **For a true three-dimensional space, at least 4 non-coplanar points are required—precisely our 4-point pyramid (the tetrahedron).**

  A small cube with 8 corner points would be twice as large and would already blur fine edges or transitions inside a 3D model or AI space. By contrast, the 4-point pyramid is mathematics' smallest possible 3D tool: with minimal footprint, it reaches simultaneously across width, height, and depth, keeping related neighbors as tight and sharp as possible.

![Figure 21](images/en_abb_21.png)

*Figure 2.18: Gear G3 – From 3D Block to Ordered Sequence – **enshark** decomposes the entire three-dimensional data cube into 4-point pyramids (tetrahedra), groups spatially related neighbors along `X`, `Y`, and `Z` together, and lines them up into a smooth, highly compressible byte sequence.*

  Because every 4-point pyramid is formed according to a strictly deterministic coordinate rule (`X, Y, Z`), **enshark** never needs to store individual position tables: during decompression, the decoder restores the ordered byte sequence back to its exact original voxel coordinates inside the 3D cube using the spatial dimensions recorded in the block header.

![Figure 22](images/en_abb_22.png)

*Figure 2.19: Gear G3 – The Return Path (Unpacking into the 3D Cube) – Using the standard grid dimensions `(G3 | X, Y, Z)` stored in the block header, the decoder routes the sorted byte sequence via the inverse Tetra3D rule back to its exact original voxel positions inside the 3D data cube—100% losslessly and without position tables.*

  Yet what exactly does this "strictly deterministic coordinate rule" look like? Picture the 3D data cube as a large building complex made of many small `2×2×2` room cubes. For each of these small rooms, the **enshark** blueprint defines a fixed, immutable index template: first, the four corners of the first pyramid are gathered according to a fixed coordinate scheme (for example, corner `(0,0,0)`, corner `(1,1,0)`, corner `(1,0,1)`, and corner `(0,1,1)`), followed immediately by the four opposite corners of the second pyramid. Because both encoder and decoder carry the exact same index template hard-coded in their program logic, **enshark** never needs to store a single position table.

![Figure 23](images/en_abb_23.png)

*Figure 2.20: Gear G3 – The Fixed Coordinate Template Inside the `2×2×2` Cube – Every small `2×2×2` building block (8 voxels) is decomposed according to an immutable blueprint rule into two complementary 4-point pyramids (Pyramid A: `(0,0,0)`, `(1,1,0)`, `(1,0,1)`, `(0,1,1)` and Pyramid B: the 4 opposite corners). Because encoder and decoder share the identical template in code, not a single position table is required.*

  Because **enshark** evaluates fixed, efficient standard grid dimensions (geometry candidates `X, Y, Z`) on multidimensional blocks and forms every 4-point pyramid according to a strictly deterministic coordinate rule, not a single position table needs to be stored—any remaining boundary or trailing bytes that do not fill a complete tetrahedron are simply carried along unchanged at the end of the block. During decompression, the decoder places the ordered byte sequence back into its exact original voxel locations inside the 3D cube using the spatial dimensions `(G3 | X, Y, Z)` stored in the block header.

  Yet why does clever reordering alone ultimately save disk space? Quite simply: Gear `G3` does not alter the numbers themselves yet, but acts like a skilled librarian creating perfect order on the shelves. When the four corners of a pyramid lie directly adjacent inside a real 3D object or AI model, they almost always share very similar or even identical values (such as similar color, brightness, or weight values). By placing these four neighbors directly back-to-back in the data stream, **enshark** creates long, calm runs of nearly identical numbers. Precisely such calm runs can be condensed in the immediately following final compression stage to a tiny fraction of their original size—whereas the prior jumble would barely have shrunk at all.

![Figure 24](images/en_abb_24.png)

*Figure 2.21: Gear G3 – Why Reordering Saves Space (The Librarian Trick) – Left: In unsorted memory, the eight values jump wildly up and down (`18, 205, 19, 204, 20, 205, 18, 203`) and compress poorly. Right: Through Tetra3D ordering, the four spatially adjacent corners of each pyramid sit directly side by side (Pyramid 1: `18, 19, 20, 18` and Pyramid 2: `205, 204, 205, 203`)—these calm runs of four can then be condensed to a fraction of their size.*

- **Gear G4 – Bit-Plane X-Ray Vision (Pascal's Triangle):**
  Some data blocks—such as scientific measurement series, sensor logs, or finely graded AI weights—appear at first glance like a colorful sequence of varying numbers. Yet when examined layer by layer as if under an X-ray machine, a surprising stillness often emerges inside the individual bits. Gear `G4` exploits precisely this property: **enshark** separates the eight light switches of each byte into eight independent transparent sheets and losslessly transforms sparse bit rows into tiny combinatorial rank numbers using the famous Pascal's Triangle.

  - **1. X-Ray Vision: Why 8 Transparent Sheets Suddenly Bring Stillness to Numbers:**
    Recall our mental image from Chapter 1: every byte consists of 8 light switches (bits) from left (Bit 7, the large 128-switch) to right (Bit 0, the small 1-switch). When numbers in a file vary only slightly—for example, `12`, `14`, `13`, `15`—the overall numeric display changes constantly. Yet when inspecting individual switch positions separately, something remarkable happens: the upper switches remain completely OFF (`0`) across hundreds of bytes. **enshark** therefore places all first switches onto Sheet 7, all second switches onto Sheet 6, and so forth down to Sheet 0. Additionally, on each sheet, **enshark** compares every new row against the preceding row (via `XOR` difference), turning even a sheet full of ones into a calm surface of almost pure zeros.

![Figure 25](images/en_abb_25.png)

*Figure 2.22: Gear G4 (Stage 1) – X-Ray Vision Across 8 Bit-Planes – While the total value of the sequence `12, 14, 13, 15` changes continuously, the upper switches (Sheet 7 through Sheet 4) remain completely at `0`. By separating bytes into eight transparent bit sheets, **enshark** isolates the calm upper layers from the active lower bits.*

![Figure 26](images/en_abb_26.png)

*Figure 2.23: Gear G4 – Bit-Planes & Pascal's Triangle (X-Ray Vision) Overview – Like X-ray films, **enshark** splits every byte into eight individual bit-planes (Bit 7 down to Bit 0) and losslessly converts sparse 64-bit rows into a tiny combinatorial rank index using Pascal's Triangle (e.g., `11 bits` instead of `64 bits`).*

  - **2. Pascal's Triangle: A Centuries-Old Number Triangle as a Compression Marvel:**
    Before seeing how **enshark** shrinks these calm bit sheets, it is worth taking a look at one of the most fascinating tools in all of mathematics: Pascal's Triangle, named after the 17th-century French mathematician Blaise Pascal, whose patterns had already been discovered centuries earlier in India, Persia, and China.

    The construction rule behind this famous name is remarkably accessible—requiring neither advanced mathematics nor a calculator, only simple addition: start at the very top apex with a `1`, and always place a `1` along both the left and right outer edges. Every interior number is formed simply by adding the two numbers diagonally above it:

    - **Apex:** `1`
    - **Row 1:** `1   1`
    - **Row 2:** `1   2   1`   (since `1 + 1 = 2`)
    - **Row 3:** `1   3   3   1`   (since `1 + 2 = 3` and `2 + 1 = 3`)
    - **Row 4:** `1   4   6   4   1`   (since `1 + 3 = 4`, `3 + 3 = 6`, and `3 + 1 = 4`)

![Figure 27](images/en_abb_27.png)

*Figure 2.24: Pascal's Triangle – Zero-Based Indexing – Left: Mathematicians count the apex as Row 0, making Row 4 the fifth line from the top (`1 – 4 – 6 – 4 – 1`). Right: Within each row, counting also starts on the left at position 0 (0 of 4 switches), so position 2 in the center yields the number `6` (exactly 6 ways to turn on 2 of 4 switches).*

    Yet why is this seemingly modest number triangle so valuable to computer science? Without a single complex multiplication, it immediately tells us how many ways exist to turn on a given number of switches out of a row. The only trick lies in how we count: mathematicians always start counting at zero both from the top (at the apex) and from the left.

    Using this zero-based counting in Row 4 (the fifth line from the top: `1 – 4 – 6 – 4 – 1`), look at the number `6` right in the middle:

    - **Far left (Position 0):** `1` way to turn on `0` of `4` switches (all OFF).
    - **Second number (Position 1):** `4` ways to turn on exactly `1` of `4` switches.
    - **In the center (Position 2):** Exactly `6` distinct ways to turn on `2` of `4` switches!

    And **enshark** uses precisely this property to compute a tiny rank index from a long 64-bit row.

    Let us look at this exact number `6` from Row 4 in practice: imagine a small row of 4 light switches of which exactly 2 are turned on (`1 = ON`, `0 = OFF`). Pascal's Triangle not only reveals immediately that exactly `6` distinct patterns exist—it also allows **enshark** to number each pattern uniquely from Rank 1 to Rank 6:

![Figure 28](images/en_abb_28.png)

*Figure 2.25: Combinatorics – All 6 Possibilities ("2 out of 4") at a Glance – The number `6` in Row 4 of Pascal's Triangle shows that there are exactly six distinct combinations for turning on 2 of 4 switches. Instead of storing all four switches individually, **enshark** simply records their unique rank index (Rank 1 through Rank 6).*

  - **3. The Large Scale: How 64 Bits Become 11 Bits – and Back Again Bit-Identically:**
    **enshark** now applies this exact principle to the calm bit sheets from Stage 1—only on a larger scale: instead of 4 switches, Gear `G4` inspects `64 bits` of a sheet at a time. If **enshark** counts, for instance, only `k = 2` active ones in such a 64-bit row, Row 64 of Pascal's Triangle immediately reveals that exactly `2,016` possible switch configurations exist.

    - **During Compression (Packing):** Instead of storing all `64 bits` individually, **enshark** records only the count of ones (`k = 2`, requiring `7 bits`) and the unique combinatorial rank index of this pattern. Because all `2,016` possible ranks can be indexed using just `11 bits` (`2¹¹ = 2,048`), the rank index of an entire 64-bit row shrinks to a compact `11 bits` (`18 bits` total instead of `64 bits`—a saving of over `71 percent`, completely without estimation).
    - **During Decompression (Unpacking):** The decompressor reads the count `k` and the stored rank index and simply traces the corresponding combinatorial path back through Pascal's Triangle. In doing so, it restores every single `1` and every single `0` bit-identically back to its original position in the 64-bit row before merging the eight bit sheets back into the exact original bytes.

![Figure 29](images/en_abb_29.png)

*Figure 2.26: Gear G4 – The Return Path (Unpacking from the Rank Index) – Left: The decompressor reads the count of ones (`k = 2`) and the compact 11-bit rank index. Center: Using Pascal's Triangle, it looks up the exact positions of the ones and restores the complete 64-bit row bit-identically. Right: Finally, the eight reconstructed bit sheets are merged back into the original bytes (`12, 14, 13, 15`).*

    You might now wonder: how huge must this Pascal's Triangle inside the computer actually be to cover every possibility of a 64-bit row? The answer is surprisingly modest: the triangle consists of exactly `65` rows (Row 0 through Row 64) containing `2,145` individual numbers in total—and occupies a tiny `17 kilobytes` in memory, less space than a single small icon. Yet immense computational power resides within it: while ones always sit at the outer edges (representing "all switches OFF" or "all switches ON"), the central entry of Row 64 ("32 out of 64") reveals that over `1.83 quintillion` distinct ways exist to turn on exactly half of the 64 switches—and **enshark** locates any arbitrary combination among them in a few nanoseconds.

![Figure 30](images/en_abb_30.png)

*Figure 2.27: The 64-Bit Pascal's Triangle – Tiny in Memory, Immense in Power – Left: The complete triangle up to Row 64 (`65` rows with `2,145` numbers) occupies just `17 kilobytes` in RAM—less space than a small icon. Right: Yet the central position alone ("32 of 64 switches ON") encompasses exactly `1,832,624,140,942,590,534` (over `1.83 quintillion`) possible combinations, which **enshark** looks up in a few nanoseconds.*

- **Gear G5 – Short-Term Memory (MTF + 3D Tetrahedron):**
  Many files—such as texts, source code, database tables, or structured logs—do not consist of smooth numerical waves, but of a limited vocabulary of characters and byte values that reappear repeatedly at short intervals. For precisely such cases, **enshark** features built-in short-term memory: Gear `G5` combines the Move-To-Front (`MTF`) transform with our already familiar 3D Tetrahedron engine. Frequently used values shoot straight to the top at position 0 like books on a desk stack, turning a restless data stream into a long sequence of zeros that is then spatially compressed.

![Figure 31](images/en_abb_31.png)

*Figure 2.28: Gear G5 – Short-Term Memory (MTF + 3D Tetrahedron) Overview – **enshark** moves frequently occurring byte values to the top at position 0 like a stack of books via the Move-To-Front principle (1), thereby converting the data into a calm stream of zeros (2), and subsequently compresses it via the 3D Tetrahedron engine (3) 100% losslessly.*

  - **1. The Stack of Books in Action: How Colorful Characters Become Zeros:**
    Picture a neat stack of books on your desk. Inside the actual **enshark** engine, all `256` possible byte values (from `0` to `255`) sit neatly ordered on this stack—for illustration, a small stack of four books suffices here (`A` at position 0, `B` at position 1, `C` at position 2, and `D` at position 3).

    When **enshark** reads the character sequence `"B, B, B, A"`, the following happens:

    - **First "B":** **enshark** checks where book `B` sits (at position 1), writes down the number `1`, and places book `B` right on top at position 0 (pushing book `A` down to position 1).
    - **Second and third "B":** Because book `B` now sits right at the top at position 0, **enshark** simply writes down `0` twice in a row!
    - **Following "A":** Book `A` is waiting directly underneath at position 1—so **enshark** writes down `1` and moves book `A` back to the very top.

    Thus, the letter sequence `"B, B, B, A"` becomes the compact numerical sequence `"1, 0, 0, 1"`. The more frequently specific values or patterns alternate or repeat in a file, the longer the runs of zeros and ones grow—ideal fuel for subsequent compression.

![Figure 32](images/en_abb_32.png)

*Figure 2.29: Gear G5 (Stage 1) – The Stack of Books in Action (Move-To-Front) – Starting from the ordered initial stack (`A, B, C, D` at positions 0 through 3), **enshark** records the current position index of each symbol read and immediately moves it to the top at position 0. Thus, `"B, B, B, A"` becomes the calm sequence `"1, 0, 0, 1"`.*

  - **2. The Double Team (MTF + 3D Tetrahedron): Why enshark Sorts Twice in Succession:**
    After the stack-of-books trick (`MTF`), the data already consists solely of very small rank indices—like our sequence `"1, 0, 0, 1"` from the example above. Yet whenever entire records, table rows, or code structures repeat regularly, that exact pattern recurs alternately (such as `"1, 0, 0, 1"` in the first row and again `"1, 0, 0, 1"` in the second row—`8` numbers in total). Precisely here, Gear `G5` engages its second engine and sends the MTF rank indices directly through the already familiar 3D Tetrahedron sorter: just like the `2×2×2` cube in Gear `G3`, two 4-point pyramids interlock here. The first pyramid collects the four zeros at its four corners, while the second pyramid gathers the four ones—producing two long, calm runs (`"0, 0, 0, 0 | 1, 1, 1, 1"`). Only this interplay extracts maximum compression from structured files.

![Figure 33](images/en_abb_33.png)

*Figure 2.30: Gear G5 (Stage 2) – The Double Team (MTF + 3D Tetrahedron) – Left: The MTF output yields our compact rank-index sequence from Stage 1 across two recurring rows (`8` numbers total: `1, 0, 0, 1` and `1, 0, 0, 1`). Center & Right: Two 4-point pyramids (Tetrahedron A for the four zeros, Tetrahedron B for the four ones) gather all `8` values spatially and align them into solid chains of identical numbers (`0, 0, 0, 0 | 1, 1, 1, 1`).*

  - **3. The Return Path (Decompression): Back to the Original in Two Clear Steps:**
    To reconstruct the exact original file from the compressed blocks, Gear `G5` simply runs backward in reverse order when opening the archive—requiring zero stored position tables.

    In the first decompression step, the decoder holds the two sorted groups of four: `"0, 0, 0, 0"` (for Tetrahedron A) and `"1, 1, 1, 1"` (for Tetrahedron B). Yet how does it know the original order in which these eight numbers stood? Here the exact same fixed 3D coordinate template inside the `2×2×2` spatial cube applies as in Gear `G3` (our two rows of four are merely the flat unrolled memory view of this cube): during compression, Tetrahedron A collected the four zero positions in space and Tetrahedron B collected the four one positions. Because the decoder carries the exact same template hard-coded in its blueprint, it simply distributes the four zeros from Tetrahedron A and the four ones from Tetrahedron B back into their original spatial slots. Immediately, the exact MTF rank sequences `"1, 0, 0, 1"` and `"1, 0, 0, 1"` stand ready again—without storing a single extra bit.

![Figure 34](images/en_abb_34.png)

*Figure 2.31: Gear G5 (Stage 3a) – Reversing the 3D Tetrahedron – Using the hard-coded 3D coordinate template inside the `2×2×2` cube, the decoder returns the four zeros of Tetrahedron A and the four ones of Tetrahedron B to their original spatial positions, reconstructing the exact MTF rank sequences (`1, 0, 0, 1` and `1, 0, 0, 1`) bit-identically.*

  - **4. The Stack of Books in Reverse (MTF Inversion to the Exact Original):**
    Once the decoder has recovered the rank sequence `"1, 0, 0, 1"`, it sets up the exact same ordered starting stack on its desk as the encoder did at the beginning (in live operation all `256` bytes from `0` to `255`; in our example, `A` at position 0, `B` at position 1, `C` at position 2, and `D` at position 3). It then processes the numbers sequentially:

    - **Reads `1`:** It reaches into position 1 of the stack, finds book `B`, outputs `"B"` as the first original character, and moves book `B` straight to the top at position 0.
    - **Reads `0` and `0`:** Twice in a row, it reaches right to the top at position 0, outputs `"B"` twice—and book `B` remains on top.
    - **Reads `1`:** It reaches again into position 1, where book `A` is now waiting, outputs `"A"`, and moves book `A` to the top (returning the stack to its exact starting order `A, B, C, D`).

    Thus, `"1, 0, 0, 1"` turns bit-identically back into the original character sequence `"B, B, B, A"` (and across both rows back into `"B, B, B, A, B, B, B, A"`). Because encoder and decoder use the identical standard initial stack and move every accessed item identically to the top, **enshark** requires not a single additional byte of storage for this short-term memory.

![Figure 35](images/en_abb_35.png)

*Figure 2.32: Gear G5 (Stage 3b) – The Stack of Books in Reverse (MTF Inversion) – Starting from the identical standard initial stack (`A, B, C, D` at positions 0 through 3), the decoder reads the rank indices (`1, 0, 0, 1`) sequentially, outputs the located symbol, and moves it to the top. This reconstructs the exact original sequence `"B, B, B, A"` 100% losslessly without any auxiliary table.*

- **Gear G6 – The Wheel-8 Spiral (The Cadence Sorter for Recurring 8-Byte Rhythms):**
  Many modern files—such as 64-bit measurements, scientific floating-point numbers, multi-channel audio tracks, or structured software packages—beat to a strict 8-byte cadence. If an archiver simply read this stream rigidly from left to right, completely different byte roles (such as sign, coarse magnitude, and fine fractional digits) would sit jumbled right next to one another. Gear `G6` therefore winds the data stream onto a spiral wheel with exactly eight spokes (Spoke 0 through Spoke 7): every byte lands on the exact spoke matching its cadence position, aligning all values of the same role into smooth, calm tracks before final compression shrinks them to a fraction of their original size.

![Figure 36](images/en_abb_36.png)

*Figure 2.33: Gear G6 – The Wheel-8 Spiral Overview – **enshark** routes recurring 8-byte cadences (1) onto a virtual spiral wheel with eight spokes (2), grouping matching cadence positions (Spoke 0 through Spoke 7) into smooth, uniform tracks that are then compressed 100% losslessly (3).*

  - **1. The 8-Byte Heartbeat: Why 64-Bit Values Look Like a Zigzag in Linear Memory:**
    Modern computers, AI systems, and scientific instruments calculate almost continuously with so-called 64-bit numbers. Because one byte consists of 8 bits, each individual number occupies exactly `8 consecutive bytes` in memory (Position 0 through Position 7). Each of those eight bytes serves a completely different purpose: right at the front sit the sign and coarse exponent (the "head" of the number), followed by the middle digits in the center, and the fine fractional details at the very back.

    Consider a concrete example of three slightly rising sensor readings (such as three consecutive temperature measurements):

    - **Reading 1:**   `0 | 64 | 0 | 0 | 0 | 12 | 85 | 140`
    - **Reading 2:**   `0 | 64 | 0 | 0 | 0 | 12 | 86 | 142`
    - **Reading 3:**   `0 | 64 | 0 | 0 | 0 | 12 | 87 | 145`

    Looking at these three readings stacked vertically, tremendous stillness is immediately apparent: the front portion (`0, 64, 0, 0, 0, 12`) remains completely identical across all three readings, while only the trailing bytes advance gently (`85 → 86 → 87` and `140 → 142 → 145`). Yet in computer memory, these numbers are not stacked vertically, but laid out as one long, flat row: `"0, 64, 0, 0, 0, 12, 85, 140, 0, 64, 0, 0, 0, 12, 86, 142 …"`. Related bytes thus always sit exactly 8 steps apart, while completely different byte roles jump up and down in between like a jagged zigzag wave.

![Figure 37](images/en_abb_37.png)

*Figure 2.34: Gear G6 (Stage 1a) – Anatomy of a 64-Bit Number Across 8 Bytes – Every 64-bit number occupies exactly `8 bytes` in memory (Byte 0 through Byte 7), with each cadence slot performing a fixed role: from the coarse head and magnitude at the front through the midsection to the fine fractional details at the rear.*

![Figure 38](images/en_abb_38.png)

*Figure 2.35: Gear G6 (Stage 1b) – Three 64-Bit Cadences in Linear Memory – While the leading bytes (`0, 64, 0, 0, 0, 12`) remain identical across all three measurements and only the trailing positions shift slightly (`85 → 86 → 87` and `140 → 142 → 145`), related byte roles sit exactly 8 steps apart in linear memory.*

    Precisely this strict 8-byte cadence—occurring millions of times in scientific measurement logs, AI models, or industrial sensor and control telemetry (following the `IEEE 754` layout)—is ideal territory for **enshark**: instead of stumbling over constant 8-byte jumps, Gear `G6` exploits this rhythm directly and winds the entire stream onto its eight-spoke spiral wheel.

  - **2. The 8-Spoke Spiral Wheel in Action: Turning a Zigzag into Eight Smooth Tracks:**
    To tame this 8-byte heartbeat, **enshark** winds the data stream in Stage 2 onto a virtual spiral wheel with exactly eight spokes (Spoke 0 through Spoke 7). The rule behind it is remarkably simple: as each byte is read, it lands on the exact spoke matching its cadence offset within the 64-bit number.

    Let us trace this directly on our three readings (`M1`, `M2`, and `M3`):

    - **All first bytes (Position 0) land on Spoke 0:**   `0, 0, 0`   (completely constant!)
    - **All second bytes (Position 1) land on Spoke 1:**  `64, 64, 64` (completely constant!)
    - **The middle bytes (Positions 2 to 4) on Spokes 2–4:** `0, 0, 0`   (completely constant!)
    - **All sixth bytes (Position 5) land on Spoke 5:** `12, 12, 12` (completely constant!)
    - **All seventh bytes (Position 6) land on Spoke 6:**  `85, 86, 87` (gentle `+1` ramp)
    - **All eighth bytes (Position 7) land on Spoke 7:**   `140, 142, 145` (tiny steps `+2`, `+3`)

    Instead of a wildly jumping zigzag series, all eight byte roles now lie neatly aligned in dedicated tracks. Six of the eight spokes contain nothing but identical number sequences, and even on Spokes 6 and 7 the values follow a calm, nearly straight line—prime material for subsequent refinement and final compression.

![Figure 36](images/en_abb_36.png)

*Figure 2.36: Gear G6 (Stage 2) – The 8-Spoke Spiral Wheel in Action – Left: The three consecutive 64-bit readings `M1`, `M2`, and `M3`, each with eight byte positions (`0` to `7`). Right: By winding them onto the eight spokes of the spiral wheel, **enshark** cleanly separates the distinct byte roles, producing eight calm, uniform individual tracks (Spoke 0 through Spoke 7).*

  - **3. The Return Path (Decompression): Unwinding Like a Zipper Back to the Exact Original:**
    In Gear `G6` as well, **enshark**'s supreme law holds: not a single position table needs to be stored. When the decompressor opens the archive, it reads only the tag "Gear G6" and the total byte count of the block from the compact block header. Dividing this total length by `8` immediately yields the exact length of every single spoke track (any trailing remainder bytes at the end of the block that do not fill a full 8-byte cadence are simply appended unchanged).

    The decoder then unwinds the spiral wheel in reverse like a zipper: it takes the first byte from each spoke (Spoke 0 through Spoke 7) to reassemble the complete first 64-bit reading (`M1: 0, 64, 0, 0, 0, 12, 85, 140`). Next come the second bytes of all eight spokes for `M2`, the third bytes for `M3`, and so forth—until every single measurement sits bit-identically back in its original memory location.

![Figure 39](images/en_abb_39.png)

*Figure 2.37: Gear G6 (Stage 3) – The Return Path (Unwinding the Spiral Wheel) – Using the block length recorded in the block header, the decoder knows the exact length of every spoke track and interleaves values from Spoke 0 through Spoke 7 like a zipper back into their original 8-byte cadences (`M1, M2, M3`)—100% losslessly and without auxiliary tables.*


  > **Real-World Check: What Happens with "Outlier Bytes" or Cadence Shifts (Spike Entropy)?**
  > In real-world files, an 8-byte cadence rarely runs across millions of bytes without interruption—a sensor may spike briefly, or an extra control byte may slip in. A common concern is that such local entropy spikes could cause the compressed stream to bloat. **enshark** neutralizes this risk across three layers:
  > 1. **100% Losslessness Remains Unbreakable:** Because the spiral wheel performs a strictly bijective permutation, any outlier byte simply rides on its assigned spoke and returns bit-identically to its exact origin during zipper unwinding.
  > 2. **Local Containment of Single Outliers:** When an individual byte deviates from the pattern, it creates a localized entropy spike on that single spoke only. The downstream `rANS-256` entropy coder allocates a few extra bits (`~8–10 bits` instead of `1–2 bits`) to that single outlier while all other spokes and subsequent beats continue smoothly unaffected.
  > 3. **Phase-Free Protection Against Permanent Cadence Shifts:** If an inserted byte shifts the entire 8-byte rhythm by one offset, the `SBW2 v4` AI immediately detects the drop in stride correlation via its 36 sensors and switches on the next chunk to a cadence-independent operator—backed by the **phase-free Gear-Hash deduplicator**, which matches recurring structures regardless of byte alignment. And if a region turns completely chaotic, the **MDL veto (`COL_00_RAW_BYPASS`)** engages immediately to prevent any data expansion.


### 2.3 System Overview: How All Seven Gears (G0 to G6) Work Together – and How the elp8 Archive Is Formed

Now that we have met each specialist tool individually, stepping back reveals how **enshark** orchestrates them in fractions of a second. Rather than forcing a file rigidly through a single algorithm, **enshark** divides the input data into manageable 1-MiB data blocks and routes each block through a seven-stage gearbox (Gear `G0` through Gear `G6`):

- **Gear G0 (Raw Bypass / 1:1 Direct Pass):** If **enshark** already detects during the initial 16-KiB noise check ("Entropy Noise Check") that a block consists of completely random or pre-encrypted data, the transmission immediately shifts into neutral and stores the block unmodified `1:1`—without wasting CPU cycles or inflating the file.
- **Gear G1 (Turbo-ZigZag) & Gear G6 (Wheel-8 Spiral):** These two fast full-block gears ("Fast Full-Block Gears") process the entire 1-MiB block directly end-to-end—Gear `G1` smooths gentle signed numerical waves, while Gear `G6` sorts recurring 8-byte cadences (such as 64-bit numbers) onto eight calm spoke tracks.
- **Gear G2 (Hex-Nibble), Gear G3 (3D Tetrahedron), Gear G4 (Bit-Planes & Pascal's Triangle) & Gear G5 (MTF + 3D Tetrahedron):** For more complex structures, **enshark** runs a lightning-fast 32-KiB sample test ("32 KiB Split-Probe" combining `16 KiB` from the start and `16 KiB` from the middle) to determine which of the four specialist gears delivers the best pre-ordering—allowing only the winner of this preliminary round to compete across the full block.

At the end stands the incorruptible MDL referee ("MDL Selector – Smallest Size Wins," named after the mathematical principle of *Minimum Description Length*): it compares the actual byte sizes achieved by the candidates and admits exclusively the smallest lossless block.

#### The `.elp8` Archive: An Open Standard with a Built-In Security Anchor

All winning blocks are ultimately assembled into a single, compact container file: the `.elp8` archive (short for "EULNO Layered Protocol 8," identified by the `.elp8` file extension). To ensure maximum transparency and long-term future readiness, the binary `.elp8` container format has been officially submitted as a technical specification draft (Internet-Draft) under the identifier `draft-heilos-eulno-elp8-00`—including application for its dedicated internet media type `application/elp8` with the Internet Assigned Numbers Authority (IANA).

What sets `.elp8` apart from conventional archive formats like `ZIP` is its active security anchor: classic archivers append a checksum passively at the end of a file, noticing errors only after extraction. The `.elp8` format reverses this principle: before compression begins, it computes a cryptographic fingerprint (Anchor Hash via `SHA-256` or `SHA-512`) over the original data and uses that exact fingerprint as the mathematical starting point (initial spoke `S₀`) to align the 8-spoke spiral wheel. Even the slightest tampering or transmission error is detected immediately—and the decompressor releases a file only when the newly computed fingerprint after extraction matches the stored anchor down to the very last bit (atomic quarantine verification).

#### Overview of the `.elp8` File Header Structure

Every `.elp8` file begins with a strictly standardized, self-describing header region (exactly `56`, `88`, or `152 bytes` depending on the selected security tier), enabling any program to immediately read all key parameters:

- **Magic Bytes (4 bytes):** The four ASCII characters `"ELP8"` immediately inform any operating system that this is an authentic **enshark** archive.
- **Version & Flags (2 bytes):** Specifies the protocol version (`0x01`) and enables features via bit flags such as the counter-rotating spiral wheel, 7-gear block mode (`G0–G6`), or an optional digital origin authentication signature.
- **Wheel Modulus & Hash Algorithm (2 bytes):** Defines the number of spokes (default: 8 spokes) as well as the cryptographic hash algorithm (`SHA-256` or `SHA-512`).
- **Original Size & Payload Length (8 bytes each):** Two 64-bit integers recording to the exact byte how large the file was before and after compression—providing effective protection against so-called "decompression bombs."
- **Cryptographic Anchor Hash (32 or 64 bytes):** The tamper-evident `SHA-256` or `SHA-512` fingerprint of the original file for self-verification and wheel alignment.
- **Optional Origin Authentication Tag (64 bytes):** On request, an additional cryptographic seal (`HMAC-SHA512` or `Ed25519`) guaranteeing not only data integrity, but also sender authenticity.

Below the header follow the individual compressed data blocks (chunks), each framed by a compact 9-byte header: `1 byte` for the selected gear (`G0` to `G6`), `4 bytes` for the block's original size, and `4 bytes` for its compressed size.

![Figure 40](images/en_abb_40.png)

*Figure 2.38: Overall Architecture of the **enshark** MDL Auto-Router (7-Gear System `G0–G6`) and the `.elp8` Archive – Every 1-MiB data block first passes a rapid noise check (`16 KiB`). Random data routes directly via Gear `G0` (Raw Bypass) into the archive, while structured data is evaluated in parallel across the full-block gears (`G1`, `G6`) and the winner of the 32-KiB Split-Probe (from `G2` to `G5`). The MDL referee ("Smallest Size Wins") selects the smallest representation for each block and writes it losslessly together with its block header into the `.elp8` archive.*

![Figure 47](images/en_abb_47.png)

*Figure 2.38B: `.elp8` Binary Container & `ENSH` 16-Byte Directory Framing – Structure of the self-verifying 88B / 152B master header (Big-Endian), deterministic Wheel-8 anchor alignment (`S₀`), self-framed partition payload blocks (`P₀..Pₙ`), and the deduplicated `ENSH` directory stream (`ENTRY_FILE`, `ENTRY_REF`, `ENTRY_SLICE`).*

### 2.4 Context and Tribute: From Euler and Noether to Four Disciplines Under One Roof

Anyone working in data compression inevitably stands upon a foundation laid over centuries by great thinkers in mathematics, physics, and information theory. That deep appreciation is embedded directly in **enshark**'s historical codename **`EULNO`** itself: it combines the opening letters of two towering figures in the history of science—Leonhard Euler and Emmy Noether.

Euler unlocked the language of universal computation, number theory, and combinatorics, while Noether revealed the deep symmetries uniting algebra and physics. Noether's guiding insight in particular—that invariant quantities stand behind structural transformations—served as the conceptual inspiration for **enshark**: discrete data can be geometrically rotated, mirrored, and reordered through bijective mappings while preserving its information content down to the very last bit. At the same time, the codename `EULNO` sounds in English like "You'll know"—a quiet nod to how the engine works: rather than estimating lossily, it establishes rock-solid certainty down to the final bit through exact arithmetic and cryptographic verification.

The very first test file on which **enshark**  proved its lossless compression and extraction was a short dedication to precisely these two role models. Their core ideal also forms the guiding thread of this manual: science and the joy of understanding belong to everyone—regardless of academic title, gender, or origin.

Neither **enshark** nor the `.elp8` container format therefore claims to reinvent the natural laws of information. Every single tool in this system rests respectfully upon proven scientific foundations. What **enshark** has created out of enthusiasm for the interplay between mathematics, physics, and computer science, however, is the purposeful synthesis of methods from four disciplines within a unified container and compression architecture:

- **Cryptography Meets Geometry (The Hash-Coupled Mirror Wheel in `.elp8`):**
  While conventional archive formats merely append a checksum as a passive verification value at the end of a file, the `.elp8` protocol weaves the cryptographic digest (`SHA-256` or `SHA-512`) directly into the geometric alignment of the data. The original file's fingerprint directly determines the starting spoke (`S₀`) of the counter-rotating modulo-8 spiral wheel ("Inward-Mirror-Split"). Data integrity and geometric order thus form an inseparable unity.

- **3D Geometry as a Table-Free Data Sorter (Gear G3 – Tetra3D):**
  Tetrahedral structures have long been established in physics, fluid dynamics, and computer graphics. **enshark** transfers the principle of the regular tetrahedron—as the smallest genuine three-dimensional spatial simplex (3-simplex)—onto linear memory blocks. By decomposing `2×2×2` data cubes into complementary four-point pyramids, spatially adjacent values are brought together strictly deterministically via a fixed bijective index mapping without the storage overhead of auxiliary position tables.

- **Temporal Memory Meets Spatial Order (Gear G5 – MTF + 3D Tetrahedron):**
  The Move-To-Front (`MTF`) transform has traditionally been used in computer science as a one-dimensional preprocessing stage for text data. **enshark** deliberately places this short-term memory ahead of three-dimensional tetrahedral projection, capturing both local repetition patterns and cross-block spatial correlations.

- **Information Theory as an Incorruptible Referee (The 7-Gear MDL Router):**
  Rather than forcing every file through a single rigid algorithm, **enshark** treats every 1-MiB data block as an independent statistical and structural unit. Via a rapid pre-screen, the MDL referee (*Minimum Description Length*) pits seven fundamentally different approaches (`G0` through `G6`)—ranging from number theory and bit-plane combinatorics to wheel geometry—against one another and objectively selects the most compact lossless representation.

In this spirit, **enshark**  is conceived not as a break with established science, but as a bridge-building architecture: demonstrating how much untapped potential emerges when tools from geometry, combinatorics, information theory, and cryptography work together like the gears of a finely tuned clockwork.

### 2.5 Technical Summary for Researchers: Mathematical Notation and Structural Principles

For readers from mathematics, computer science, and the natural sciences, this section summarizes **enshark**'s seven transformation gears as well as the geometric phase coupling of the `.elp8` container in unified formal notation.

- **1. Bijective Block Transformations and `.elp8` Phase Anchors:**
  The input file X ∈ Σ* is partitioned into disjoint data blocks (chunks) B ∈ Σⁿ of length n bytes (standard block size n = 2²⁰ bytes = 1 MiB; final block correspondingly shorter). All length-preserving preprocessing stages g ∈ {G0, G1, G2, G3, G5, G6} define strictly bijective block permutations or byte bijections:

  T_g : Σⁿ → Σⁿ   mit   T_g⁻¹(T_g(B)) = B

  whereas Gear `G4` maps injectively via combinatorial coding directly into bit space:

  T_G4 : Σⁿ ↪ {0, 1}*

  All stages preserve the total information content (source entropy) of the input without loss while systematically lowering empirical block entropy for the downstream entropy coder.

  Prior to block partitioning, the encoder computes the cryptographic anchor hash H₀ = Hash(X) (`SHA-256` or `SHA-512`) over the entire source file X and derives the global starting spoke S₀ for a wheel of modulus M (default M = 8):

  - **Global Phase Anchor:** S₀ = uint64(H₀[0..7]) mod M
  - **Local Block Phase Anchor for Chunk i (i ≥ 0):** S_i = (S₀ + i) mod M

- **2. Formal Overview of the Seven Gears (`G0` to `G6`):**

  - **Gear G0 (Raw Bypass / Identity Mapping):**
    T_G0(B) = B. Triggered whenever the preceding 16-KiB entropy test signals high-entropy noise, preventing any data expansion on incompressible inputs.

  - **Gear G1 (Turbo-ZigZag / Signed-to-Unsigned Bijection):**
    Maps signed integers z ∈ [−2^{w−1}, 2^{w−1} − 1] (two's complement) of word width w ∈ {8, 16, 32, 64} bits bijectively onto unsigned integers {0, …, 2^w − 1} (for w = 8 identical to the ring bijection ζ_ring in Section 1.2):

    ZigZag(z) = (z ≪ 1) ⊕ (z ≫_{arith} (w − 1))   (with arithmetic right shift ≫_{arith}).

  - **Gear G2 (Hex-Nibble Decomposition):**
    Splits each byte b ∈ Σ into its high and low half-bytes (nibbles): b_high = (b ≫ 4) ∧ 0x0F and b_low = b ∧ 0x0F, reorganizing the 4-bit sub-streams by local value density.

  - **Gear G3 (Tetra3D / 3-Simplex Index Mapping):**
    Projects linear memory regions as three-dimensional voxel grids composed of `2×2×2` unit cubes (`8 bytes`). Without auxiliary tables, each unit cube is partitioned via a fixed index permutation into two complementary regular tetrahedra (3-simplices) of coordinate parity (x ⊕ y ⊕ z = 0) and (x ⊕ y ⊕ z = 1) (with unmodified identity pass-through for any trailing remainder block of n mod 8 bytes at the end of a chunk).

  - **Gear G4 (Bit-Plane Slicing & Combinadics via Pascal's Triangle):**
    Transposes 64-byte blocks into eight 64-bit planes E_0, …, E_7 (with optional row differencing E'_j = E_j ⊕ E_{j−1}). A 64-bit row with exactly k set ones at bit positions 0 ≤ c₁ < c₂ < … < c_k < 64 is mapped bijectively via the binomial array (Pascal's Triangle up to Row 64, with standard convention C(a, b) = 0 for a < b) to its unique combinatorial rank R:

    R = ∑_{i=1}^{k} C(c_i, i)   with 0 ≤ R < C(64, k).

    Only the population count k (`7 bits`) and the rank R (`⌈log₂ C(64, k)⌉ bits`, e.g., `11 bits` for k = 2) are stored.

  - **Gear G5 (Move-To-Front + 3D-Simplex Coupling):**
    First applies an MTF permutation over a dynamically maintained list L = (l₀, …, l_{255}) (emitting the current list index idx(b) and moving b to position 0) and subsequently passes the resulting index stream through the 3D tetrahedral projection of Gear `G3`.

  - **Gear G6 (Wheel-8 Spiral & Inward-Mirror-Split):**
    Distributes the byte stream cyclically modulo M (M = 8) starting from spoke S_i across eight separate spoke tracks (Spoke_s for s ∈ {0, …, 7}), where in mirror mode (Flag `0x02`) the left block half `[0 .. mid−1]` maps forward and the right half `[mid .. n−1]` with mid = ⌊n / 2⌋ maps counter-rotating from outside inward onto the spokes.

- **3. The MDL Selection Criterion (*Minimum Description Length*):**
  Let C(T_g(B)) denote the resulting byte length after entropy coding (`RFC 1951` / Deflate stage or direct bitstream output for `G4`) inclusive of the 9-byte frame header. For each block B, the MDL router selects that transformation g* from the evaluated candidate set K ⊆ {G0, …, G6} which minimizes description length:

  g* = argmin_{g ∈ K} C(T_g(B))

  During decompression, the decoder reconstructs all chunks according to their stored gear IDs, verifies the exact total length, computes the verification hash H₁ = Hash(Φ⁻¹(C)) in linear time 𝒪(|X|), and verifies hash identity H₁ = H₀ in constant time 𝒪(1) via an atomic quarantine file before releasing the output file.

### 2.6 enshark Expansion (Gears G7 to G12 & SHARK_SONAR)

Building upon the seven geometric and combinatorial baseline gears (`G0` to `G6`), **enshark** extends the MDL automatic transmission by specialized high-performance and context gears (`G7` to `G12`). Across all of these gears, the core law from Chapter 1 applies without exception: **0 VRAM and 0 floating-point operations (IEEE 754) in the critical prediction and entropy path.**

- **Gear G7 – `G7_BWT_CONTEXT` (Burrows-Wheeler Sorter + Context-rANS):**
  Groups identical character contexts via a static, bounded-memory 32-KiB Burrows-Wheeler Transform (`BWT`, `dll/shark_bwt_context.c`) followed by Move-To-Front (`MTF`) and two-stage context-rANS. Ideal for fast text and log compression under profile `-m fast`.
- **Gear G8 – `G8_POCKET_AI` (17-Expert Knowledge Tetrahedron Bit-Mixer):**
  Combines 17 deterministic integer predictors (including Byte ↔ Rank bijection, top-512 symbol couplings, 8-KiB LZP long-term memory, and 2nd-derivative apex) via a two-stage logit APM cascade (`dll/shark_pocket_ai.c`).
- **Gear G9 – `G9_VRAM_CARAVAN` (Optional 1024-Lane GPU Caravan Mode):**
  Strictly opt-in (`--use-vram`) parallel backend (`dll/enshark_gpu.dll`) for very large data blocks (`≥ 8 MiB`). In standard operation, **enshark** runs completely without a graphics card (`0 VRAM`).
- **Gear G10 – `G10_LDR22_NETS` (Log-Depth Rank + 22-Expert Cascade):**
  Deeply tiered context cascade up to order 12 (`dll/shark_ldr22_nets.c`) with compact `5/8/10-bit` rank coding (`LDR`) for specialized reference and competition runs (`-m competition`).
- **Gear G11 – `G11_CALM_WORD_AI` + `SHARK_SONAR` (The Alpha Resonator & 2D Table Predictor):**
  The text and tabular centerpiece (`dll/shark_word_ai.c`) unites two natively coupled C99 engines:
  1. **16,384-Entry Word & Markup Vault:** Recognizes recurring words, XML/HTML tags, and structural patterns, mapping them onto calm 15-bit block IDs with an adaptive 1-bit implicit-space switch.
  2. **64D Fast Walsh-Hadamard Transform (`FWHT`) & 4-Stage APM Cascade:** Processes bitwise probabilities via a fast orthogonal integer transform (`FWHT`) and refines them across four adaptive probability maps (`APM`) ahead of the segmented rANS entropy coder.
  3. **`SHARK_SONAR` (2D Numeric & Tabular Predictor):** A causal 2D raster predictor (`column × digit position`) with zero additional file header (`0 bytes overhead`). Whenever column delimiters (`;`, `,`, `\t`, `|`, `>`, `=`) are detected in a table or CSV row, `SHARK_SONAR` predicts vertical number sequences across row boundaries—and mutes itself 100% losslessly on plain prose.

### 2.7 Booster B1 – `B1_SHARK_VORTEX`: The 4-Lane Helix & Wave Drill Through Latent Space

While the gears (`G0` through `G11`) cover general byte streams, 3D grids, bit-planes, and language corpora, modern AI models (such as `.safetensors` weight files) and multi-channel sensor streams present a unique structural challenge: inside a 32-bit floating-point tensor (`FP32`), every single parameter occupies **four consecutive bytes**—with completely different roles (sign, exponent, upper mantissa, and fine lower mantissa) repeating every 4 bytes. A conventional 1-byte predictor stumbles across these 4-byte boundaries like a car driving across speed bumps.

To navigate these high-dimensional tensor and latent spaces cleanly, **enshark** introduces a dedicated native C99 booster stage (`dll/shark_vortex.c`): **`B1_SHARK_VORTEX`**.

![Figure 41](images/en_abb_41.png)

*Figure 2.39: Booster `B1_SHARK_VORTEX` — The 4-Lane Helix Drill navigating multi-dimensional latent spaces (`S = 1..4`) and aligning `FP32`/`FP16`/`RGB24` lanes into smooth tracks ahead of `rANS-256` coding.*

- **The Mental Picture: A 4-Lane Helix Drill Through Latent Space:**
  Imagine a sleek exploration vessel flying straight through a multi-layered AI latent space, equipped with up to four parallel sensor beams locked onto fixed lane offsets. Instead of mixing exponents with mantissas, `B1_SHARK_VORTEX` locks onto the file's natural byte cadence (`Stride S ∈ {1, 2, 3, 4}`) and spirals through each lane independently along smooth wave trajectories:
  - **Stride `S = 1`:** 1-byte waveforms and continuous sensor series.
  - **Stride `S = 2`:** 16-bit audio samples and `FP16` / `BF16` half-precision AI weights.
  - **Stride `S = 3`:** Uncompressed 3-channel `RGB24` image data.
  - **Stride `S = 4`:** 32-bit `FP32` neural network weights and 4-channel telemetry streams (isolating sign, exponent, and mantissa bytes into four calm parallel tracks).

- **How `B1_SHARK_VORTEX` Works Under the Hood (`0 VRAM`, `0 Float`):**
  1. **Coincidence IDLE Guard (Instant Self-Muting):** Before activating the helix drill, an integer Order-0 + Delta-1 coincidence filter checks whether the block consists of plain text or incompressible random noise—muting the booster in microseconds whenever text gears (`G8` / `G11`) or `G0_RAW` are better suited.
  2. **Deterministic Integer Stride Ranking (`0 → 4 → 2 → 3 → 1`):** Using pure integer autocorrelation without floating-point math, the booster identifies the dominant lane stride `S` (preferring 4-byte `FP32` alignment on ties) and evaluates multi-order wave predictors (`c_mode` 2, 3, 4, and 5) over the ring `ℤ/256ℤ` before encoding the residuals with canonical `rANS-256`.
  3. **Proven Real-World Impact:** On raw `FP32` AI model weights (`.safetensors`, `66.86 MB`), `B1_SHARK_VORTEX` boosts lossless compression from `90.53%` (`G8` balanced) down to **`83.42%` (`+16.58%` saved)**—reclaiming over `11 MB` of pure floating-point tensor data with `SHA-512` bit-exactness.

### 2.8 Gear G12 (`shark_pyramid_resonator.dll`) & the 16B-Aligned ENSH Directory Bundler

With **Gear G12 (`G12_PYRAMID_RESONATOR`**, implemented in the native C99 library `dll/shark_pyramid_resonator.c` / `.dll`) together with the **16-Byte Aligned `ENSH` Directory Bundler (`commands/shark_ensh_stream.py`)**, **enshark** unites a multi-tiered memory architecture with fine bit-by-bit prediction—running completely without a graphics card (`0 VRAM`) and without floating-point decimals (`0 Float`).

![Figure 42](images/en_abb_42.png)

*Figure 2.40: Gear G12 – Triple-Pyramid & 2-Context Integer Bit-Mixer – Three memory tiers (512-slot VIP-LFU cache, near-window hash chain with 156-entry dictionary, and 16-byte aligned 21-bit Long-Term Memory) feed together with the 1D neighborhood and 2D upper row into the 14-bit integer bit-mixer (`0 Float`, `0 VRAM`) for lossless State-12 bit coding.*

#### 1. The Mental Picture: A Three-Tier Archive Shelf (The Triple-Pyramid)

Imagine sitting at a desk and sorting a long, varied stream of executable code, system libraries (`.dll`), configuration files, or structured documents. Whenever certain building blocks appear repeatedly—such as common instruction sequences in a Windows program or recurring text and XML tags—searching all the way to the back of the entire archive every single time would be slow. Gear `G12` therefore organizes its knowledge like a three-tier search pyramid (left panel in Figure 2.40):

- **At the Very Apex – VIP Instant Access (`512-Slot VIP-LFU Cache`):**
  This top tier holds the 512 most important "regulars" (LFU stands for *Least Frequently Used*—a cache strategy that keeps frequently accessed patterns right at the front). Whenever a familiar building block recurs, Gear `G12` has it immediately on hand without searching.
- **In the Middle Tier – Short-Term Window & 156 Domain Templates (`Near-Window Hash + 156 Dict`):**
  Directly beneath the apex, a fast near-window lookup checks whether the exact same byte sequence appeared just a few lines earlier. Alongside it sits a built-in reference table of 156 universal building blocks—including common machine instructions of modern x64 executables (such as `MOV`, `CALL`, and `PUSH` sequences in `.exe` and `.dll` files) as well as recurring structural tags from XML and web documents. This saves valuable space right from the very first byte.
- **At the Broad Foundation – Long-Term Memory (`21-Bit LTM`, 16-Byte Aligned):**
  At the base rests a large Long-Term Memory (`2²¹ = 2,097,152` entries) aligned to clean 16-byte boundaries. Even when a pattern repeats many kilobytes later, this foundation locates the matching context accurately.

![Figure 43](images/en_abb_43.png)

*Figure 2.41: Spatial Architecture of the Triple-Pyramid – The three memory tiers interlock as a unified 3D knowledge block so lookup queries cascade deterministically from the VIP apex through the near-window dictionary down to the 16-byte aligned 21-bit Long-Term Memory.*

#### 2. The 2-Context Bit-Mixer: Two Perspectives on Every Single Bit

Whenever no pre-built block from the pyramid matches directly, Gear `G12` switches to a fine-grained bit-by-bit view (center panel in Figure 2.40). Recall Chapter 1: every byte consists of 8 individual light switches (bits). To predict whether the next switch will be `0` or `1`, Gear `G12` inspects the data from **two directions simultaneously**:

- **Perspective 1 – The 1D Neighborhood (Left and Right Along the Row):**
  What appeared immediately before the current byte? An everyday example: in English, after the letters `"th"`, the next letter is very likely `"e"`, `"a"`, or `"i"`—hardly ever `"x"`. In the exact same way, Gear `G12` infers the next switch from the preceding bytes and the already known bits of the current byte.
- **Perspective 2 – The 2D Upper Row (Looking Vertically Upward):**
  In tables, sensor logs, images, or structured binary records, related values often sit directly above one another at a fixed row distance (the *2D stride*). By looking one row straight upward, Gear `G12` immediately sees which value occupied that exact column position in the previous record.

Both clues—the horizontal **1D neighborhood** and the vertical **2D upper row**—flow together into the **14-Bit Integer Bit-Mixer**. There, both estimates are combined exclusively with fast, exact integers (`0 Float`, `0 VRAM`, tuned for the CPU's L3 cache) into a unified probability `P(0)` and `P(1)`. Finally, the **State-12 Bit Coder** (right panel in Figure 2.40) converts this prediction into a tightly packed, 100% lossless bitstream—and immediately updates its integer weights from the actual bit outcome.

#### 3. The 16-Byte Aligned `ENSH` Directory Bundler (`shark_pack.py`)

So that Gear `G12` (as well as the helix booster `B1_SHARK_VORTEX`) can unleash its full potential not only on single files, but also when archiving entire folders containing dozens or thousands of files, **enshark** provides the 16-byte aligned **`ENSH` Directory Bundler**:

- **Deterministic `SHA-512` Duplicate Deduplication (`ENTRY_REF`):** Whenever the exact same file appears multiple times across different subdirectories of a project, **enshark** detects it immediately via its cryptographic `SHA-512` fingerprint. The payload is stored only once; every subsequent copy is replaced by a tiny, lossless reference pointer to the original.
- **Embedded Sub-File Slicing (`ENTRY_SLICE`) & 2nd-Order Audio Smoothing (`ENTRY_WAV_D2`):** If a smaller file is contained intact as a contiguous segment inside a larger file, **enshark** stores only its offset and length (`ENTRY_SLICE`). Uncompressed `RIFF/WAVE` music and voice recordings are additionally smoothed via a bijective 2nd-order difference operator (`ENTRY_WAV_D2`), shrinking smooth acoustic waveforms into small numbers clustered around zero prior to block compression.
- **Strict 16-Byte Payload Alignment:** Every individual file inside the directory stream is aligned to an exact 16-byte memory boundary. Tables, `FP32` AI weights, and `x64` machine-code sections therefore always begin on clean multiples of 16 bytes, allowing stride and pyramid predictors (`G12`, `B1`) to lock on without phase offset.

### 2.9 Expansion v1.4.25-beta: Gear G13 (`G13_SHARK_TENSOR_AI`), Scouts `B0`–`B3` & the Deterministic `SBW1` AI Brain

In **version `v1.4.25-beta`**, **enshark** introduces a complete four-stage causal pre-analysis and routing pipeline (`B0` → `B3` → `B2` → `SBW1`) alongside the thirteenth compression gear **`G13_SHARK_TENSOR_AI`**, processing large archives across **16-MiB default chunks** (configurable `4..128 MiB`) in constant `O(1)` RAM:

- **1. Gear G13 – `G13_SHARK_TENSOR_AI` (`dll/shark_tensor_ai.c` — 64-KiB Holospace Tensor Compressor):**
  Partitions structured records and AI model weights (`.safetensors`, `FP32`, `FP16`, multi-channel sensors) into closed **64-KiB Holospace zones (`GH13`)**, splits them along their dominant stride into separate exponent and mantissa planes, and encodes each plane according to MDL using `rANS-256`, `Delta-rANS`, or `Top-Context-rANS`—entirely in pure integer arithmetic (`0 Float`, `0 VRAM`).

- **2. The Four Causal Scouts (`B0` through `B3`) Ahead of the Gears:**
  - **`B0_SHARK_DATA_MARKER` (`dll/shark_data_marker.c`):** First-stage causal stream scanner emitting bijective 4-byte spans `[uint24_le len, uint8 action_id]` (∑ L_j = N) with verified MDL net byte savings.
  - **`B3_SHARK_PREFLIGHT` (`commands/shark_gears/b3_shark_preflight.py`):** Pure-integer signal physics sensor (Shannon entropy H_0/H_1, bit correlation, `LZ` density, dominant stride) that immediately transitions incompressible random or encrypted blocks to `CHUNK_CLOSED` (`G0_RAW`).
  - **`B2_SHARK_HOLO_PYRRHA` (`dll/shark_holo_pyrrha.c`):** Shift-invariant 4-vertex pyramid macro-scout (`PYR3`) deduplicating recurring macro-blocks across multi-gigabyte streams in constant `O(1)` RAM.
  - **`B1_SHARK_VORTEX` (`dll/shark_vortex.c`):** The 4-lane helix and wave booster (S ∈ {1, 2, 3, 4}).

![Figure 45](images/en_abb_45.png)

*Figure 2.42: Causal Scout Pipeline (`B0` → `B3` → `B2` → `B1`) – Four specialized causal pre-analysis stages inspect and structure the input stream prior to block compression using pure integer arithmetic (`0 Float`, `0 VRAM`).*

- **3. The Deterministic `SBW1` AI Brain (`commands/shark_ai_brain.py`, `shark_brain.bin`):**
  Rather than blindly testing all 13 gears on every chunk, **enshark** compiles a compact `O(1)`-RAM execution plan (`MasterPlan`, ~`104 bytes` per chunk) before worker execution starts. Its C99 core (`dll/shark_ai_brain.c`) extracts a **28-feature pure-integer physics & sequence vector** and evaluates an integer-quantized `Q16` MLP (`28 → 32 ReLU → 90` outputs across 30 `(Gear, Transform, Scale)` actions) sealed by a **128-byte `SHA-512` header (`SBW1` – *Shark Brain Weights v1*)**. Normative specifications are provided in `docs/manual/ENSHARK_SPEC_AI_BRAIN_EN.md` and `docs/manual/ENSHARK_SPEC_AI_BRAIN_DE.md`.

![Figure 44](images/en_abb_44.png)

*Figure 2.43: `SBW1` Pure-Integer AI Brain (`28 → 32 ReLU → 90`) – Ahead of parallel worker execution, the `Q16` network compiles a deterministic `O(1)`-RAM execution plan (`MasterPlan`) with zero floating-point operations and zero VRAM.*

![Figure 46](images/en_abb_46.png)

*Figure 2.44: Capacity & Number Flow Inside the `SBW1` Brain – With exactly 3,866 pure-integer parameters (`13,800 bytes`), the entire model fits completely inside the CPU L1 data cache and makes bit-exact routing decisions in under 0.05 ms.*

![Figure 50](images/en_abb_50.png)

*Figure 2.45: Binary Weight File Layout of `shark_brain.bin` (`SBW1`) – Exact byte-offset memory map of the 13,800-byte file, from the 64-byte metadata header and 64-byte `SHA-512` integrity seal to matrices `W1`, `W2`, and `B2`.*

![Figure 48](images/en_abb_48.png)

*Figure 2.46: 13-Gear (`G0..G13`) Multi-Domain Routing Matrix – Interplay between the `SBW1` neural router, the 13 specialized compression kernels across all data domains, and the bit-exact `.elp8` output stream.*

- **4. Intelligent Container Pre-Filters (`PE-BCJ` & `Pre-Inflate`):**
  Prior to block compression, `shark_pe_normalizer.dll` bijectively normalizes x86/x86-64 relative branch offsets (`0xE8`/`0xE9`) in executables and libraries (`.exe`, `.dll`) over ℤ/2³²ℤ, while `shark_preinflate.dll` reversibly unfolds embedded `RFC-1951` Deflate streams inside `ZIP`/`DOCX`/`XLSX`/`JAR`/`APK` containers (`EZIP`) with guaranteed `SHA-512` bit-identical restoration.

### 2.10 Expansion v2.1.0-beta: 3D Tetrahedron Pyramid AI (`SBW2`), 23 L1 Operators & 7 C99 Collectors

In **version `v2.1.0-beta`**, **enshark** unifies the former individual gears (`G0` through `G13` as well as `B1`) into a highly modular, two-stage compositional architecture operating completely inside L1/L2 processor caches and pure integer arithmetic (ℤ, `0 Float`, `0 VRAM`):

- **1. The Mental Picture: From Fixed Gears to a Modular Toolbox (`OP_00..OP_22` → `COL_00..COL_06`):**
  Instead of hard-wiring each transform to a single entropy coder, **enshark `v2.1.0-beta`** separates **structural pre-conditioning** from **entropy compression**—recording the exact recipe self-descriptively inside compact **`SP20` chunk frames** (`b"SP20" + n_ops + col_id + ops`):
  - **Stage 1 – 23 Bijective 32-KiB L1 Operators (`OP_00..OP_22` in `dll/shark_math.c`):**
    All 23 invertible transforms (`IDENT`, `CURV1`, `CURV2`, `CURV1_4`, `CURV2_4`, `CURV1_8`, `ZIGZAG`, `NIBBLE`, `BITPLANE`, `TETRA3D`, `HELIX3D`, `E8E9`, `FP32`, `GRAY3`, `HAAR`, `SIMPLEX2D`, `XOR4`, `XOR8`, `AFFINE`, `MTF256`, `PRIME251`, `PHASE4`, `HOLOSPLIT`) operate inside L1-cache-sized 32-KiB tiles (Φ⁻¹(Φ(X)) = X) and can be chained up to **8 steps deep**.
  - **Stage 2 – 7 Fundamental C99 Entropy Collectors (`COL_00..COL_06` in `dll/shark_worker.c`):**
    At the end of every pipeline, one of seven native C99 collectors performs the final entropy coding:
    - **`COL_00_RAW_BYPASS`:** Lossless 0D passthrough for incompressible high-entropy streams.
    - **`COL_01_TEXT_RANS_CTX`:** 17-expert context-adaptive `rANS-256` bit-mixer (`Scale 16/64`) with up to **256-KiB LZP** long-term memory under `--mode max`.
    - **`COL_02_BINARY_PYRLZ`:** Multi-scale Pyramid-LZ sliding dictionary for executables and mixed binary archives.
    - **`COL_03_WORD_SONAR`:** Self-learning 16,384-entry word/XML-tag vault with 1-bit implicit space, 64D `FWHT` resonator, and 2D tabular digit sonar.
    - **`COL_04_BWT_CONTEXT`:** Bounded-memory 32-KiB prefix-doubling Burrows-Wheeler Transform (`BWT`) + `MTF` + 2-state Markov context-`rANS`.
    - **`COL_05_VORTEX_WAVE`:** Auto-stride (`1..4`) lane splitting, IEEE-754 `ROL1` exponent alignment, and `1/4/16`-wave cascade for `FP32`/`FP16` neural weights.
    - **`COL_06_LDR22_MAX`:** 22-expert neural context mixer with 4-stage logit `APM` cascade and `Log-Depth Rank` coding (`--mode max`).

- **2. The 3D Tetrahedron Pyramid AI Brain (`SBW2 v4` / `PRV1`, `36 → 64 ReLU → 162`):**
  - **36 Pure-Integer Sensors (`S00..S35`):** Capture entropy spectra (H₀..H₈), 2nd-order curvature, `IEEE 754` float tracks, `E8/E9` call density, dominant stride, and 4 causal `Z⁴` baton memory values across chunk boundaries.
  - **162 Canonical Actions (`1 + 23 × 7`) & 3 Specialized `Q16` Experts:** The three integer-quantized `MLP` experts (`KI_NEG`, `KI_NEU`, `KI_POS` plus `KI_APEX`) score all 162 operator-collector combinations and evaluate the top-2 (`-m balanced` on `16 KiB`) or top-3 distinct collectors (`-m max` on `32 KiB`) in tiered lookahead.
  - **`PRV1` Counter-Proof Seal:** Every weight matrix (`models/shark_brain_ffac90e6a48ad1e2.bin`) is sealed with a `PRV1` certificate and a 64-byte `SHA-512` signature (`enshark_cli.exe -bi`).

- **3. Phase-Free Gear-Hash CDC Deduplicator (`dll/shark_deduplicate.c`) & Native Win32 Console TUI (`cli/enshark_cli.exe`):**
  - **`shark_deduplicate.dll`:** Scans incoming streams via a 32-byte phase-free rolling Gear-Hash with an 8-way hash table and 64-bit word bidirectional match expansion (`60+ MB/s` throughput under `-m balanced`).
  - **`enshark_cli.exe`:** Dedicated 78-column Win32 `ScreenBuffer` TUI host over Named Shared Memory for flicker-free, wrap-immune live telemetry.
### 2.11 The 3D Tetrahedron Singing-Bowl Pyramid (`SBW2 v4`): How Our AI Is Built and Steers Autonomously

The true centerpiece of **enshark (`v2.1.0-beta`)** is neither a single compression algorithm nor a rigid collection of file-extension rules (`if .txt ... else if .dll ...`), but a **genuinely autonomous neural decision engine** implemented entirely in pure integer arithmetic (ℤ, `0 Float`, `0 VRAM`).

#### 1. The Mental Picture: A Four-Point Pyramid of Three Specialists and One Conductor

Picture a **three-dimensional pyramid with a triangular base (a tetrahedron)**—the exact same fundamental four-vertex polytope introduced in Gear `G3`. At the **three corners of the base** sit three specialized domain experts, while the unified meta-conductor crowns the **apex at the top**:

- **Bottom-Left — Node 1: `KI_NEG` (The Cautious Guardian / Wave & Curvature Specialist):**
  `KI_NEG` occupies the bottom-left base vertex of the pyramid. It acts as the **risk-aware guardian and specialist for smooth continuous trajectories**: whenever a stream exhibits smooth waves, uniform 1st- or 2nd-order curvature (`CURV1`, `CURV2`), multi-channel sensor series (`VORTEX`), or `FP32`/`FP16` neural weights, `KI_NEG` immediately responds. At the same time, it warns against overestimating savings on noisy blocks so the pyramid never wastes CPU cycles on unpromising candidates.
- **Bottom-Front (Center) — Node 2: `KI_NEU` (The Balancing Mediator / Mixed & Boundary Specialist):**
  `KI_NEU` occupies the front base vertex between `KI_NEG` and `KI_POS`. It provides the **neutral equilibrium for complex hybrid data**: real-world files on disk are rarely pure prose or pure numbers—headers, tables, binary sections, and compressed regions frequently alternate. `KI_NEU` mediates precisely between `KI_NEG` and `KI_POS` and maintains stability across transitions and boundary regimes.
- **Bottom-Right — Node 3: `KI_POS` (The Optimistic Explorer / Symbol & Pattern Specialist):**
  `KI_POS` occupies the bottom-right base vertex of the pyramid. It serves as the **opportunity-driven explorer for discrete symbols and recurring patterns**: whenever a block contains recurring words, XML/JSON tags (`WSONAR`), source code (`BWTCTX`, `E8E9`), structured tables, or repeating byte runs (`PYRLZ`, `RANS`), `KI_POS` identifies the full compression potential and nominates the strongest structure-exposing operators.
- **Top Crown — Node 4: `KI_APEX` (The Pyramid Apex / Meta-Conductor):**
  At the top apex of the pyramid, the assessments of all three base experts converge. `KI_APEX` weights their three voices using integer `Q10` meta-weights (w_neg + w_neu + w_pos = 1024) into a single, incorruptible consensus score:

  Saved_Apex(a) = ⌊ (w_neu · Saved_NEU(a) + w_pos · Saved_POS(a) − w_neg · max(0, Saved_NEU(a) − Saved_NEG(a))) / 1024 ⌋

  The third term acts as a built-in safety brake: whenever cautious `KI_NEG` predicts substantially lower savings than `KI_NEU`, `KI_APEX` subtracts that excess optimism.

![Figure 51](images/en_abb_51.png)

*Figure 2.47: The 3D Tetrahedron Pyramid (`SBW2 v4`) – Along the base axis stand `KI_NEG` (bottom-left: waves, curvature & risk brake), `KI_NEU` (bottom-front: mixed & boundary data), and `KI_POS` (bottom-right: symbols, language & patterns), while `KI_APEX` at the top apex fuses all three voices across 36 sensors to select the optimal choice among 162 actions.*

#### 2. Inside a Node: Why "Singing-Bowl Resonance" (`x >> 4`)?

Each of the three base experts (`KI_NEG`, `KI_NEU`, `KI_POS`) is an independent, pure-integer neural network with topology **`36 → 64 → 486`** (`162 actions × 3 targets`: predicted byte savings, encode latency, and decode latency):

- **1. 36-Dimensional Signal Perception (`S00..S35` — Seeing Without File Extensions):**
  Before the pyramid computes a single action, the C99 sensor engine (`dll/shark_math.c`) measures the block across **36 pure-integer sensors (`S00..S35`)**—with zero knowledge of filenames, extensions, or container headers:
  - **Sensors `S00..S23` (Physics & Information Density):** Shannon entropy H₀, neighbor-difference entropy H₁, nibble entropy gap (difference between upper and lower 4 bits), zero/ASCII/RLE densities, `0xE8/0xE9` branch density, and stationarity between the first and second halves of the block.
  - **Sensors `S24..S31` (8 C99 Curvature & Stride Metrics):** Measured directly inside `shark_math_sensors_curv8_measure()` across 1D, 2D, 3D, and `FP32` structures.
  - **Sensors `S32..S35` (Pipeline Depth & `Z⁴` Baton Memory):** Inform the AI which "floor" (`Depth 0..15`) it is currently on and what happened in the preceding chunk.

- **2. Singing-Bowl Activation (`x >> 4` Instead of "Dead Neurons"):**
  Conventional neural networks frequently apply a hard `ReLU` cutoff: all negative values are clipped brutally to `0`—once a neuron turns negative, it falls completely silent ("Dying ReLU").
  In **enshark**, each of the 64 hidden neurons instead resonates like a struck **bronze singing bowl**:

  φ_Bowl(x) = x   (if x > 0)   |   φ_Bowl(x) = −((−x) >> 4)   (if x ≤ 0)

  On the positive side, the neuron transmits impulses at full strength; on the negative side, it continues resonating softly at exact `1/16` amplitude (`bit-shift >> 4`, with zero floating-point math). Every single one of the 64 neurons therefore remains alive, responds sensitively to counter-impulses, and adapts cleanly during `Q16` training.

![Figure 52](images/en_abb_52.png)

*Figure 2.48: Singing-Bowl Resonance (`x >> 4`) vs. Hard ReLU Cutoff – Whereas conventional networks clip negative signals flat to zero, **enshark**'s singing-bowl activation preserves a damped 1/16 harmonic resonance (`-((-x) >> 4)`) in pure integer arithmetic.*

#### 3. The `Z⁴` Relay Baton & the 4-, 8-, or 16-Level Excavation Site

A file rarely consists of just a single chunk. So that our AI never forgets context when moving from Chunk 1 to Chunk 2, consecutive blocks pass a four-element integer relay baton—the **`Z⁴` Stream Baton**:

Baton_t = (H₀, H₁, E_Resonance, LastOp) ∈ {0..1000}⁴

- When the stream flows across a smooth, stationary region, resonance energy E_Resonance stays high and the AI immediately deploys deep structural tools again.
- When the stream abruptly enters high-entropy noise (such as an embedded JPEG image inside a document), the stationarity check damps the energy immediately so the AI switches without delay to `COL_00 (RAW_BYPASS)`.

**How Deep May the AI Dig? (The `4 / 8 / 16` Excavation Budget):**
On every chunk, the AI acts like an experienced site engineer deciding which "excavators" (collectors `COL_01..COL_06`) to bring in and how many levels deep to dig. After each chosen operator (`OP_01..OP_22`), the AI re-inspects the transformed stream with its 36 sensors and autonomously decides whether another step still saves real bytes—stopping either upon **Lyapunov convergence** (`< 2 bytes` net gain) or when the selected mode's budget is reached:
- **`-m fast` (4 levels, `D = 0..3`):** Fast tools, maximum 4 levels deep.
- **`-m balanced` (8 levels, `D = 0..7`):** Balanced tool selection, maximum 8 levels deep.
- **`-m max` & `-m competition` (16 levels, `D = 0..15`):** Full depth and maximum effort down to the last saved byte!

![Figure 53](images/en_abb_53.png)

*Figure 2.49: The `Z⁴` Stream Baton & Autonomy Budgets (`4 / 8 / 16` Levels) – Across chunk boundaries, the `Z⁴` baton passes the current resonance state to the next chunk while the AI iteratively excavates within its mode budget (`fast=4`, `balanced=8`, `max=16`) until Lyapunov convergence.*

### 2.12 Model Governance (`models/`), Autonomy Budgets (`4 / 8 / 16`), `SBW2-IQ` & Scientific Authenticity Proof

To uphold strict security, transparency, and reproducibility standards in production, **enshark `v2.1.0-beta`** reinforces the `SBW2 v4` pyramid brain with four binding architectural pillars:

- **1. Canonical Model Governance (`models/`) & the `-u` Guard:**
  - All active weight matrices reside exclusively inside the canonical directory **`models/shark_brain_<FP16>.bin`** (for the current `SBW2 v4` topology: `models/shark_brain_ffac90e6a48ad1e2.bin`), protected against symlinks and directory traversal.
  - Whenever a new training run is sealed (`forge/shark_ai_train.py`), any preceding matrix is atomically archived as **`models/shark_brain_<FP16>_<YYYYMMDD_HHMMSS>.snap`**.
  - If the file's `SHA-512` digest differs from the official release anchor (`OFFICIAL_SBW2_BRAIN_SHA512`), **enshark** blocks automatic execution until the user explicitly authorizes the matrix via **`-u` (`--use-binary`)** (clearly displayed in the runtime header as `SBW2 v4 [CUSTOM -u]`).
  - Extraction (`-x`) remains **100% independent** of any `.bin` file in accordance with the backward-compatibility invariant, because every executed operator and collector is recorded self-descriptively inside each block's `SP20` header.

- **2. Central Autonomy Budgets (`MODE_AUTONOMY_BUDGETS`: `4 / 8 / 16` Levels):**
  - Via a single central configuration table in `commands/shark_config.py`, the user specifies only the desired speed-versus-depth budget while the AI decides completely autonomously at every level:
    - **`-m fast` (4 levels, `D = 0..3`):** High latency weighting—the AI favors fast collectors (`PYRLZ`, `VORTEX`, `BWTCTX`) and explores up to 4 levels deep.
    - **`-m balanced` (8 levels, `D = 0..7`):** Balanced weighting—the default everyday profile offering optimal harmony between throughput and compression depth.
    - **`-m max` & `-m competition` (16 levels, `D = 0..15`):** Minimal or zero latency weighting—the AI utilizes all 16 pipeline levels alongside heavy context collectors (`LDR22`, `RANS64`) until full Lyapunov convergence (`< 2 bytes` net gain).

- **3. Deterministic Standard Benchmark `SBW2-IQ-BENCH-V1` (20 Reference Vectors):**
  - For objective, cross-platform evaluation of neural routing quality in pure integer arithmetic (ℤ, `0 Float`), `evaluate_sbw2_iq_bench_v1()` computes a normalized **SBW2-IQ score in `[70 .. 170]`** across **20 deterministic reference vectors** (8 gold domains `G01..G08`, 8 structural holdout vectors `H09..H16`, and 4 anti-overfitting vectors `A17..A20` seeded directly from the candidate binary's `SHA-512` digest) across four weighted pillars:

  SBW2-IQ = 70 + ⌊ (40 · OracleEff_pm + 30 · RealSave_pm + 15 · GateAcc_pm + 15 · Vitality_pm) / 1000 ⌋

- **4. Scientific Authenticity & Ablation Proof (Zero Hardcoded Heuristics):**
  - In a four-stage falsification audit, **enshark** was verified to be genuinely steered by its learned synaptic weights: under **zero-weight ablation (`W₁ = 0, W₂ = 0, B₂ = 0`)**, the engine deterministically falls back to `COL_00 (RAW_BYPASS)` (`0 bytes` saved), whereas the trained `SBW2 v4` matrix composes emergent multi-step pipelines (such as `CURV1_4+HOLOSPLIT+AFFINE+GRAY3` or `HELIX3D+AFFINE+GRAY3`) solely from the 36 physical sensors without inspecting file extensions or magic bytes.
## CHAPTER 3: THE PRACTICAL USER GUIDE – OPERATION AND REAL-WORLD EXAMPLES

**Note on Everyday Data Safety:**

**enshark (`v2.1.0-beta`)** protects every operation with a cryptographic `SHA-512` fingerprint (Anchor Hash) and atomic quarantine verification.

Now that we have looked behind the scenes in Chapter 2 and met both the geometric fundamentals (`G0` through `G6`) and the current `v2.1.0-beta` building blocks (`23 L1 operators OP_00..OP_22`, `7 C99 collectors COL_00..COL_06`, and the 3D Tetrahedron Pyramid AI `SBW2 v4`) of **enshark**, let us move into daily practice. The good news up front: in everyday use, you never have to worry about Pascal's Triangle, tetrahedron coordinates, bit-mixers, or spoke divisions. The built-in `SBW2 v4` AI and the MDL referee handle the entire analysis fully automatically—you simply pass in your file or folder, and **enshark** selects the optimal pipeline for every single data block.

### 3.1 The Four Essential Core Commands in Daily Use

For daily work with **enshark**, four self-explanatory primary commands suffice and can be invoked directly via the native console (`cli/enshark_cli.exe`) or from the `commands/` directory via `shark_pack.py`:

- **1. Compress a file or an entire folder losslessly (`-c` / `--compress`):**
  `enshark_cli.exe -c measurement_data.bin` *(or `python shark_pack.py -c measurement_data.bin`)*
  **enshark** reads the source file (or an entire directory tree including empty subdirectories), computes the cryptographic `SHA-512` anchor hash up front, scans the stream with the Gear-Hash CDC deduplicator and the `SBW2 v4` pyramid AI, automatically selects the best pipeline (`OP_00..OP_22` → `COL_00..COL_06`) via the MDL router, and writes the secured `.elp8` archive. Use `-o target.elp8` to specify a custom output path if desired.

- **2. Extract an archive bit-identically and verify it (`-x` / `--extract`):**
  `enshark_cli.exe -x measurement_data.bin.elp8` *(or `python shark_pack.py -x measurement_data.bin.elp8`)*
  The decompressor reads the `.elp8` file header and self-describing `SP20` chunk frames, reverses every selected transformation via the multi-core decoder, and automatically verifies at the end that the newly computed `SHA-512` fingerprint matches the stored anchor hash down to the final bit.

- **3. Encrypt an archive with Argon2id + XChaCha20-Poly1305 (`-e` / `--encrypt`):**
  `enshark_cli.exe -c confidential.csv -e` *(or `python shark_pack.py -c confidential.csv -e`)*
  First compresses the data ("Compress-then-Encrypt") and then encrypts the stream in compliance with the BSI password policy (at least 12 characters, uppercase/lowercase letters, digit, and special character) using `Argon2id` and `XChaCha20-Poly1305`.

![Figure 49](images/en_abb_49.png)

*Figure 3.1: Post-Quantum-Safe Vault & Cryptographic Integrity – Multi-stage security architecture combining memory-hard `Argon2id` key derivation, `XChaCha20-Poly1305` `AEAD` authenticated encryption, optional Bit-3 `HMAC-SHA512` origin sealing, and constant-time `SHA-512` (or `SHA-256` alternative) integrity verification.*

- **4. Run the built-in multi-stage self-test (`--self-test`):**
  `enshark_cli.exe --self-test --debug` *(or `python shark_pack.py --self-test --debug`)*
  Verifies the native C99 cores (`shark_math.dll`, `shark_worker.dll`, `shark_vault.dll`, and `SBW2 v4`), `SHA-512` container integrity, `XChaCha20-Poly1305` encryption, empty 0-byte files, and full directory tree compression and extraction (`ENSH`) within seconds.

**Key Additional Flags for Fine Control & Security:**

- **`-m fast` / `-m balanced` / `-m max` / `-m competition`:** Selects the operating profile—`fast` prioritizes maximum speed (4 levels, `D = 0..3`), `balanced` (default) uses all 23 operators and 7 collectors in balance (8 levels, `D = 0..7`, up to `Scale 16x`), `max` unlocks full table depth (16 levels, `D = 0..15`, `Scale 64x` + `LDR22`), and `competition` activates deterministic high-density mode (`64-MiB` chunks + `128-MiB` cross-chunk context).
- **`--key-file <keyfile>`:** Seals the archive with an additional 64-byte origin authentication tag (`HMAC-SHA512`, Bit-3 Origin Authentication Tag).
- **`-f` (`--force`):** Explicitly permits overwriting existing target files or target directories.
- **`--single-core` & `--use-vram`:** Restricts execution to 1 CPU core (`--single-core`) or optionally enables the GPU VRAM backend `G9_VRAM_CARAVAN` (`--use-vram`).
- **`-bi` (`--brain-info`):** Inspects the loaded `SBW2 v4` AI brain (`models/shark_brain_ffac90e6a48ad1e2.bin`), its sealed `PRV1` counter-proof manifest, and its `SHA-512` fingerprint.
- **`-u` (`--use-binary`):** Explicitly authorizes a user-trained `models/shark_brain_<FP16>.bin` whose `SHA-512` digest differs from the official release fingerprint (`OFFICIAL_SBW2_BRAIN_SHA512`).
- **`-p` (`--protocol`):** Prints the full multi-pipeline table (`Winning Cores`) in the summary report instead of the compact single-line `Champion Core` view.
- **`-s` (`--shorts [TERM]`):** Opens the interactive 5-page abbreviation and technical glossary directly in the terminal (`-s` to browse or search live via `/`, or e.g. `-s GRAY3` for direct lookup).
- **`-ed` (`--extra-debug`):** Enables developer audit mode with detailed controlling and memory trace logs.

### 3.2 Real-World Examples: Which Data Type Benefits How?

Depending on the origin of your data, **enshark** automatically selects different operators and collectors. Four typical everyday scenarios illustrate how this interplay works in practice:

- **Example 1: Industrial Controllers (PLCs) and Sensor Measurement Logs:**
  - **Starting situation:** A machine controller (such as a Siemens SIMATIC S7) logs temperature, pressure, or position values as 64-bit floating-point numbers (`LREAL` per `IEEE 754`) in an 8-byte cadence.
  - **What enshark does:** The `SBW2 v4` AI immediately detects the strict 8-byte heartbeat and activates 8-byte lane operators (`CURV1_8`, `PHASE4`) and wave collectors (`COL_05_VORTEX_WAVE` / `G6`). While leading bytes with constant magnitude are grouped onto calm tracks, differencing captures smooth measurement waves. The archive shrinks substantially—and remains audit-proof thanks to its `SHA-512` anchor.

- **Example 2: AI Models, Tensor Weights, and 3D Simulation Data:**
  - **Starting situation:** Large neural network weight tables (`.safetensors`, `FP32`/`FP16`) or spatial grid data (voxels) contain many small numerical values and spatial neighborhoods.
  - **What enshark does:** Depending on structure, `HELIX3D`, `TETRA3D`, `FP32`, and `BITPLANE` (Bit-Plane X-Ray Vision with Pascal's Triangle) engage alongside `COL_05_VORTEX_WAVE` or `COL_01_TEXT_RANS_CTX`. Calm upper bit sheets and exponent tracks are compressed to high density without losing a single decimal digit.

- **Example 3: Database Exports, Tables, and Source Code:**
  - **Starting situation:** Structured text files, log files, or tables repeat the same keywords and numeric patterns at short intervals.
  - **What enshark does:** Here `MTF256`, `TETRA3D`, and the word/tabular resonator (`COL_03_WORD_SONAR` including `SHARK_SONAR`) put their capabilities to work, converting recurring symbol sequences and vertical table columns into highly compressible symbol and zero runs.

- **Example 4: Already Compressed Media (`ZIP`, `MP4`, `JPG`) or Encrypted Vaults:**
  - **Starting situation:** You compress a folder containing measurement logs alongside already heavily compressed videos or encrypted files.
  - **What enshark does:** During the 16-KiB noise check, the router immediately recognizes that encrypted or pre-compressed blocks cannot be shrunk further. For those specific blocks, it shifts instantaneously into direct passthrough (`COL_00_RAW_BYPASS` / Gear `G0`), passes them through `1:1` with zero wasted time, and still protects them with the full cryptographic anchor hash of the `.elp8` container.

### 3.3 Built-In Safety Shields in Daily Operation

To prevent accidental data loss from user error or corrupted files downloaded from the internet, **enshark** enforces the strict safety rules of the `.elp8` specification:

- **Atomic Quarantine During Decompression:** **enshark** always writes extracted data into a protected, hidden temporary file first. Only once every block has been completely restored and the cryptographic anchor hash matches 100 percent is the file promoted to its target destination. If a transmission error occurred, you never end up with a silently corrupted file.
- **Protection Against Accidental Overwrites:** **enshark** automatically refuses to overwrite the source file directly and overwrites existing target files only when you explicitly authorize it (`-f` / `--force`).
- **Protection Against "Decompression Bombs":** Because both the exact original size and the permitted chunk size are anchored inside the `.elp8` header, the decompressor aborts immediately if a tampered archive attempts to flood system memory uncontrollably.

## CHAPTER 4: POSITIONING, STRENGTH PROFILE & PHYSICAL LIMITS

After looking at practical operation, every user and technical reader naturally asks: where lies the distinct added value of **enshark (`v2.1.0-beta`, `CODENAME: EULNO`)** compared to conventional single-algorithm archivers—and where do the immovable limits of data compression lie?

### 4.1 Positioning Relative to Classic Dictionary Archivers

Classic general-purpose archivers operate predominantly according to a single fixed principle (usually a sliding-window dictionary search): they scan the data stream for recurring character strings and replace repetitions with a short reference to an earlier occurrence.

In structured numerical spaces, 64-bit sensor logs, multidimensional matrices, or AI weights, however, a pure text dictionary search frequently hits limits because identical numbers rarely recur as long exact byte strings, instead varying smoothly or sitting at fixed cadence intervals (e.g., every 8 bytes). This is precisely where **enshark** complements the classic world:

- **Structural Pre-Ordering & AI Routing Ahead of Entropy Coding:** **enshark** does not replace proven entropy coding; instead, via the deterministic `SBW2 v4` AI brain, the 23 bijective 32-KiB operators (`OP_00..OP_22`), and the 7 native C99 collectors (`COL_00..COL_06`), it places a geometric, combinatorial, neural, and ring-arithmetic preprocessing stage ahead of it that makes hidden order visible in the first place.
- **Active Integrity Anchor Instead of a Passive Checksum:** Whereas classic formats merely append a checksum at the end of a file, the `.elp8` format couples the cryptographic fingerprint (`SHA-256` / `SHA-512`) directly to wheel geometry and enforces an atomic quarantine check during decompression.
- **Deliberate Specialization Instead of a One-Size-Fits-All Tool:** On plain prose, highly tuned dictionary archivers often already operate close to the optimum; **enshark** delivers its distinctive strength wherever number sequences, 8-byte cadences, sparse bit-planes, 2D tables, or three-dimensional neighborhoods dominate—while also achieving `20.03%` (`199.44 MB`) on full 1 GB multilingual XML streams (`enwik9`) under `--mode competition`.

### 4.2 Physical and Mathematical Limits (The Shannon Limit)

Throughout the history of computer science, claims have repeatedly surfaced that any arbitrary file can be compressed over and over again indefinitely. Mathematics proves with incorruptible clarity, however, that this is impossible—and **enshark** respects these boundaries without restriction:

- **The Pigeonhole Principle:**
  If you place 100 pigeons into 99 pigeonholes, at least two pigeons must share the same hole. Translated into computer science, this means: no lossless algorithm in the world can shrink *every* possible file without two different original files producing the exact same archive—which would make unambiguous decompression impossible. Whenever one file becomes smaller, another must inevitably remain the same size or grow minimally.

- **Shannon Entropy (True Information Content):**
  The founder of information theory, Claude Shannon, proved in 1948 that every data source possesses a fixed lower bound for lossless compression: its entropy. If a file already consists of genuine random noise or is properly encrypted (such as an AES vault or a finished MP4 video), each byte carries the maximum possible `8 bits` of unpredictable information. Any further reduction is then physically and mathematically impossible.

- **enshark's Honest Answer (Raw Bypass / Gear G0):**
  Rather than fighting against these natural laws and inflating random data through futile computation, **enshark** identifies incompressible blocks right during the 16-KiB noise check and passes them through unmodified `1:1` via `COL_00_RAW_BYPASS` (Gear `G0`). In the worst case, the archive therefore remains virtually the same size as the original—while still benefiting from the full cryptographic protection of the `.elp8` container.

---

## APPENDIX: GLOSSARY & INDEX OF TECHNICAL STANDARDS

- **`AEAD` (Authenticated Encryption with Associated Data):**
  Authenticated stream encryption (`Argon2id` + `XChaCha20-Poly1305` `secretstream`, `-e` flag) guaranteeing both confidentiality of compressed payloads and tamper detection across header and frame metadata.

- **Anchor Hash (Security Anchor):**
  A cryptographic fingerprint (`SHA-256` or `SHA-512`) that **enshark** computes over the entire original file prior to compression and stores inside the header of the `.elp8` archive. It serves a dual purpose: first, it determines the starting spoke (`S₀`) of the Wheel-8 spiral; second, the decompressor uses it to verify the integrity of the reconstructed file down to the final bit.

- **ARM / x86 (CPU Architectures):**
  The two primary architectural families of modern computer processors (x86 powers most Windows PCs and laptops; ARM powers smartphones, tablets, and modern Mac computers). Because **enshark** operates strictly without floating-point numbers, the software produces bit-identically matching results across both processor worlds.

- **ASCII (American Standard Code for Information Interchange):**
  A classic character-encoding standard mapping letters, digits, and control characters to fixed numeric values. Inside the `.elp8` archive, the four ASCII characters `"ELP8"` at the very beginning of the file act as identifying "Magic Bytes" so the archive format is recognized immediately.

- **Atomic Quarantine:**
  A safety mechanism during decompression: **enshark** initially writes reconstructed data into an invisible, isolated temporary file. Only after all blocks have been completely extracted and the verification hash matches the stored anchor hash exactly is the file released at its target destination in a single atomic step.

- **`B0_SHARK_DATA_MARKER` (Causal Data-Marker Scout):**
  First-stage causal stream scanner (`dll/shark_data_marker.c`) partitioning input streams bijectively into compact 4-byte spans `[uint24_le len, uint8 action_id]` (∑ L_j = N) with verified MDL net byte savings.

- **`B1_SHARK_VORTEX` (4-Lane Helix & Wave Booster):**
  Native C99 compression booster (`dll/shark_vortex.c`) that automatically detects recurring byte-lane cadences (S ∈ {1, 2, 3, 4}, including 32-bit `FP32` AI tensor weights) via pure-integer stride ranking and applies multi-order wave prediction over ℤ/256ℤ ahead of `rANS-256` coding.

- **`B2_SHARK_HOLO_PYRRHA` (4-Vertex Pyramid Macro-Scout):**
  Shift-invariant macro-deduplicator (`dll/shark_holo_pyrrha.c`, stream magic `PYR3`) identifying recurring macro-blocks across multi-gigabyte streams in constant `O(1)` RAM via a compressed 3-column reference matrix.

- **Big-Endian (Network Byte Order):**
  A standardized byte-storage order for multi-byte numbers in computing in which the most significant byte (the "coarse head" of the number) always comes first. All numeric fields in the `.elp8` file header adhere to this uniform standard.

- **Bijection / Bijective Mapping:**
  A mathematical term for a strictly reversible one-to-one correspondence (like an exact jigsaw puzzle). Every element of the original file corresponds to exactly one element in the processed block—and vice versa. This mathematically guarantees that no information is ever lost during compression or decompression.

- **Bit & Byte:**
  The bit (short for "Binary Digit") is the smallest unit of digital information and knows only two states: `0` (OFF) or `1` (ON). Eight bits together form one byte, capable of representing exactly `256` distinct states (the integers from `0` to `255`).

- **`CDC` Deduplicator (`dll/shark_deduplicate.c`):**
  Phase-free 32-byte Gear-Hash anchor scanner (*Content-Defined Chunking*) with an 8-way hash table and bidirectional 64-bit word match expansion detecting recurring data blocks during stream ingestion.

- **Chunk (Data Block):**
  A manageable segment of a larger file. By default, **enshark** divides input files into `1-MiB` to `16-MiB` chunks so the MDL router can independently select the best compression pipeline for each section.

- **CLI (Command Line Interface):**
  The command line (Command Prompt or Terminal) through which programs like **enshark** can be controlled rapidly, directly, and without graphical overhead via text commands or integrated into automated workflows (scripts).

- **Combinadics:**
  A mathematical numbering method from combinatorics. Using Pascal's Triangle, it assigns every possible arrangement of `k` ones in a bit row a unique rank index—and maps it back just as uniquely during decompression.

- **CPU (Central Processing Unit):**
  The main processor of a computer that executes all arithmetic and control instructions.

- **Decompression Bomb:**
  A maliciously crafted, tiny archive that intentionally generates gigantic amounts of data upon extraction to crash a computer's memory. **enshark** prevents this by rigidly bounding both the exact original size and maximum chunk size inside the `.elp8` header.

- **Ed25519 / HMAC-SHA512 (Origin Authentication Seal):**
  Modern cryptographic signature and authentication algorithms. In the `.elp8` format, they can optionally be embedded as a `64-byte` "Origin Authentication Tag" in the file header to safeguard not only data integrity, but also sender authenticity.

- **`.elp8` / `.elp3d` (EULNO Layered Protocol, Modulus 8):**
  **enshark**'s open binary container format for losslessly compressed archives (`.elp8`, using Wheel-8 sector alignment) as well as the reserved sister format for three-dimensional tensor and spatial-grid datasets (`.elp3d`), specified in IETF Internet-Draft `draft-heilos-eulno-elp8-00`.

- **`ENSH` (enshark Directory Bundler):**
  **enshark**'s lossless 16-byte aligned directory bundling format (`commands/shark_ensh_stream.py`), aligning entire directory trees—including empty subdirectories—and pre-compacting them via `SHA-512` duplicate deduplication (`ENTRY_REF`), embedded sub-file slicing (`ENTRY_SLICE`), and 2nd-order audio smoothing (`ENTRY_WAV_D2`).

- **Flags (Status Switches):**
  Individual bits inside a control field in the file header that act like tiny toggle switches enabling or disabling specific features (such as whether the counter-rotating spiral wheel or a digital origin signature is active).

- **`FWHT` (Fast Walsh-Hadamard Transform):**
  A fast, purely integer orthogonal transform (requiring no floating-point numbers or trigonometry) operating across 64 dimensions in Gear `G11` (`G11_CALM_WORD_AI`) to decorrelate complex bit dependencies ahead of probability refinement.

- **`G13_SHARK_TENSOR_AI` (64-KiB Holospace Tensor Compressor):**
  The thirteenth compression gear (`dll/shark_tensor_ai.c`, format tag `GH13`), partitioning structured records and AI model weights (`.safetensors`, `FP32`, `FP16`) into closed 64-KiB Holospace zones, splitting them along their dominant stride into exponent and mantissa planes, and encoding each plane via pure-integer MDL coding (`0 Float`, `0 VRAM`).

- **GB (Gigabyte):**
  Storage unit for large amounts of data: in the decimal system, `1 gigabyte` equals `1,000 megabytes` (`1 billion bytes`).

- **Geodesic (Shortest Ring Distance):**
  The shortest path between two points on a curved surface or circle. On **enshark**'s 256-hour clock, the algorithm always selects the shorter step forward or backward between two byte values (at most `−128` to `+127`) to avoid artificial jumps across the wrap-around point (`255 ↔ 0`).

- **Header (File or Block Header):**
  The strictly standardized preamble at the beginning of a file or data block. It contains no payload data, but rather the "profile sheet" for the decompressor (such as file type, original size, selected pipeline, and checksum).

- **IANA (Internet Assigned Numbers Authority):**
  The international coordinating body managing globally unique technical identifiers on the internet—including official media type designations such as `application/elp8`.

- **IEEE 754 (Standard for Floating-Point Arithmetic):**
  International industry standard published by the *Institute of Electrical and Electronics Engineers* (first released in 1985, currently `IEEE 754-2019`) defining how processors represent and round floating-point decimals in binary. **enshark** strictly excludes IEEE 754 operations across its entire arithmetic engine to make rounding errors and hardware discrepancies between different CPU architectures (such as x86 and ARM) mathematically impossible.

- **IETF / RFC Internet-Draft:**
  The *Internet Engineering Task Force* (`IETF`) is the international standards body developing open internet and protocol standards (published as "Requests for Comments," or `RFC`s). An "Internet-Draft" (such as `draft-heilos-eulno-elp8-00`) is the official technical specification draft along that path.

- **KB vs. KiB (Kilobyte vs. Kibibyte):**
  Two counting conventions exist in computing: `1 kilobyte (KB)` stands for a round `1,000 bytes` in the decimal system. Because computers calculate in powers of two, `1 kibibyte (KiB)` equals exactly `2¹⁰ = 1,024 bytes` (so `16 KiB` is `16,384 bytes`, and `32 KiB` is `32,768 bytes`).

- **Latent Space & Tensor:**
  Terms from artificial intelligence: a tensor is a multidimensional numerical grid (the generalization of a table into three or more dimensions). *Latent space* refers to the internal mathematical space of an AI model in which related features lie spatially close together.

- **`LFU` (Least Frequently Used / VIP Cache):**
  A cache management strategy in which rarely accessed entries are evicted in favor of heavily recurring "regular" patterns. At the apex of the Triple-Pyramid in Gear `G12`, a 512-slot VIP-LFU cache keeps the highest-priority patterns immediately ready.

- **`LTM` (Long-Term Memory):**
  A high-capacity associative lookup table capable of recalling patterns appearing much earlier in the data stream. In Gear `G12`, a 16-byte aligned 21-bit LTM (`2,097,152` entries) forms the broad foundation of the Triple-Pyramid.

- **LREAL (64-Bit Floating-Point Number in Industrial Automation):**
  Data type in Programmable Logic Controllers (`PLC`s, such as Siemens SIMATIC S7) that stores high-precision sensor and measurement values according to `IEEE 754` across `8 consecutive bytes` (`64 bits`) in memory.

- **Magic Bytes (Signature Bytes):**
  A fixed sequence of bytes at the very beginning of a file (in **enshark**, the four characters `"ELP8"`) by which operating systems and programs unambiguously identify the file format—independent of its file extension.

- **MB vs. MiB (Megabyte vs. Mebibyte):**
  Analogous to `KB` and `KiB`, `1 megabyte (MB)` stands for `1,000,000 bytes`, whereas `1 mebibyte (MiB)` encompasses exactly `2²⁰ = 1,048,576 bytes` (`1,024 kibibytes`).

- **MDL (Minimum Description Length):**
  A foundational principle of information theory: among several valid descriptions of the same data, the best one is the description that requires the least total storage space. In **enshark**, the MDL router selects the pipeline with the smallest byte output for each block according to this principle.

- **Modulo (Modular Arithmetic, e.g., `mod 256` or `mod 8`):**
  Calculating on a closed circular dial (like a clock). Under `mod 256`, numbers wrap back to `0` after `255`; under `mod 8` (the Wheel-8 spiral), spoke numbers `0` through `7` repeat cyclically in a loop.

- **MTF (Move-To-Front):**
  A transform that works like a stack of books: every symbol read is immediately placed on top at position 0. Whenever specific symbols recur frequently, long sequences of zeros and small rank indices emerge.

- **Nibble (Half-Byte):**
  A group of `4 bits`—exactly half a byte. A nibble can represent `16` distinct values (`0` to `15`, or hexadecimal `0` to `F`). Every byte consists of an upper (*high*) nibble and a lower (*low*) nibble.

- **Pascal's Triangle:**
  A classic number triangle from combinatorics (named after Blaise Pascal) in which every entry is the sum of the two numbers diagonally above it. In Gear `G4` (and `BITPLANE`), **enshark** uses it as a compact `17-kilobyte` lookup table to map 64-bit rows losslessly into compact rank indices.

- **`PE-BCJ` (Portable Executable Branch/Call/Jump Normalizer):**
  Bijective pre-filter (`dll/shark_pe_normalizer.c`, operator `E8E9`) normalizing relative x86/x86-64 `0xE8` / `0xE9` call and jump offsets inside `.exe` and `.dll` binaries to absolute target addresses closed over ℤ/2³²ℤ.

- **`Pre-Inflate` (`EZIP` — RFC-1951 Container Filter):**
  Headerless C99 container pre-filter (`dll/shark_preinflate.c`) that reversibly unfolds embedded `Deflate` streams inside `ZIP`, `DOCX`, `XLSX`, `PPTX`, `JAR`, and `APK` files and reconstructs the exact original archive bit-identically (`SHA-512` verified) upon extraction.

- **`rANS` (Range Asymmetric Numeral Systems):**
  A modern, patent-free entropy coding method that encodes entire symbol probabilities (256-ary or binary) into a single integer state value, approaching the theoretical Shannon limit. **enshark** uses deterministic C99 `rANS` across all entropy collectors (`COL_01..COL_06`).

- **Raw Bypass (Direct Pass, `COL_00_RAW_BYPASS` / Gear G0):**
  Unmodified `1:1` pass-through of a data block without compression attempts. Activated whenever data consists of pure random noise or is already optimally compressed, preventing artificial file expansion.

- **`SBW1` (Shark Brain Weights v1):**
  The 128-byte `SHA-512`-authenticated binary weight format (`shark_brain.bin`) of the early deterministic AI brain (`commands/shark_ai_brain.py`), executing a quantized `Q16` MLP (`28 → 32 ReLU → 90`) to compile a complete `O(1)`-RAM execution plan (`MasterPlan`) prior to worker launch (specified in `docs/manual/ENSHARK_SPEC_AI_BRAIN_EN.md` and `ENSHARK_SPEC_AI_BRAIN_DE.md`).

- **`SBW2` & `PRV1` (`Shark Brain Weights v2` · 3D Tetrahedron Pyramid):**
  Current AI weight format in **enshark `v2.1.0-beta`** (`models/shark_brain_ffac90e6a48ad1e2.bin`): pure-integer `Q16` neural network (`36 → 64 → 486` across 162 actions) spanning 3 specialized experts (`KI_NEG`, `KI_NEU`, `KI_POS` + `KI_APEX`), sealed by the `PRV1` counter-proof manifest and a 64-byte `SHA-512` signature (`enshark_cli.exe -bi`).

- **`SBW2-IQ-BENCH-V1` (Deterministic Integer Intelligence Benchmark):**
  Standardized pure-integer evaluation suite (ℤ, `0 Float`, scale `[70 .. 170]`) across 20 reference vectors (8 gold domains, 8 structural holdouts, and 4 anti-overfitting vectors seeded from the candidate binary's `SHA-512` digest), measuring oracle efficiency, real C99 byte savings, bypass accuracy, and singing-bowl vitality.

- **SHA-256 & SHA-512 (Secure Hash Algorithm):**
  Globally recognized cryptographic hash functions that compute a unique fixed-length digital fingerprint (`256 bits = 32 bytes` or `512 bits = 64 bytes`) from an arbitrarily large file. Altering even a single bit in the file changes the fingerprint completely.

- **Shannon Entropy:**
  A measure named after mathematician Claude Shannon quantifying the information content and disorder (randomness) of a data sequence. The higher the entropy (at most `8 bits` per byte for pure noise), the less a file can be reduced losslessly.

- **`SP20` (`Stream Pipeline v2.0 Frame`):**
  Self-describing chunk frame header (`b"SP20" + n_ops + col_id + ops`) in **enshark `v2.1.0-beta`** pairing multi-step bijective operator chains (`OP_00..OP_22`, depth `1..8`) with any of the 7 native C99 entropy collectors (`COL_00..COL_06`).

- **Split-Probe (32-KiB Test Drive):**
  A rapid pre-test method in **enshark** combining `16 KiB` from the start and `16 KiB` from the middle of a data block to evaluate specialist transforms realistically without being misled by silent lead-ins (such as in audio tracks).

- **Stride:**
  The fixed byte step distance with which **enshark** jumps across linear memory (e.g., `s = 1` for the immediate neighbor, `s = 32` for a table row, or `s = 512` for an entire 3D slice).

- **Tetrahedron (3-Simplex):**
  A pyramid with a triangular base and four corner vertices in total. It is geometrically the smallest genuine three-dimensional spatial polytope. In Gear `G3` (`TETRA3D`), **enshark** decomposes small `2×2×2` data cubes into two such four-point pyramids.

- **Voxel (Volume Pixel):**
  A three-dimensional data point on a spatial grid—the volumetric counterpart to a two-dimensional picture element (pixel).

- **XOR (Exclusive OR, Symbol ⊕):**
  A fundamental bitwise logical operation: comparing two bits yields `1` when the two bits differ (`0` and `1`), and `0` when they match (`0` and `0`, or `1` and `1`). Its key advantage: applying `XOR` twice with the same value restores the exact original value.

- **ZigZag Coding:**
  A bijective renumbering scheme mapping positive and negative integers alternatingly onto non-negative integers (`0 → 0`, `−1 → 1`, `+1 → 2`, `−2 → 3`, `+2 → 4` …), ensuring that small deviations around zero always yield small byte values.


---


### Note on Documentation & Quality Assurance

This functional reference and all included diagrams have been compiled, reviewed, and illustrated with the utmost care to explain the architecture of **enshark**  and the `.elp8` format as clearly and accurately as possible. Because this project is under active, continuous development, occasional typos, visual oversights, or labeling discrepancies cannot be completely ruled out despite thorough review.


