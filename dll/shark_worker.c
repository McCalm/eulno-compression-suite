/* ==============================================================================
 * FILE:         dll/shark_worker.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * CODENAME:     EULNO
 * PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
 * MODULE:       Master C99 Entropy Collector Unity-Build Entry Point (shark_worker.dll)
 * VERSION:      v2.1.0-beta
 * DATE:         2026-12-23 04:18
 *
 * DESCRIPTION:  Central single-translation-unit (unity-build) master script that
 *               imports the shared internal header (dll/shark_worker_internal.h)
 *               and all modular native C99 entropy collectors (dll/shark_col_01.c
 *               through dll/shark_col_06.c) in dependency order to compile the
 *               worldwide AVX-safe shared library shark_worker.dll (§ 15).
 *
 *               Build Command (§ 15):
 *               gcc -std=c99 -march=x86-64 -mtune=generic -mno-avx -mno-avx2
 *                   -Wall -Wextra -Werror -O3 -shared -o shark_worker.dll shark_worker.c
 * ============================================================================== */

#include "shark_worker_internal.h"
#include "shark_col_01.c"
#include "shark_col_02.c"
#include "shark_col_03.c"
#include "shark_col_04.c"
#include "shark_col_05.c"
#include "shark_col_06.c"
