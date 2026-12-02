@echo off
rem waveod Studio, the new interface (GRID screen): the page of ui\ in a pywebview window.
rem Arguments go to the app, e.g.
rem     waveod-studio-web.bat                                   the pedal on USB
rem     waveod-studio-web.bat --emu ..\out\QME-200_waveod.bin   the firmware in the emulator
rem The page is built again (npm run build) when a file of ui\src is newer than the build.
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

rem the Python and the packages (pywebview: the window) of ..\pyproject.toml, in ..\.venv
uv sync --project "%~dp0.." --quiet
if errorlevel 1 (
    echo Nao foi possivel preparar o ambiente Python ^(uv sync^).
    pause
    exit /b 1
)

rem the page: built when missing or older than its sources
set "BUILD="
if not exist "waveod_studio\web\index.html" set "BUILD=1"
if not defined BUILD (
    powershell -NoProfile -Command "$b = (Get-Item 'waveod_studio\web\index.html').LastWriteTime; if (Get-ChildItem 'ui\src','ui\index.html','ui\package.json' -Recurse -File | Where-Object { $_.LastWriteTime -gt $b }) { exit 1 }" >nul 2>nul
    if errorlevel 1 set "BUILD=1"
)
if defined BUILD (
    where npm >nul 2>nul
    if errorlevel 1 (
        if not exist "waveod_studio\web\index.html" (
            echo A pagina ainda nao foi gerada e o Node.js nao foi encontrado.
            echo Instale o Node.js 20 ou mais novo de nodejs.org e rode de novo.
            pause
            exit /b 1
        )
        echo Node.js nao encontrado: usando a pagina gerada antes.
    ) else (
        echo Gerando a pagina...
        pushd ui
        if not exist "node_modules" call npm install --no-fund --no-audit
        call npm run build --silent
        if errorlevel 1 echo Falha ao gerar a pagina: usando a anterior, se houver.
        popd
        if not exist "waveod_studio\web\index.html" (
            echo Falha ao gerar a pagina.
            pause
            exit /b 1
        )
    )
)

uv run --project "%~dp0.." python -m waveod_studio --web %*
if errorlevel 1 pause
