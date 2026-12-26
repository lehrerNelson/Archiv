#!/usr/bin/env python3
"""Gera tora.h: letras da Tora com nikud e dagesh para exibicao.

Fonte: Westminster Leningrad Codex (dominio publico), via Open Scriptures
Hebrew Bible (CC BY 4.0): https://github.com/openscriptures/morphhb
Arquivos wlc/{Gen,Exod,Lev,Num,Deut}.xml, palavras <w> dos versos (ketiv).

TORA_LETRAS: so letras U+05D0..U+05EA, ASCII 65+(letra-U+05D0); o salto
(ELS) conta apenas estas. TORA_PONTOS: pontos de cada letra, na ordem,
ASCII 65+(ponto-U+05B0) para U+05B0..U+05C7 (nikud, dagesh U+05BC, pontos
de shin/sin, meteg, rafe, qamats qatan), sem cantilacao. TORA_NPONTOS:
um digito por letra com a quantidade de pontos dela.
Uso: python3 tools/gerar_tora.py
"""
import hashlib, pathlib, urllib.request
import xml.etree.ElementTree as ET

LIVROS = ["Gen", "Exod", "Lev", "Num", "Deut"]
BASE = "https://raw.githubusercontent.com/openscriptures/morphhb/master/wlc/"
PONTOS = set(range(0x05B0, 0x05BE)) | {0x05BF, 0x05C1, 0x05C2, 0x05C7}

def local(tag):
    return tag.rsplit("}", 1)[-1]

def livro(nome):
    raiz = ET.fromstring(urllib.request.urlopen(BASE + nome + ".xml", timeout=60).read())
    letras, pontos, npontos = [], [], []
    for verso in raiz.iter():
        if local(verso.tag) != "verse":
            continue
        for filho in verso:
            if local(filho.tag) != "w":
                continue
            for c in "".join(filho.itertext()):
                o = ord(c)
                if 0x05D0 <= o <= 0x05EA:
                    letras.append(c)
                    npontos.append(0)
                elif o in PONTOS and npontos:
                    pontos.append(c)
                    npontos[-1] += 1
    return "".join(letras), "".join(pontos), npontos

def bloco(nome, dados):
    linhas = [dados[i:i + 100] for i in range(0, len(dados), 100)]
    corpo = "\n".join('    "%s"' % linha for linha in linhas)
    return "static const char %s[] =\n%s;\n" % (nome, corpo)

def main():
    letras = pontos = ""
    npontos = []
    for nome in LIVROS:
        l, p, n = livro(nome)
        print(nome, len(l), "letras", len(p), "pontos")
        letras += l
        pontos += p
        npontos += n
    print("total", len(letras), "letras", len(pontos), "pontos", "max", max(npontos))
    assert letras.startswith("\u05d1\u05e8\u05d0\u05e9\u05d9\u05ea"), letras[:6]
    assert 300000 < len(letras) < 310000, len(letras)
    assert len(pontos) > 200000, len(pontos)
    assert max(npontos) <= 9
    cod_letras = "".join(chr(65 + ord(c) - 0x05D0) for c in letras)
    cod_pontos = "".join(chr(65 + ord(c) - 0x05B0) for c in pontos)
    cod_n = "".join(str(n) for n in npontos)
    sha = hashlib.sha256(letras.encode("utf-8")).hexdigest()
    cab = ("/* Gerado por tools/gerar_tora.py - nao editar.\n"
           " * Westminster Leningrad Codex via Open Scriptures Hebrew Bible.\n"
           " * %d letras (ELS conta so letras), %d pontos nikud/dagesh.\n"
           " * SHA-256 das letras UTF-8: %s */\n" % (len(letras), len(pontos), sha))
    texto = cab + bloco("TORA_LETRAS", cod_letras) + bloco("TORA_PONTOS", cod_pontos) + bloco("TORA_NPONTOS", cod_n)
    pathlib.Path(__file__).resolve().parent.parent.joinpath("tora.h").write_text(texto, encoding="ascii")

if __name__ == "__main__":
    main()
