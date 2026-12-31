/* Confere as saidas de --tora sem Python. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  uint32_t *pontos;
  size_t quantidade;
  size_t capacidade;
  char *texto;
  size_t bytes;
  size_t primeira_letra;
} Arquivo;

static int ler_arquivo(const char *caminho, Arquivo *arquivo) {
  FILE *entrada = fopen(caminho, "rb");
  if (!entrada) {
    perror(caminho);
    return 0;
  }
  fseek(entrada, 0, SEEK_END);
  long tamanho = ftell(entrada);
  fseek(entrada, 0, SEEK_SET);
  if (tamanho < 0) {
    fclose(entrada);
    return 0;
  }
  arquivo->texto = malloc((size_t)tamanho + 1);
  arquivo->capacidade = (size_t)tamanho + 1;
  arquivo->pontos = malloc(arquivo->capacidade * sizeof(uint32_t));
  if (!arquivo->texto || !arquivo->pontos) {
    fclose(entrada);
    return 0;
  }
  arquivo->primeira_letra = (size_t)tamanho;
  arquivo->bytes = fread(arquivo->texto, 1, (size_t)tamanho, entrada);
  fclose(entrada);
  arquivo->texto[arquivo->bytes] = '\0';

  size_t i = 0;
  while (i < arquivo->bytes) {
    unsigned char c = (unsigned char)arquivo->texto[i];
    uint32_t ponto;
    size_t largura;
    if (c < 0x80) {
      ponto = c;
      largura = 1;
    } else if ((c & 0xe0) == 0xc0) {
      ponto = c & 0x1f;
      largura = 2;
    } else if ((c & 0xf0) == 0xe0) {
      ponto = c & 0x0f;
      largura = 3;
    } else if ((c & 0xf8) == 0xf0) {
      ponto = c & 0x07;
      largura = 4;
    } else {
      ponto = 0xfffd;
      largura = 1;
    }
    if (i + largura > arquivo->bytes) {
      largura = 1;
      ponto = 0xfffd;
    } else {
      for (size_t j = 1; j < largura; j++) {
        ponto = (ponto << 6) | ((unsigned char)arquivo->texto[i + j] & 0x3f);
      }
    }
    if (ponto >= 0x05d0 && ponto <= 0x05ea &&
        arquivo->primeira_letra == arquivo->bytes) {
      arquivo->primeira_letra = i;
    }
    arquivo->pontos[arquivo->quantidade++] = ponto;
    i += largura;
  }
  return 1;
}

static size_t contar_letras(const Arquivo *arquivo) {
  size_t total = 0;
  for (size_t i = 0; i < arquivo->quantidade; i++) {
    if (arquivo->pontos[i] >= 0x05d0 && arquivo->pontos[i] <= 0x05ea) {
      total++;
    }
  }
  return total;
}

static size_t contar_pontos(const Arquivo *arquivo) {
  size_t total = 0;
  for (size_t i = 0; i < arquivo->quantidade; i++) {
    if (arquivo->pontos[i] >= 0x05b0 && arquivo->pontos[i] <= 0x05c7) {
      total++;
    }
  }
  return total;
}

static uint32_t letra_numero(const Arquivo *arquivo, size_t numero) {
  size_t atual = 0;
  for (size_t i = 0; i < arquivo->quantidade; i++) {
    uint32_t ponto = arquivo->pontos[i];
    if (ponto >= 0x05d0 && ponto <= 0x05ea) {
      if (atual == numero) {
        return ponto;
      }
      atual++;
    }
  }
  return 0;
}

static int contem(const Arquivo *arquivo, const char *trecho) {
  return strstr(arquivo->texto, trecho) != NULL;
}

static int conferir_grade(const Arquivo *arquivo) {
  size_t largura = 0;
  int tem_linha = 0;
  for (size_t i = 0; i < arquivo->quantidade; i++) {
    uint32_t ponto = arquivo->pontos[i];
    if (ponto == '\n') {
      if (largura != 30) {
        return 0;
      }
      largura = 0;
      tem_linha = 1;
    } else if ((ponto >= 0x05d0 && ponto <= 0x05ea) || ponto == ' ') {
      largura++;
    }
  }
  return tem_linha && largura == 0;
}

static int conferir_skip(const char *caminho, int grade) {
  Arquivo arquivo = {0};
  if (!ler_arquivo(caminho, &arquivo)) {
    return 0;
  }
  int ok = contar_letras(&arquivo) == 6097 &&
           letra_numero(&arquivo, 0) == 0x05d1 &&
           contar_pontos(&arquivo) == 0 && !contem(&arquivo, "\x1b");
  if (grade) {
    ok = ok && conferir_grade(&arquivo);
  }
  if (!ok) {
    fprintf(stderr, "%s: letras=%zu pontos=%zu primeira=U+%04X\n", caminho,
            contar_letras(&arquivo), contar_pontos(&arquivo),
            letra_numero(&arquivo, 0));
  }
  free(arquivo.texto);
  free(arquivo.pontos);
  return ok;
}

static int conferir_todas(const char *caminho) {
  static const uint32_t bereshit[] = {0x05d1, 0x05e8, 0x05d0,
                                      0x05e9, 0x05d9, 0x05ea};
  Arquivo arquivo = {0};
  if (!ler_arquivo(caminho, &arquivo)) {
    return 0;
  }
  int ok = contar_letras(&arquivo) == 304850 && contar_pontos(&arquivo) == 0;
  for (size_t i = 0; i < 6; i++) {
    ok = ok && letra_numero(&arquivo, i) == bereshit[i];
  }
  if (!ok) {
    fprintf(stderr, "%s: letras=%zu pontos=%zu\n", caminho,
            contar_letras(&arquivo), contar_pontos(&arquivo));
  }
  free(arquivo.texto);
  free(arquivo.pontos);
  return ok;
}

static int conferir_tty(const char *caminho) {
  Arquivo arquivo = {0};
  if (!ler_arquivo(caminho, &arquivo)) {
    return 0;
  }
  const char *ultimo_tora = NULL;
  const char *procurar = arquivo.texto;
  while ((procurar = strstr(procurar, "Tora:")) != NULL) {
    ultimo_tora = procurar;
    procurar += 5;
  }
  size_t posicao_tora =
      ultimo_tora ? (size_t)(ultimo_tora - arquivo.texto) : arquivo.bytes;
  int ok = ultimo_tora != NULL && !contem(&arquivo, "\x1b[s") &&
           contem(&arquivo, "\x1b[1;43;30m") && contar_pontos(&arquivo) == 0 &&
           posicao_tora < arquivo.primeira_letra;
  free(arquivo.texto);
  free(arquivo.pontos);
  return ok;
}

int main(int argc, char **argv) {
  if (argc != 3) {
    fprintf(stderr, "uso: %s grade|skip|todas|tty ARQUIVO\n", argv[0]);
    return 2;
  }
  int ok;
  if (strcmp(argv[1], "grade") == 0) {
    ok = conferir_skip(argv[2], 1);
  } else if (strcmp(argv[1], "skip") == 0) {
    ok = conferir_skip(argv[2], 0);
  } else if (strcmp(argv[1], "todas") == 0) {
    ok = conferir_todas(argv[2]);
  } else if (strcmp(argv[1], "tty") == 0) {
    ok = conferir_tty(argv[2]);
  } else {
    fprintf(stderr, "modo desconhecido: %s\n", argv[1]);
    return 2;
  }
  return ok ? 0 : 1;
}
