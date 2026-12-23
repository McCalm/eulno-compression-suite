@echo off
setlocal
cd /d "%~dp0"

where gcc >nul 2>&1
if not errorlevel 1 (
    echo [BUILD] Compiling cli\enshark_cli.exe with GCC C99...
    set RES_OBJ=
    if exist "eulno_shark.ico" (
        where windres >nul 2>&1
        if not errorlevel 1 (
            windres enshark_cli.rc -O coff -o enshark_cli.res
            if not errorlevel 1 set RES_OBJ=enshark_cli.res
        )
    )
    gcc -std=c99 -march=x86-64 -mtune=generic -mno-avx -mno-avx2 -O3 -mthreads -Wall -Wextra -Wpedantic -Werror -s enshark_cli.c %RES_OBJ% -o enshark_cli.exe
    if errorlevel 1 (
        if exist "enshark_cli.res" del /q "enshark_cli.res"
        echo [ERROR] GCC build failed!
        exit /b 1
    )
    if exist "enshark_cli.res" del /q "enshark_cli.res"
    echo [OK] Built cli\enshark_cli.exe successfully!
    exit /b 0
)

echo [ERROR] GCC not found in PATH!
exit /b 1
