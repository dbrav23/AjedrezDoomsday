#!/usr/bin/env bash
# Abre la interfaz del ajedrez. Si todavía no se instaló, corre primero ./instalar.sh.
#
#     ./jugar.sh                 abre la ventana
#     ./jugar.sh --pruebas       corre las pruebas automáticas de la interfaz y el motor
set -euo pipefail

RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PY="$RAIZ/.venv/bin/python"

if ! [[ -x "$PY" ]] || ! "$PY" -c "import ajedrez; from PySide6.QtWidgets import QApplication" 2>/dev/null; then
    echo "Falta instalar el ajedrez; corriendo ./instalar.sh primero."
    bash "$RAIZ/instalar.sh"
fi

if [[ "${1:-}" == "--pruebas" ]]; then
    cd "$RAIZ"
    # Sin pantalla (por SSH, por ejemplo) Qt dibuja fuera de pantalla.
    [[ -z "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]] && export QT_QPA_PLATFORM=offscreen
    "$PY" -m unittest discover -s enlace_python/pruebas
    exec "$PY" -m unittest discover -s interfaz_grafica/pruebas
fi

exec "$PY" "$RAIZ/interfaz_grafica/main.py" "$@"
