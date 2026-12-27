#!/bin/sh
# Instalador do Archiv, estilo curl:
#   curl -fsSL https://raw.githubusercontent.com/lehrerNelson/Archiv/main/install.sh | sh
# Baixa o codigo, compila e instala em /usr/local/bin (pede sudo)
# ou em ~/.local/bin se nao houver sudo. Sem zip, sem unzip.
set -eu
REPO="https://github.com/lehrerNelson/Archiv"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
echo "Archiv: baixando de $REPO ..."
if command -v git >/dev/null 2>&1; then
    git clone -q --depth 1 "$REPO" "$TMP/Archiv"
else
    curl -fsSL "$REPO/archive/refs/heads/main.tar.gz" | tar -xz -C "$TMP"
    mv "$TMP"/Archiv-main "$TMP/Archiv"
fi
cd "$TMP/Archiv"
echo "Archiv: compilando ..."
cc -std=c11 -O2 -Wall -Wextra -o archiv archiv.c
if [ -w /usr/local/bin ] || command -v sudo >/dev/null 2>&1; then
    DEST=/usr/local/bin/archiv
    if [ -w /usr/local/bin ] && { [ ! -e "$DEST" ] || [ -w "$DEST" ]; }; then
        cp archiv "$DEST"
    else
        sudo cp archiv "$DEST"
    fi
else
    mkdir -p "$HOME/.local/bin"
    DEST="$HOME/.local/bin/archiv"
    cp archiv "$DEST"
    case ":$PATH:" in
        *":$HOME/.local/bin:"*) ;;
        *) echo "aviso: adicione ~/.local/bin ao PATH no seu shell" ;;
    esac
fi
echo "Archiv instalado em $DEST"
"$DEST" --version || true
echo "Teste de qualquer pasta: archiv -mo"
