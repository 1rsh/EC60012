@echo off
:: run_windows.bat — PVM 3.4.6 Parallel Matrix Multiplication
:: Requires: Docker Desktop for Windows
:: Double-click this file to run, or execute from Command Prompt.

title PVM 3.4.6 - Parallel Matrix Multiplication
setlocal

echo.
echo =================================================
echo   PVM 3.4.6 -- Parallel Matrix Multiplication
echo =================================================
echo.

:: ── check Docker ─────────────────────────────────────────────────────
echo [1/4] Checking Docker...
docker --version >nul 2>&1
if %ERRORLEVEL% neq 0 (
    echo.
    echo  ERROR: Docker not found.
    echo         Install Docker Desktop from:
    echo         https://www.docker.com/products/docker-desktop
    echo.
    pause
    exit /b 1
)
for /f "tokens=*" %%v in ('docker --version') do echo        %%v

docker info >nul 2>&1
if %ERRORLEVEL% neq 0 (
    echo.
    echo  ERROR: Docker daemon is not running.
    echo         Please start Docker Desktop and try again.
    echo.
    pause
    exit /b 1
)

:: ── build image ───────────────────────────────────────────────────────
echo.
echo [2/4] Building Docker image (pvm346)...
echo       Downloads PVM 3.4.6 and compiles it -- takes a few minutes first time.
echo.
docker build -t pvm346 .
if %ERRORLEVEL% neq 0 (
    echo.
    echo  ERROR: docker build failed. See output above.
    echo.
    pause
    exit /b 1
)
echo.
echo       Image built successfully.

:: ── output directory ─────────────────────────────────────────────────
echo.
echo [3/4] Preparing output directory...
if not exist output mkdir output
echo       Results will appear in: %CD%\output\

:: ── run cluster ───────────────────────────────────────────────────────
echo.
echo [4/4] Starting PVM cluster (1 master + 3 worker containers)...
echo       Matrix: 4096 x 4096   Workers: 4   Seed: 42
echo.
docker compose up --abort-on-container-exit

:: ── done ─────────────────────────────────────────────────────────────
echo.
echo =================================================
echo   Done!
echo.
if exist output\matrix_c.txt (
    echo   Output files written to %CD%\output\
    dir /b output\matrix_*.txt
) else (
    echo   WARNING: output\matrix_c.txt not found.
    echo   Check the logs above for errors.
)
echo =================================================
echo.
pause
