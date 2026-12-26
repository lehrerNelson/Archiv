# Empacotamento Linux do Archiv 1.3

Todos os canais usam o `Makefile` da raiz (`make`, `make check`,
`make install DESTDIR=... PREFIX=/usr`): uma unica receita de compilacao
(`cc -std=c11 archiv.c`) e instalacao, para nao divergirem entre distros.

| Canal | Arquivos | Build local (por que) |
|---|---|---|
| Generico | `../Makefile` | `make && make check && sudo make install` — instala em `/usr/local/bin` sem pacote. |
| AUR (Arch) | `aur/PKGBUILD`, `aur/.SRCINFO` | `cd packaging/aur && makepkg -si` — compila do tarball da tag e instala com pacman. Publicar: conta no AUR + `git push` no repo `archiv.git` do AUR (nao feito). |
| Snap | `snap/snapcraft.yaml` | `cp packaging/snap/snapcraft.yaml snap/ && snapcraft` (ou `snapcraft --destructive-mode`) — Snap espera `snap/snapcraft.yaml` na raiz. Publicar: conta Snapcraft + `snapcraft upload --release=stable` (nao feito). |
| Flatpak | `flatpak/io.github.lehrerNelson.Archiv.yml` (+.desktop/.metainfo) | `flatpak-builder --user --install --force-clean build-dir packaging/flatpak/io.github.lehrerNelson.Archiv.yml` — sandbox com acesso a home. Publicar: PR no Flathub (nao feito). |
| Debian/Ubuntu | `debian/control,rules,changelog,copyright,source/format` | `cp -r packaging/debian debian && dpkg-buildpackage -us -uc -b` — gera `.deb`; `debian/` fica fora da raiz para nao poluir o repo. Publicar: PPA/mentors com conta e chave GPG (nao feito). |
| RPM (Fedora/openSUSE) | `rpm/archiv.spec` | `rpmbuild -ba packaging/rpm/archiv.spec` (fontes em `~/rpmbuild/SOURCES`) — gera `.rpm`/`.src.rpm`. Publicar: COPR/OBS com conta (nao feito). |

## Antes de publicar em qualquer loja

1. Definir a licenca: o repositorio nao tem `LICENSE`; os arquivos marcam
   `custom`/`LicenseRef-Proprietary`/TODO em vez de inventar uma licenca.
2. Criar a tag `v1.3` (as fontes apontam para
   `archive/refs/tags/v1.3.tar.gz` / `tag: v1.3`) e, no AUR, trocar
   `sha256sums=('SKIP')` pelo checksum real (`updpkgsums`).
3. Criar as contas de cada loja (AUR, Snapcraft, Flathub, Launchpad/COPR).
