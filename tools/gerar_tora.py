#!/usr/bin/env python3
"""Gera tora.h com as letras da Tora embutidas no Archiv.

Fonte: Westminster Leningrad Codex (dominio publico), via Open Scriptures
Hebrew Bible (CC BY 4.0): https://github.com/openscriptures/morphhb
Arquivos wlc/{Gen,Exod,Lev,Num,Deut}.xml. Extrai apenas as letras
hebraicas (U+05D0..U+05EA, incluindo formas finais) das palavras <w>
dos versos: texto consonantal (ketiv), sem vogais, cantilacao, espacos,
pontuacao ou notas (qere). Cada letra vira um caractere ASCII
65 + (letra - U+05D0), ou seja 'A'=alef ate '['=tav.
Uso: python3 tools/gerar_tora.py
"""
import hashlib, pathlib, urllib.request
import xml.etree.ElementTree as ET
LIVROS = ["Gen", "Exod", "Lev", "Num", "Deut"]
BASE = "https://raw.githubusercontent.com/openscriptures/morphhb/master/wlc/"
def local(tag): return tag.rsplit("}", 1)[-1]
def letras_do_livro(nome):
    raiz = ET.fromstring(urllib.request.urlopen(BASE + nome + ".xml", timeout=60).read()); return "".join(c for verso in raiz.iter() if local(verso.tag) == "verse" for filho in verso if local(filho.tag) == "w" for c in "".join(filho.itertext()) if "\u05d0" <= c <= "\u05ea")
def main():
    partes = [letras_do_livro(nome) for nome in LIVROS]; [print(nome, len(texto)) for nome, texto in zip(LIVROS, partes)]; letras = "".join(partes); print("total", len(letras)); assert letras.startswith("\u05d1\u05e8\u05d0\u05e9\u05d9\u05ea"), letras[:20]; assert 300000 < len(letras) < 310000, len(letras); codificado = "".join(chr(65 + ord(c) - 0x05D0) for c in letras); linhas = [codificado[i:i + 72] for i in range(0, len(codificado), 72)]; sha = hashlib.sha256(letras.encode("utf-8")).hexdigest(); cabecalho = "/* Letras da Tora (Genesis a Deuteronomio), texto consonantal (ketiv),\n * sem vogais, cantilacao, espacos ou pontuacao: %d letras.\n * Fonte: Westminster Leningrad Codex (dominio publico), via\n * Open Scriptures Hebrew Bible (CC BY 4.0), arquivos\n * wlc/{Gen,Exod,Lev,Num,Deut}.xml de\n * https://github.com/openscriptures/morphhb\n * SHA-256 das letras em UTF-8: %s\n * Codificacao: cada caractere e 65 + (letra hebraica - U+05D0),\n * ou seja 'A'=alef ate '['=tav, incluindo as formas finais (sofit)\n * na posicao Unicode. Gerado por tools/gerar_tora.py; nao editar. */\n#ifndef ARCHIV_TORA_H\n#define ARCHIV_TORA_H\n\nstatic const char TORA_LETRAS[] =\n" % (len(letras), sha); corpo = "\n".join('    "%s"' % linha for linha in linhas); destino = pathlib.Path(__file__).resolve().parent.parent / "tora.h"; destino.write_text(cabecalho + corpo + ";\n\n#endif\n", encoding="ascii"); print("escrito", destino)
if __name__ == "__main__": main()
