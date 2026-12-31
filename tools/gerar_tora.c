/*
 * Gera tora.h: letras da Tora com nikud e dagesh para exibicao.
 *
 * Fonte: Westminster Leningrad Codex (dominio publico), via Open Scriptures
 * Hebrew Bible (CC BY 4.0): https://github.com/openscriptures/morphhb
 * Arquivos wlc/{Gen,Exod,Lev,Num,Deut}.xml, palavras <w> dos versos (ketiv).
 *
 * TORA_LETRAS: so letras U+05D0..U+05EA, ASCII 65+(letra-U+05D0); o salto
 * (ELS) conta apenas estas. TORA_PONTOS: pontos de cada letra, na ordem,
 * ASCII 65+(ponto-U+05B0) para U+05B0..U+05C7 (nikud, dagesh U+05BC, pontos
 * de shin/sin, meteg, rafe, qamats qatan), sem cantilacao. TORA_NPONTOS:
 * um digito por letra com a quantidade de pontos dela.
 *
 * Uso:
 *     cc -std=c11 -O2 -Wall -Wextra -o tools/gerar_tora tools/gerar_tora.c
 *     tools/gerar_tora Gen.xml Exod.xml Lev.xml Num.xml Deut.xml
 *
 * Escreve ./tora.h.
 */

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  unsigned char *dados;
  size_t tamanho;
  size_t capacidade;
} Buffer;

static void morrer(const char *mensagem) {
  fprintf(stderr, "gerar_tora: %s\n", mensagem);
  exit(1);
}

static void buffer_reservar(Buffer *b, size_t extra) {
  if (b->tamanho + extra + 1 <= b->capacidade)
    return;
  size_t nova = b->capacidade ? b->capacidade : 4096;
  while (nova < b->tamanho + extra + 1)
    nova *= 2;
  unsigned char *p = realloc(b->dados, nova);
  if (!p)
    morrer("sem memoria");
  b->dados = p;
  b->capacidade = nova;
}

static void buffer_byte(Buffer *b, unsigned char c) {
  buffer_reservar(b, 1);
  b->dados[b->tamanho++] = c;
  b->dados[b->tamanho] = '\0';
}

static void buffer_utf8(Buffer *b, uint32_t cp) {
  if (cp < 0x80) {
    buffer_byte(b, (unsigned char)cp);
  } else if (cp < 0x800) {
    buffer_byte(b, (unsigned char)(0xC0 | (cp >> 6)));
    buffer_byte(b, (unsigned char)(0x80 | (cp & 0x3F)));
  } else if (cp < 0x10000) {
    buffer_byte(b, (unsigned char)(0xE0 | (cp >> 12)));
    buffer_byte(b, (unsigned char)(0x80 | ((cp >> 6) & 0x3F)));
    buffer_byte(b, (unsigned char)(0x80 | (cp & 0x3F)));
  } else {
    buffer_byte(b, (unsigned char)(0xF0 | (cp >> 18)));
    buffer_byte(b, (unsigned char)(0x80 | ((cp >> 12) & 0x3F)));
    buffer_byte(b, (unsigned char)(0x80 | ((cp >> 6) & 0x3F)));
    buffer_byte(b, (unsigned char)(0x80 | (cp & 0x3F)));
  }
}

/* SHA-256, implementado aqui para nao depender de biblioteca externa. */
typedef struct {
  uint32_t estado[8];
  uint64_t tamanho;
  unsigned char bloco[64];
  size_t usado;
} Sha256;

static uint32_t girar_direita(uint32_t x, unsigned n) {
  return (x >> n) | (x << (32 - n));
}

