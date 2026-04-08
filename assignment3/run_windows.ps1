# run_windows.ps1 — PVM 3.4.6 Parallel Matrix Multiplication
# Requires: Docker Desktop for Windows (https://www.docker.com/products/docker-desktop)
#
# Usage (from PowerShell):
#   Set-ExecutionPolicy -Scope CurrentUser -ExecutionPolicy RemoteSigned
#   .\run_windows.ps1
#
# Or right-click the file → "Run with PowerShell"

$ErrorActionPreference = "Stop"

Write-Host ""
Write-Host "=================================================" -ForegroundColor Cyan
Write-Host "  PVM 3.4.6 — Parallel Matrix Multiplication" -ForegroundColor Cyan
Write-Host "=================================================" -ForegroundColor Cyan
Write-Host ""

# ── check Docker is available ─────────────────────────────────────────
Write-Host "[1/4] Checking Docker..." -ForegroundColor Yellow
try {
    $dockerVersion = docker --version 2>&1
    Write-Host "      $dockerVersion" -ForegroundColor Green
} catch {
    Write-Host "ERROR: Docker not found." -ForegroundColor Red
    Write-Host "       Install Docker Desktop from https://www.docker.com/products/docker-desktop" -ForegroundColor Red
    Read-Host "Press Enter to exit"
    exit 1
}

# ── check Docker daemon is running ────────────────────────────────────
try {
    docker info > $null 2>&1
} catch {
    Write-Host "ERROR: Docker daemon is not running." -ForegroundColor Red
    Write-Host "       Please start Docker Desktop and try again." -ForegroundColor Red
    Read-Host "Press Enter to exit"
    exit 1
}

# ── build image ───────────────────────────────────────────────────────
Write-Host ""
Write-Host "[2/4] Building Docker image (pvm346)..." -ForegroundColor Yellow
Write-Host "      This downloads PVM 3.4.6 and compiles it — takes a few minutes on first run."
docker build -t pvm346 .
if ($LASTEXITCODE -ne 0) {
    Write-Host "ERROR: docker build failed." -ForegroundColor Red
    Read-Host "Press Enter to exit"
    exit 1
}
Write-Host "      Image built successfully." -ForegroundColor Green

# ── create output directory ───────────────────────────────────────────
Write-Host ""
Write-Host "[3/4] Preparing output directory..." -ForegroundColor Yellow
New-Item -ItemType Directory -Force -Path "output" | Out-Null
Write-Host "      Matrix files will be written to: $((Get-Location).Path)\output\" -ForegroundColor Green

# ── run cluster ───────────────────────────────────────────────────────
Write-Host ""
Write-Host "[4/4] Starting PVM cluster (1 master + 3 worker containers)..." -ForegroundColor Yellow
Write-Host "      Matrix size: 4096 x 4096, Workers: 4, Seed: 42"
Write-Host ""
docker compose up --abort-on-container-exit
if ($LASTEXITCODE -ne 0) {
    Write-Host ""
    Write-Host "WARNING: docker compose exited with code $LASTEXITCODE" -ForegroundColor Yellow
}

# ── done ─────────────────────────────────────────────────────────────
Write-Host ""
Write-Host "=================================================" -ForegroundColor Cyan
Write-Host "  Done!" -ForegroundColor Green
Write-Host ""

$outputPath = "$((Get-Location).Path)\output"
if (Test-Path "$outputPath\matrix_c.txt") {
    Write-Host "  Output files:" -ForegroundColor Green
    Get-ChildItem -Path $outputPath -Filter "matrix_*.txt" |
        ForEach-Object { Write-Host "    $($_.FullName)  ($([math]::Round($_.Length/1MB, 1)) MB)" }
} else {
    Write-Host "  No output files found in $outputPath" -ForegroundColor Yellow
    Write-Host "  Check the logs above for errors." -ForegroundColor Yellow
}

Write-Host ""
Write-Host "=================================================" -ForegroundColor Cyan
Read-Host "Press Enter to exit"
