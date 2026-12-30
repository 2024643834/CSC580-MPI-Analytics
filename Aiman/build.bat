@echo off
rem Builds into bin\. Uses MSVC (cl) if available, otherwise g++.
rem For cl, open "x64 Native Tools Command Prompt for VS" first.
setlocal
cd /d "%~dp0"
if not defined MSMPI_INC (
    echo ERROR: MS-MPI SDK not found. Install msmpisdk.msi and reopen this window.
    exit /b 1
)
if not exist bin mkdir bin
rem MSMPI_INC ends with a backslash, and \" would escape the quote, hence the dot.
where cl >nul 2>nul
if %errorlevel%==0 (
    for %%P in (generate_dataset validate_dataset test_distribution) do (
        cl /nologo /EHsc /O2 /std:c++17 src\%%P.cpp /I "%MSMPI_INC%." /Fo:bin\ /Fe:bin\%%P.exe /link "%MSMPI_LIB64%msmpi.lib" || exit /b 1
    )
) else (
    for %%P in (generate_dataset validate_dataset test_distribution) do (
        g++ -std=c++17 -O2 -Wall -Wextra -static src\%%P.cpp -I "%MSMPI_INC%." "%MSMPI_LIB64%msmpi.lib" -o bin\%%P.exe || exit /b 1
    )
)
echo Build OK
