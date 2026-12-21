@echo off
rem Abre la interfaz del ajedrez en Windows. Si todavia no se instalo, corre instalar.bat.
setlocal
cd /d "%~dp0"
".venv\Scripts\python.exe" -c "import ajedrez, PySide6" >nul 2>nul
if errorlevel 1 (
    call instalar.bat sin-pausa || exit /b 1
)
start "" ".venv\Scripts\pythonw.exe" interfaz_grafica\main.py
