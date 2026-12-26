#!/bin/sh
# Build do Archiv para macOS (x86_64 e arm64) a partir do Linux (Codespaces).
# Requer o SDK do macOS: ou os wrappers do osxcross (o64-clang/oa64-clang,
# que ja embutem o SDK), ou MACOS_SDK/SDKROOT apontando para um MacOSX.sdk
# (extraido do Xcode) usado com clang -target *-apple-darwin -isysroot.
# Sem SDK nao ha headers/libs do macOS: o clang cairia nos headers glibc
# do Linux (/usr/include) e a compilacao falha.
set -eu
cd "$(dirname "$0")"
SDK="${MACOS_SDK:-${SDKROOT:-}}"

build() {
    arch="$1"; wrapper="$2"; out="archiv-macos-$arch"
    if command -v "$wrapper" >/dev/null 2>&1; then
        "$wrapper" -std=c11 -Wall -Wextra -O2 -o "$out" archiv.c
    elif [ -n "$SDK" ] && [ -d "$SDK/usr/include" ]; then
        clang -target "$arch-apple-darwin" -isysroot "$SDK" -fuse-ld=lld \
            -std=c11 -Wall -Wextra -O2 -o "$out" archiv.c
    else
        echo "erro: SDK do macOS ausente para $arch." >&2
        echo "Instale o osxcross (o64-clang/oa64-clang) ou defina" >&2
        echo "MACOS_SDK=/caminho/para/MacOSX.sdk e rode de novo." >&2
        return 1
    fi
    file "$out"
}

build x86_64 o64-clang
build arm64 oa64-clang
