#!/usr/bin/env bash
# Instala el ajedrez en la Raspberry Pi 5 (Raspberry Pi OS Bookworm, 64 bits) o en
# cualquier Linux con apt (Debian, Ubuntu). Se corre una sola vez, desde la carpeta del
# repositorio:
#
#     ./instalar.sh          (o: bash instalar.sh)
#
# Qué hace, en orden:
#   1. Instala con apt lo que falte del sistema: compilador de C++, CMake, venv de Python y
#      las bibliotecas que Qt necesita para abrir ventanas.
#   2. Crea el entorno virtual .venv dentro del repositorio. Raspberry Pi OS no deja usar
#      pip fuera de un entorno virtual (error "externally-managed-environment").
#   3. Compila el motor en C++ y lo instala en .venv como el módulo "ajedrez".
#   4. Instala PySide6 (la interfaz gráfica) en .venv.
#   5. Comprueba que todo importa y agrega "Ajedrez" al menú de aplicaciones.
#
# Después, para jugar: ./jugar.sh  (o el ícono "Ajedrez" del menú).
# Volver a correrlo no rompe nada: sirve también para recompilar el motor tras un git pull.
set -euo pipefail

RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$RAIZ"
VENV="$RAIZ/.venv"

paso() { printf '\n\033[1;34m==> %s\033[0m\n' "$*"; }
error() { printf '\n\033[1;31mError: %s\033[0m\n' "$*" >&2; exit 1; }

# ---------------------------------------------------------------- 1. paquetes del sistema
# python3-venv/python3-dev: entorno virtual y cabeceras para compilar el módulo.
# g++/cmake: compilar el motor. En aarch64 no hay rueda (.whl) del motor: se compila aquí.
# El resto: bibliotecas que Qt 6 (PySide6) necesita para abrir la ventana, en X11 o en
# Wayland. Raspberry Pi OS con escritorio ya trae casi todas; la versión Lite no.
PAQUETES=(python3-venv python3-dev g++ cmake
          libglib2.0-0 libegl1 libgl1 libfontconfig1 libdbus-1-3 libxkbcommon-x11-0
          libxcb-cursor0 libxcb-icccm4 libxcb-keysyms1 libxcb-shape0 libsm6 libice6
          libwayland-cursor0 libwayland-egl1)

paso "Revisando paquetes del sistema"
FALTAN=()
for p in "${PAQUETES[@]}"; do
    dpkg -s "$p" >/dev/null 2>&1 || FALTAN+=("$p")
done
if ((${#FALTAN[@]})); then
    command -v apt-get >/dev/null || error "faltan ${FALTAN[*]} y este sistema no usa apt; instálalos a mano."
    echo "Faltan: ${FALTAN[*]}"
    SUDO=""; [[ $EUID -ne 0 ]] && SUDO="sudo"
    $SUDO apt-get update
    $SUDO apt-get install -y "${FALTAN[@]}"
else
    echo "Están todos."
fi

# ---------------------------------------------------------------- 2. entorno virtual
paso "Preparando el entorno virtual (.venv)"
if [[ ! -x "$VENV/bin/python" ]]; then
    python3 -m venv "$VENV"
    echo "Creado en $VENV"
else
    echo "Ya existe; se reutiliza."
fi
PY="$VENV/bin/python"
"$PY" -m pip install --upgrade --quiet pip

# ---------------------------------------------------------------- 3. motor en C++
# Compilar tarda unos minutos la primera vez (en la Pi 5, unos 2 a 4 min).
paso "Compilando e instalando el motor en C++ (módulo 'ajedrez')"
"$PY" -m pip install --upgrade "$RAIZ"

# ---------------------------------------------------------------- 4. interfaz
paso "Instalando PySide6 (interfaz gráfica)"
"$PY" -m pip install --upgrade -r "$RAIZ/interfaz_grafica/requirements.txt"

# ---------------------------------------------------------------- 5. comprobación y acceso directo
paso "Comprobando la instalación"
"$PY" - <<'FIN'
import ajedrez, PySide6
from PySide6.QtWidgets import QApplication  # falla si falta alguna biblioteca de Qt
p = ajedrez.Partida()
p.jugar("e4")
r = ajedrez.buscar(p, ajedrez.Nivel.BASICO)
print(f"Motor: responde {r.mejor_san} a 1.e4 (nivel Básico)")
print(f"PySide6 {PySide6.__version__}")
FIN

chmod +x "$RAIZ/jugar.sh" 2>/dev/null || true
if [[ -n "${HOME:-}" ]]; then
    APPS="$HOME/.local/share/applications"
    mkdir -p "$APPS"
    cat > "$APPS/ajedrez-doomsday.desktop" <<FIN
[Desktop Entry]
Type=Application
Name=Ajedrez
Comment=Ajedrez mecatrónico (MT-7003)
Exec="$RAIZ/jugar.sh"
Icon=$RAIZ/interfaz_grafica/interfaz/piezas/caballo_blanco.svg
Terminal=false
Categories=Game;BoardGame;
FIN
    echo "Agregado 'Ajedrez' al menú de aplicaciones (Juegos)."
fi

paso "Listo"
echo "Para jugar:  ./jugar.sh"
