@echo off
rem waveod Studio: the PC app of the waveod firmware, from the sources.
rem Arguments go to the app, e.g.  waveod-studio.bat --emu ..\out\QME-200_waveod.bin
rem Needs uv (https://docs.astral.sh/uv/): it brings the Python and the packages of ..\pyproject.toml.
setlocal
cd /d "%~dp0"

where uv >nul 2>nul
if errorlevel 1 (
    echo O uv nao foi encontrado: instale com  powershell -c "irm https://astral.sh/uv/install.ps1 | iex"
    echo e rode de novo.
    pause
    exit /b 1
)

uv run --project "%~dp0.." python -m waveod_studio %*
if errorlevel 1 pause
