@echo off
rem Instala el ajedrez en Windows (para probar en la computadora). Doble clic o, en una
rem terminal dentro de la carpeta del repositorio:  instalar.bat
rem Crea .venv, compila el motor en C++ (modulo "ajedrez") e instala PySide6.
rem Hace falta Python 3.9+ y "Build Tools for Visual Studio" con "Desarrollo para el
rem escritorio con C++" (para compilar el motor). Despues, para jugar: jugar.bat
setlocal
chcp 65001 >nul
cd /d "%~dp0"

rem Usa "python" si funciona (no el acceso directo de la Microsoft Store); si no, "py -3".
set "PY=python"
python -c "import sys" >nul 2>nul
if errorlevel 1 set "PY=py -3"

echo.
echo ==^> Preparando el entorno virtual (.venv)
if not exist ".venv\Scripts\python.exe" (
    %PY% -m venv .venv || goto :fallo
)
".venv\Scripts\python.exe" -m pip install --upgrade --quiet pip || goto :fallo

echo.
echo ==^> Compilando e instalando el motor en C++ (modulo "ajedrez")
".venv\Scripts\python.exe" -m pip install --upgrade . || goto :compilador

echo.
echo ==^> Instalando PySide6 (interfaz grafica)
".venv\Scripts\python.exe" -m pip install --upgrade -r interfaz_grafica\requirements.txt || goto :fallo

echo.
echo ==^> Comprobando la instalacion
".venv\Scripts\python.exe" -c "import ajedrez, PySide6; print('Motor y PySide6', PySide6.__version__, 'listos')" || goto :fallo

echo.
echo Listo. Para jugar: jugar.bat
if "%~1"=="" pause
exit /b 0

:compilador
echo.
echo No se pudo compilar el motor. Revise que este instalado "Build Tools for Visual Studio"
echo con la carga de trabajo "Desarrollo para el escritorio con C++".
:fallo
echo.
echo La instalacion fallo; revise el mensaje de arriba.
if "%~1"=="" pause
exit /b 1