static void sha256_bloco(Sha256 *s, const unsigned char *p) {
  static const uint32_t k[64] = {
      0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1,
      0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
      0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786,
      0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
      0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
      0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
      0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
      0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
      0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a,
      0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
      0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
  uint32_t w[64];
  for (int i = 0; i < 16; i++)
    w[i] = ((uint32_t)p[i * 4] << 24) | ((uint32_t)p[i * 4 + 1] << 16) |
           ((uint32_t)p[i * 4 + 2] << 8) | (uint32_t)p[i * 4 + 3];
  for (int i = 16; i < 64; i++) {
    uint32_t s0 = girar_direita(w[i - 15], 7) ^ girar_direita(w[i - 15], 18) ^
                  (w[i - 15] >> 3);
    uint32_t s1 = girar_direita(w[i - 2], 17) ^ girar_direita(w[i - 2], 19) ^
                  (w[i - 2] >> 10);
    w[i] = w[i - 16] + s0 + w[i - 7] + s1;
  }

  uint32_t a = s->estado[0], b = s->estado[1], c = s->estado[2],
           d = s->estado[3];
  uint32_t e = s->estado[4], f = s->estado[5], g = s->estado[6],
           h = s->estado[7];
  for (int i = 0; i < 64; i++) {
    uint32_t s1 =
        girar_direita(e, 6) ^ girar_direita(e, 11) ^ girar_direita(e, 25);
    uint32_t ch = (e & f) ^ (~e & g);
    uint32_t t1 = h + s1 + ch + k[i] + w[i];
    uint32_t s0 =
        girar_direita(a, 2) ^ girar_direita(a, 13) ^ girar_direita(a, 22);
    uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
    uint32_t t2 = s0 + maj;
    h = g;
    g = f;
    f = e;
    e = d + t1;
    d = c;
    c = b;
    b = a;
    a = t1 + t2;
  }
  s->estado[0] += a;
  s->estado[1] += b;
  s->estado[2] += c;
  s->estado[3] += d;
  s->estado[4] += e;
  s->estado[5] += f;
  s->estado[6] += g;
  s->estado[7] += h;
}

static void sha256_iniciar(Sha256 *s) {
  static const uint32_t inicial[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372,
                                      0xa54ff53a, 0x510e527f, 0x9b05688c,
                                      0x1f83d9ab, 0x5be0cd19};
  memcpy(s->estado, inicial, sizeof inicial);
  s->tamanho = 0;
  s->usado = 0;
}

static void sha256_atualizar(Sha256 *s, const unsigned char *p, size_t n) {
  s->tamanho += n;
  while (n) {
    size_t livre = 64 - s->usado;
    size_t parte = n < livre ? n : livre;
    memcpy(s->bloco + s->usado, p, parte);
    s->usado += parte;
    p += parte;
    n -= parte;
    if (s->usado == 64) {
      sha256_bloco(s, s->bloco);
      s->usado = 0;
    }
  }
}

static void sha256_finalizar(Sha256 *s, unsigned char saida[32]) {
  uint64_t bits = s->tamanho * 8;
  unsigned char marca = 0x80;
  sha256_atualizar(s, &marca, 1);
  unsigned char zero = 0;
  while (s->usado != 56)
    sha256_atualizar(s, &zero, 1);
  unsigned char tamanho[8];
  for (int i = 0; i < 8; i++)
    tamanho[i] = (unsigned char)(bits >> (56 - i * 8));
  /* Atualiza sem contar estes 8 bytes no tamanho original. */
  memcpy(s->bloco + 56, tamanho, 8);
  sha256_bloco(s, s->bloco);
  for (int i = 0; i < 8; i++) {
    saida[i * 4] = (unsigned char)(s->estado[i] >> 24);
    saida[i * 4 + 1] = (unsigned char)(s->estado[i] >> 16);
    saida[i * 4 + 2] = (unsigned char)(s->estado[i] >> 8);
    saida[i * 4 + 3] = (unsigned char)s->estado[i];
  }
}

static Buffer letras_codificadas;
static Buffer pontos_codificados;
static Buffer quantidade_pontos;
static Buffer letras_utf8;

static int eh_ponto(uint32_t cp) {
  return (cp >= 0x05B0 && cp < 0x05BE) || cp == 0x05BF || cp == 0x05C1 ||
         cp == 0x05C2 || cp == 0x05C7;
}

static void processar_caractere(uint32_t cp) {
  if (cp >= 0x05D0 && cp <= 0x05EA) {
    buffer_byte(&letras_codificadas, (unsigned char)(65 + cp - 0x05D0));
    buffer_byte(&quantidade_pontos, '0');
    buffer_utf8(&letras_utf8, cp);
  } else if (eh_ponto(cp) && quantidade_pontos.tamanho) {
    buffer_byte(&pontos_codificados, (unsigned char)(65 + cp - 0x05B0));
    unsigned char *ultimo =
        &quantidade_pontos.dados[quantidade_pontos.tamanho - 1];
    if (*ultimo >= '9')
      morrer("letra com mais de 9 pontos");
    (*ultimo)++;
  }
}

static uint32_t ler_utf8(const unsigned char *p, size_t n, size_t *consumido) {
  if (!n) {
    *consumido = 0;
    return 0;
  }
  if (p[0] < 0x80) {
    *consumido = 1;
    return p[0];
  }
  int extras;
  uint32_t cp;
  if ((p[0] & 0xE0) == 0xC0) {
    extras = 1;
    cp = p[0] & 0x1F;
  } else if ((p[0] & 0xF0) == 0xE0) {
    extras = 2;
    cp = p[0] & 0x0F;
  } else if ((p[0] & 0xF8) == 0xF0) {
    extras = 3;
    cp = p[0] & 0x07;
  } else {
    *consumido = 1;
    return 0xFFFD;
  }
  if (n <= (size_t)extras) {
    *consumido = n;
    return 0xFFFD;
  }
  for (int i = 1; i <= extras; i++) {
    if ((p[i] & 0xC0) != 0x80) {
      *consumido = 1;
      return 0xFFFD;
    }
    cp = (cp << 6) | (p[i] & 0x3F);
  }
  *consumido = (size_t)extras + 1;
  return cp;
}

static void processar_texto(const unsigned char *p, size_t n) {
  size_t i = 0;
  while (i < n) {
    if (p[i] == '&') {
      const unsigned char *fim = memchr(p + i, ';', n - i);
      if (fim && fim - (p + i) < 16) {
        char entidade[16];
        size_t tamanho = (size_t)(fim - (p + i) - 1);
        memcpy(entidade, p + i + 1, tamanho);
        entidade[tamanho] = '\0';
        uint32_t cp = 0;
        if (!strcmp(entidade, "amp"))
          cp = '&';
        else if (!strcmp(entidade, "lt"))
          cp = '<';
        else if (!strcmp(entidade, "gt"))
          cp = '>';
        else if (!strcmp(entidade, "quot"))
          cp = '"';
        else if (!strcmp(entidade, "apos"))
          cp = '\'';
        else if (entidade[0] == '#' &&
                 (entidade[1] == 'x' || entidade[1] == 'X'))
          cp = (uint32_t)strtoul(entidade + 2, NULL, 16);
        else if (entidade[0] == '#')
          cp = (uint32_t)strtoul(entidade + 1, NULL, 10);
        if (cp)
          processar_caractere(cp);
        i = (size_t)(fim - p) + 1;
        continue;
      }
    }
    size_t consumido;
    uint32_t cp = ler_utf8(p + i, n - i, &consumido);
    processar_caractere(cp);
    i += consumido ? consumido : 1;
  }
}

static unsigned char *ler_arquivo(const char *caminho, size_t *tamanho) {
  FILE *f = fopen(caminho, "rb");
  if (!f) {
    perror(caminho);
    exit(1);
  }
  Buffer b = {0};
  unsigned char trecho[16384];
  size_t lido;
  while ((lido = fread(trecho, 1, sizeof trecho, f)) > 0) {
    buffer_reservar(&b, lido);
    memcpy(b.dados + b.tamanho, trecho, lido);
    b.tamanho += lido;
    b.dados[b.tamanho] = '\0';
  }
  if (ferror(f)) {
    perror(caminho);
    exit(1);
  }
  fclose(f);
  *tamanho = b.tamanho;
  return b.dados;
}

static int nome_local_igual(const unsigned char *nome, size_t tamanho,
                            const char *esperado) {
  const unsigned char *local = nome;
  size_t n = tamanho;
  for (size_t i = 0; i < tamanho; i++) {
    if (nome[i] == ':') {
      local = nome + i + 1;
      n = tamanho - i - 1;
    }
  }
  return strlen(esperado) == n && !memcmp(local, esperado, n);
}

static void processar_xml(const char *caminho) {
  size_t tamanho;
  unsigned char *xml = ler_arquivo(caminho, &tamanho);
  size_t letras_antes = letras_codificadas.tamanho;
  size_t pontos_antes = pontos_codificados.tamanho;

  int profundidade = 0;
  int profundidade_verso = -1;
  int profundidade_palavra = -1;
  size_t i = 0;

  while (i < tamanho) {
    if (xml[i] != '<') {
      size_t inicio = i;
      while (i < tamanho && xml[i] != '<')
        i++;
      if (profundidade_palavra >= 0)
        processar_texto(xml + inicio, i - inicio);
      continue;
    }

    if (i + 4 <= tamanho && !memcmp(xml + i, "<!--", 4)) {
      const unsigned char *fim = NULL;
      for (size_t j = i + 4; j + 3 <= tamanho; j++) {
        if (!memcmp(xml + j, "-->", 3)) {
          fim = xml + j + 3;
          break;
        }
      }
      if (!fim)
        morrer("comentario XML sem fim");
      i = (size_t)(fim - xml);
      continue;
    }

    if (i + 9 <= tamanho && !memcmp(xml + i, "<![CDATA[", 9)) {
      size_t inicio = i + 9;
      size_t fim = inicio;
      while (fim + 3 <= tamanho && memcmp(xml + fim, "]]>", 3))
        fim++;
      if (fim + 3 > tamanho)
        morrer("CDATA sem fim");
      if (profundidade_palavra >= 0)
        processar_texto(xml + inicio, fim - inicio);
      i = fim + 3;
      continue;
    }

    size_t fim_tag = i + 1;
    int aspas = 0;
    while (fim_tag < tamanho) {
      if (aspas) {
        if (xml[fim_tag] == aspas)
          aspas = 0;
      } else if (xml[fim_tag] == '"' || xml[fim_tag] == '\'') {
        aspas = xml[fim_tag];
      } else if (xml[fim_tag] == '>') {
        break;
      }
      fim_tag++;
    }
    if (fim_tag >= tamanho)
      morrer("tag XML sem fim");

    size_t p = i + 1;
    int fechamento = 0;
    if (p < fim_tag && xml[p] == '/') {
      fechamento = 1;
      p++;
    }
    if (p < fim_tag && (xml[p] == '?' || xml[p] == '!')) {
      i = fim_tag + 1;
      continue;
    }
    while (p < fim_tag && isspace(xml[p]))
      p++;
    size_t inicio_nome = p;
    while (p < fim_tag && !isspace(xml[p]) && xml[p] != '/' && xml[p] != '>')
      p++;
    size_t tamanho_nome = p - inicio_nome;
    int auto_fechamento = fim_tag > i && xml[fim_tag - 1] == '/';

    if (fechamento) {
      profundidade--;
      if (profundidade_palavra >= 0 && profundidade == profundidade_palavra &&
          nome_local_igual(xml + inicio_nome, tamanho_nome, "w"))
        profundidade_palavra = -1;
      if (profundidade_verso >= 0 && profundidade == profundidade_verso &&
          nome_local_igual(xml + inicio_nome, tamanho_nome, "verse"))
        profundidade_verso = -1;
    } else {
      if (profundidade_verso < 0 &&
          nome_local_igual(xml + inicio_nome, tamanho_nome, "verse"))
        profundidade_verso = profundidade;
      else if (profundidade_verso >= 0 && profundidade_palavra < 0 &&
               profundidade == profundidade_verso + 1 &&
               nome_local_igual(xml + inicio_nome, tamanho_nome, "w") &&
               !auto_fechamento)
        profundidade_palavra = profundidade;
      if (!auto_fechamento)
        profundidade++;
      else if (profundidade_verso == profundidade &&
               nome_local_igual(xml + inicio_nome, tamanho_nome, "verse"))
        profundidade_verso = -1;
    }
    i = fim_tag + 1;
  }

  const char *nome = strrchr(caminho, '/');
  nome = nome ? nome + 1 : caminho;
  printf("%.*s %zu letras %zu pontos\n",
         (int)(strstr(nome, ".xml") ? strstr(nome, ".xml") - nome
                                    : (long)strlen(nome)),
         nome, letras_codificadas.tamanho - letras_antes,
         pontos_codificados.tamanho - pontos_antes);
  free(xml);
}

static void escrever_bloco(FILE *saida, const char *nome, const Buffer *dados) {
  fprintf(saida, "static const char %s[] =\n", nome);
  for (size_t i = 0; i < dados->tamanho; i += 100) {
    size_t parte = dados->tamanho - i;
    if (parte > 100)
      parte = 100;
    fputs("    \"", saida);
    fwrite(dados->dados + i, 1, parte, saida);
    fputc('"', saida);
    if (i + parte < dados->tamanho)
      fputc('\n', saida);
  }
  fputs(";\n", saida);
}

int main(int argc, char **argv) {
  if (argc != 6) {
    fprintf(stderr, "uso: %s Gen.xml Exod.xml Lev.xml Num.xml Deut.xml\n",
            argv[0]);
    return 2;
  }

  for (int i = 1; i < argc; i++)
    processar_xml(argv[i]);

  printf("total %zu letras %zu pontos\n", letras_codificadas.tamanho,
         pontos_codificados.tamanho);

  /* Bereshit codificado: bet, resh, alef, shin, yod, tav. */
  if (letras_codificadas.tamanho < 6 ||
      memcmp(letras_codificadas.dados, "BYAZJ[", 6))
    morrer("inicio nao eh Bereshit");
  if (letras_codificadas.tamanho <= 300000 ||
      letras_codificadas.tamanho >= 310000)
    morrer("quantidade de letras fora do esperado");
  if (pontos_codificados.tamanho <= 200000)
    morrer("quantidade de pontos fora do esperado");

  Sha256 sha;
  unsigned char resumo[32];
  sha256_iniciar(&sha);
  sha256_atualizar(&sha, letras_utf8.dados, letras_utf8.tamanho);
  sha256_finalizar(&sha, resumo);

  FILE *saida = fopen("tora.h", "wb");
  if (!saida) {
    perror("tora.h");
    return 1;
  }
  fprintf(saida,
          "/* Gerado por tools/gerar_tora.c - nao editar.\n"
          " * Westminster Leningrad Codex via Open Scriptures Hebrew Bible.\n"
          " * %zu letras (ELS conta so letras), %zu pontos nikud/dagesh.\n"
          " * SHA-256 das letras UTF-8: ",
          letras_codificadas.tamanho, pontos_codificados.tamanho);
  for (int i = 0; i < 32; i++)
    fprintf(saida, "%02x", resumo[i]);
  fputs(" */\n", saida);
  escrever_bloco(saida, "TORA_LETRAS", &letras_codificadas);
  escrever_bloco(saida, "TORA_PONTOS", &pontos_codificados);
  escrever_bloco(saida, "TORA_NPONTOS", &quantidade_pontos);
  if (fclose(saida)) {
    perror("tora.h");
    return 1;
  }
  return 0;
}
