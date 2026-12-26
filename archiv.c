/*
 * archiv - um touch escrito em C, com uniao, insercao e poema
 *
 * Padrao (touch): cria arquivos vazios, se nao existirem, e
 * atualiza os horarios de acesso e/ou modificacao dos existentes.
 *
 * -u, --union   acrescenta o conteudo do segundo arquivo em diante
 *               ao fim do primeiro, que permanece no topo, intacto;
 *               cada conteudo acrescentado comeca em nova linha.
 * -i, --insert  insere "Via Lactea", de Olavo Bilac, no inicio de
 *               cada arquivo nomeado (o conteudo anterior vem depois).
 * -P, --Poem    imprime "Via Lactea" (tambem --poem).
 * -iP           imprime o poema e, havendo arquivos, insere-o neles;
 *               sem arquivos, apenas imprime o poema.
 * -m, --man     mostra a pagina de manual (tambem --manual, -h, --help).
 *
 * Uso: archiv [OPCOES] ARQUIVO...
 *      archiv -u PRIMEIRO SEGUNDO [TERCEIRO...]
 *      archiv -iP [ARQUIVO...]
 *      archiv --man
 */
#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <stdint.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static const char *programa = "archiv";

/* "Via Lactea", soneto de Olavo Bilac (1865-1918, dominio publico). */
static const char poema[] =
    "Via Lactea\n"
    "Olavo Bilac\n"
    "\n"
    "Ora (direis) ouvir estrelas! Certo\n"
    "Perdeste o senso! E eu vos direi, no entanto,\n"
    "Que, para ouvi-las, muita vez desperto\n"
    "E abro as janelas, palido de espanto...\n"
    "\n"
    "E conversamos toda a noite, enquanto\n"
    "A Via Lactea, como um palio aberto,\n"
    "Cintila. E, ao vir do sol, saudoso e em pranto,\n"
    "Inda as procuro pelo ceu deserto.\n"
    "\n"
    "Direis agora: \"Tresloucado amigo!\n"
    "Que conversas com elas? Que sentido\n"
    "Tem o que dizem, quando estao contigo?\"\n"
    "\n"
    "E eu vos direi: \"Amai para entende-las!\n"
    "Pois so quem ama pode ter ouvido\n"
    "Capaz de ouvir e de entender estrelas.\"\n";

static void imprimir_poema(void)
{
    fputs(poema, stdout);
}

static int igual_ci(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        a++; b++;
    }
    return *a == *b;
}
static int comeca_ci(const char *a, const char *prefixo) {
    while (*prefixo) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*prefixo)) return 0;
        a++; prefixo++;
    }
    return 1;
}
static void uso(FILE *saida)
{
    fprintf(saida,
        "Uso: %s [OPCOES] ARQUIVO...          (touch, o padrao)\n"
        "     %s -u PRIMEIRO SEGUNDO [TERCEIRO...]\n"
        "     %s -iP [ARQUIVO...]\n"
        "     %s --man\n\n"
        "Sem -u nem -i, cria cada ARQUIVO, se nao existir, e atualiza\n"
        "seus horarios de acesso e modificacao para o instante atual.\n\n"
        "Opcoes:\n"
        "  -u, --union      uniao: acrescenta o conteudo do SEGUNDO arquivo\n"
        "                   em diante ao fim do PRIMEIRO, na ordem dada; o\n"
        "                   conteudo original do PRIMEIRO fica no topo; cada\n"
        "                   conteudo acrescentado comeca em nova linha\n"
        "  -i, --insert     insere o poema no inicio de cada ARQUIVO\n"
        "  -P, --Poem       imprime \"Via Lactea\", de Olavo Bilac\n"
        "                   (tambem --poem); -iP imprime e insere\n"
        "  -c, --cripto NOME.zip SENHA ARQUIVO...\n"
            "        Cria NOME.zip criptografado (ZipCrypto) com os arquivos.\n"
            "        Aviso: se perder a senha, o arquivo se perdera, nao ha recuperacao.\n"
            "  -d, --decript ARQUIVO.zip SENHA\n"
            "        Descriptografa e extrai ARQUIVO.zip na pasta atual.\n"
            "  -m, --man        mostra a pagina de manual e termina\n"
        "                   (tambem --manual, -h e --help)\n"
        "  -a, --access-only        altera apenas o horario de acesso\n"
        "      --modification-only  altera apenas o horario de modificacao\n"
        "  --no-create  nao cria arquivo algum\n"
        "  -r, --reference=ARQUIVO  usa os horarios de ARQUIVO\n"
        "  -t, --time=STAMP usa [[CC]AA]MMDDhhmm[.ss] (hora local)\n"
        "      --touch      modo touch explicito (e o padrao)\n"
        "      --version    mostra a versao e termina\n"
        "  --               encerra a leitura de opcoes\n",
        programa, programa, programa, programa);
}

static void manual(void)
{
    printf(
"ARCHIV(1)                    Manual do archiv                   ARCHIV(1)\n"
"\n"
"NOME\n"
"       archiv - touch em C, com uniao de arquivos e um poema\n"
"\n"
"SINOPSE\n"
"       archiv [OPCOES] ARQUIVO...\n"
"       archiv -u|--union PRIMEIRO SEGUNDO [TERCEIRO...]\n"
"       archiv -i|--insert ARQUIVO...\n"
"       archiv -P|--Poem [ARQUIVO...]\n"
"       archiv -iP [ARQUIVO...]\n"
"       archiv -m|--man\n"
"\n"
"DESCRICAO\n"
"       O archiv tem tres modos, alem do poema e deste manual. As opcoes\n"
"       vem antes dos nomes de arquivos; use -- para nomes que comecam\n"
"       com hifen. As opcoes curtas podem ser combinadas (por exemplo,\n"
"       -iP e --no-create -u).\n"
"\n"
"       Touch (o padrao, sem -u nem -i; tambem --touch)\n"
"              Cria cada ARQUIVO vazio, se nao existir, e atualiza os\n"
"              horarios de acesso e de modificacao dos arquivos para o\n"
"              instante atual. O conteudo nunca e alterado neste modo.\n"
"\n"
"       Uniao (-u, --union)\n"
"              archiv -u primeiro.txt segundo.txt [terceiro...]\n"
"              Acrescenta o conteudo do segundo arquivo em diante, na\n"
"              ordem dada, ao fim do primeiro. Cada conteudo acrescentado\n"
"              comeca em nova linha: se o que ja esta no arquivo nao\n"
"              terminar com quebra de linha, uma e inserida antes do\n"
"              conteudo acrescentado (tambem entre arquivos sucessivos);\n"
"              se ja terminar, nenhuma linha em branco e criada. O\n"
"              conteudo original do primeiro permanece no topo, intacto,\n"
"              e os demais arquivos nao sao alterados. Exige pelo menos\n"
"              dois arquivos. Se o primeiro nao existir, ele e criado,\n"
"              salvo com --no-create. Listar o proprio primeiro entre\n"
"              os arquivos a acrescentar e recusado, para ele nao crescer\n"
"              sem fim; os outros ainda sao acrescentados.\n"
"\n"
"       Insercao do poema (-i, --insert)\n"
"              Insere \"Via Lactea\", de Olavo Bilac, no inicio de cada\n"
"              ARQUIVO, seguido de uma linha em branco e do conteudo que\n"
"              o arquivo ja tinha. Arquivos inexistentes sao criados\n"
"              contendo so o poema, salvo com --no-create, que os\n"
"              ignora. Sem arquivos, -i apenas imprime o poema.\n"
"\n"
"CRIPTOGRAFIA\n"
        "    archiv -c nome.zip senha arquivo...   (ou --cripto)\n"
        "        Cria nome.zip com os arquivos nomeados, criptografado com\n"
        "        ZipCrypto tradicional, implementado do zero neste arquivo.\n"
        "        Aviso: se perder a senha, o arquivo se perdera, nao ha recuperacao.\n"
        "\n"
        "    archiv -d arquivo.zip senha          (ou --decript)\n"
        "        Descriptografa e extrai arquivo.zip na pasta atual,\n"
        "        conferindo o CRC de cada arquivo; aceita entradas\n"
        "        guardadas sem compressao e comprimidas com DEFLATE.\n"
        "        Senha errada e recusada sem extrair nada.\n"
        "\n"
        "    As flags nao distinguem maiusculas de minusculas: -C, --CRIPTO,\n"
        "    -D, --DECRIPT, -IP, --INSERT e --POEM tambem funcionam.\n"
        "    Erros de uso dizem o que falta e em que posicao era esperado.\n"
        "\n"
        "OPCOES\n"
"       -u, --union\n"
"              Modo de uniao, descrito acima. Nao pode ser combinado\n"
"              com -i/--insert.\n"
"\n"
"       -i, --insert\n"
"              Insere o poema no inicio de cada arquivo nomeado.\n"
"\n"
"       -P, --Poem, --poem\n"
"              Imprime \"Via Lactea\", soneto de Olavo Bilac\n"
"              (1865-1918, obra em dominio publico). Com arquivos e sem\n"
"              -i nem -u, imprime o poema e faz o touch dos arquivos.\n"
"\n"
"       -iP    As duas letras juntas: imprime o poema e, havendo\n"
"              arquivos, insere-o no inicio de cada um. Sem arquivos,\n"
"              apenas imprime o poema. Equivale a --insert --Poem.\n"
"\n"
"       -m, --man, --manual, -h, --help\n"
"              Mostra esta pagina de manual e termina. Atenção: -m e o\n"
"              manual; para alterar so o horario de modificacao, use\n"
"              --modification-only.\n"
"\n"
"       -a, --access-only\n"
"              No modo touch, altera apenas o horario de acesso.\n"
"\n"
"       --modification-only\n"
"              No modo touch, altera apenas o horario de modificacao.\n"
"\n"
"       --no-create\n"
"              Nao cria arquivo algum. No touch e na insercao, arquivos\n"
"              inexistentes sao ignorados; na uniao, se o primeiro nao\n"
"              existir, a uniao e recusada.\n"
"\n"
"       -r ARQUIVO, --reference=ARQUIVO, --reference ARQUIVO\n"
"              No modo touch, usa os horarios de acesso e modificacao\n"
"              de ARQUIVO em vez do instante atual.\n"
"\n"
"       -t STAMP, --time=STAMP, --time STAMP\n"
"              No modo touch, usa STAMP, no formato [[CC]AA]MMDDhhmm[.ss]\n"
"              em hora local, em vez do instante atual. Anos de dois\n"
"              digitos de 69 a 99 sao 19xx; de 00 a 68, 20xx.\n"
"\n"
"       --touch\n"
"              Modo touch explicito; e o comportamento padrao.\n"
"\n"
"       --version\n"
"              Mostra a versao e termina.\n"
"\n"
"       --     Encerra a leitura de opcoes.\n"
"\n"
"EXEMPLOS\n"
"       archiv nota.txt\n"
"              Cria nota.txt, se nao existir; atualiza seus horarios.\n"
"\n"
"       archiv -u primeiro.txt segundo.txt terceiro.txt\n"
"              primeiro.txt passa a conter o seu conteudo original,\n"
"              seguido do de segundo.txt e do de terceiro.txt.\n"
"\n"
"       archiv --union primeiro.txt segundo.txt\n"
"              O mesmo, com a forma longa.\n"
"\n"
"       archiv -i nota.txt        (ou: archiv --insert nota.txt)\n"
"              Insere o poema no inicio de nota.txt.\n"
"\n"
"       archiv -P                 (ou: archiv --Poem)\n"
"              Imprime o poema.\n"
"\n"
"       archiv -iP nota.txt\n"
"              Imprime o poema e insere-o no inicio de nota.txt.\n"
"\n"
"       archiv -t 202612252041 nota.txt\n"
"              Fixa os horarios de nota.txt nessa data e hora.\n"
"\n"
"       archiv --man              (ou: archiv -m)\n"
"              Mostra esta pagina.\n"
"\n"
"CODIGOS DE SAIDA\n"
"       0 em caso de sucesso; 1 se algum arquivo falhar (os demais ainda\n"
"       sao processados); 2 para uso incorreto, como opcao desconhecida\n"
"       ou -u com menos de dois arquivos.\n"
"\n"
"VEJA TAMBEM\n"
"       touch(1), cat(1)\n"
"\n"
"       \"Amai para entende-las! Pois so quem ama pode ter ouvido capaz\n"
"       de ouvir e de entender estrelas.\" - Olavo Bilac\n");
}

static int dois_digitos(const char *s)
{
    return (s[0] - '0') * 10 + (s[1] - '0');
}

/* Converte [[CC]AA]MMDDhhmm[.ss] (hora local) para time_t. */
static bool analisar_stamp(const char *s, time_t *resultado)
{
    size_t n = strcspn(s, ".");
    int segundos = 0;
    struct tm tm;
    time_t agora;
    const char *p;

    if (s[n] == '.') {
        if (strlen(s + n + 1) != 2 || !isdigit((unsigned char)s[n + 1]) ||
            !isdigit((unsigned char)s[n + 2]))
            return false;
        segundos = dois_digitos(s + n + 1);
        if (segundos > 60)
            return false;
    }
    if (n != 8 && n != 10 && n != 12)
        return false;
    for (size_t i = 0; i < n; i++)
        if (!isdigit((unsigned char)s[i]))
            return false;

    agora = time(NULL);
    if (agora == (time_t)-1 || localtime_r(&agora, &tm) == NULL)
        return false;

    p = s;
    if (n == 12) {
        tm.tm_year = dois_digitos(p) * 100 + dois_digitos(p + 2) - 1900;
        p += 4;
    } else if (n == 10) {
        int ano = dois_digitos(p);
        tm.tm_year = (ano >= 69 ? 1900 + ano : 2000 + ano) - 1900;
        p += 2;
    }
    tm.tm_mon = dois_digitos(p) - 1;
    tm.tm_mday = dois_digitos(p + 2);
    tm.tm_hour = dois_digitos(p + 4);
    tm.tm_min = dois_digitos(p + 6);
    tm.tm_sec = segundos;
    tm.tm_isdst = -1;

    if (tm.tm_mon < 0 || tm.tm_mon > 11 || tm.tm_mday < 1 ||
        tm.tm_mday > 31 || tm.tm_hour > 23 || tm.tm_min > 59)
        return false;

    *resultado = mktime(&tm);
    return *resultado != (time_t)-1;
}

struct opcoes {
    bool somente_acesso;
    bool somente_modificacao;
    bool nao_criar;
    bool poema;
    int pos_uniao;
    int pos_inserir;
    bool uniao;
    bool inserir;
    bool tem_referencia;
    bool tem_stamp;
    struct timespec referencia[2];
    time_t stamp;
};

static bool definir_referencia(struct opcoes *op, const char *valor)
{
    struct stat st;
    if (stat(valor, &st) != 0) {
        perror(valor);
        return false;
    }
    op->referencia[0] = st.st_atim;
    op->referencia[1] = st.st_mtim;
    op->tem_referencia = true;
    op->tem_stamp = false;
    return true;
}

static bool definir_stamp(struct opcoes *op, const char *valor)
{
    if (!analisar_stamp(valor, &op->stamp)) {
        fprintf(stderr, "%s: data invalida: %s\n", programa, valor);
        return false;
    }
    op->tem_stamp = true;
    op->tem_referencia = false;
    return true;
}

static bool escrever_tudo(int fd, const char *dados, size_t tamanho)
{
    while (tamanho > 0) {
        ssize_t n = write(fd, dados, tamanho);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            return false;
        }
        dados += n;
        tamanho -= (size_t)n;
    }
    return true;
}

static int tocar(const char *caminho, const struct opcoes *op)
{
    struct stat st;
    struct timespec tempos[2];

    if (stat(caminho, &st) != 0) {
        int fd;
        if (errno != ENOENT) {
            perror(caminho);
            return 1;
        }
        if (op->nao_criar)
            return 0;
        fd = open(caminho, O_CREAT | O_WRONLY, 0666);
        if (fd < 0) {
            perror(caminho);
            return 1;
        }
        if (close(fd) != 0) {
            perror(caminho);
            return 1;
        }
    }

    if (op->tem_referencia) {
        tempos[0] = op->referencia[0];
        tempos[1] = op->referencia[1];
    } else if (op->tem_stamp) {
        tempos[0].tv_sec = tempos[1].tv_sec = op->stamp;
        tempos[0].tv_nsec = tempos[1].tv_nsec = 0;
    } else {
        tempos[0].tv_nsec = tempos[1].tv_nsec = UTIME_NOW;
        tempos[0].tv_sec = tempos[1].tv_sec = 0;
    }

    if (op->somente_acesso && !op->somente_modificacao)
        tempos[1].tv_nsec = UTIME_OMIT;
    if (op->somente_modificacao && !op->somente_acesso)
        tempos[0].tv_nsec = UTIME_OMIT;

    if (utimensat(AT_FDCWD, caminho, tempos, 0) != 0) {
        perror(caminho);
        return 1;
    }
    return 0;
}

/*
 * Uniao (-u, --union): acrescenta, na ordem dada,
 * o conteudo de cada arquivo de `fontes` ao fim de `primeiro`.
 * O conteudo original de `primeiro` permanece no topo, intacto;
 * cada conteudo acrescentado comeca em nova linha: uma quebra
 * de linha e inserida antes dele se o destino, ou a fonte
 * anterior, nao terminar com uma (sem criar linha em branco se
 * ja terminar; arquivos vazios nao inserem nada).
 * as fontes nao sao alteradas. Se `primeiro` nao existir, ele e
 * criado (salvo com --no-create). Uma fonte que seja o proprio
 * `primeiro` e recusada, para o arquivo nao crescer sem fim.
 */
static int unir(const char *primeiro, char **fontes, int nfontes,
                bool nao_criar)
{
    struct stat st_destino;
    int destino;
    bool tem_conteudo = false;
    char ultimo_byte = '\n';
    int estado = 0;

    if (stat(primeiro, &st_destino) != 0) {
        if (errno != ENOENT) {
            perror(primeiro);
            return 1;
        }
        if (nao_criar) {
            fprintf(stderr, "%s: %s nao existe e -c impede cria-lo\n",
                    programa, primeiro);
            return 1;
        }
    }

    destino = open(primeiro, O_RDWR | O_CREAT | O_APPEND, 0666);
    if (destino < 0) {
        perror(primeiro);
        return 1;
    }
    if (fstat(destino, &st_destino) != 0) {
        perror(primeiro);
        close(destino);
        return 1;
    }

    if (st_destino.st_size > 0) {
        if (pread(destino, &ultimo_byte, 1, st_destino.st_size - 1) != 1) {
            perror(primeiro);
            close(destino);
            return 1;
        }
        tem_conteudo = true;
    }

    for (int i = 0; i < nfontes; i++) {
        struct stat st_fonte;
        char buffer[8192];
        bool primeiro_trecho = true;
        ssize_t lidos;
        int origem = open(fontes[i], O_RDONLY);

        if (origem < 0) {
            perror(fontes[i]);
            estado = 1;
            continue;
        }
        if (fstat(origem, &st_fonte) != 0) {
            perror(fontes[i]);
            estado = 1;
            close(origem);
            continue;
        }
        if (st_fonte.st_dev == st_destino.st_dev &&
            st_fonte.st_ino == st_destino.st_ino) {
            fprintf(stderr,
                    "%s: %s e o proprio arquivo de destino; ignorado\n",
                    programa, fontes[i]);
            estado = 1;
            close(origem);
            continue;
        }

        while ((lidos = read(origem, buffer, sizeof buffer)) > 0) {
            if (primeiro_trecho && tem_conteudo && ultimo_byte != '\n' &&
                !escrever_tudo(destino, "\n", 1)) {
                perror(primeiro);
                estado = 1;
                break;
            }
            primeiro_trecho = false;
            ultimo_byte = buffer[lidos - 1];
            tem_conteudo = true;
            if (!escrever_tudo(destino, buffer, (size_t)lidos)) {
                perror(primeiro);
                estado = 1;
                break;
            }
        }
        if (lidos < 0) {
            perror(fontes[i]);
            estado = 1;
        }
        close(origem);
    }

    if (close(destino) != 0) {
        perror(primeiro);
        estado = 1;
    }
    return estado;
}

/*
 * Insercao (-i, --insert): poe o poema no inicio do arquivo,
 * seguido de uma linha em branco e do conteudo anterior. O
 * conteudo anterior e lido por inteiro antes de reescrever.
 */
static int inserir_poema(const char *caminho, bool nao_criar)
{
    char *antigo = NULL;
    size_t tamanho = 0;
    size_t capacidade = 0;
    int fd = open(caminho, O_RDONLY);
    bool ok;

    if (fd < 0) {
        if (errno != ENOENT) {
            perror(caminho);
            return 1;
        }
        if (nao_criar)
            return 0;
    } else {
        for (;;) {
            ssize_t lidos;
            if (tamanho == capacidade) {
                size_t nova = capacidade == 0 ? 8192 : capacidade * 2;
                char *maior = realloc(antigo, nova);
                if (maior == NULL) {
                    perror(caminho);
                    free(antigo);
                    close(fd);
                    return 1;
                }
                antigo = maior;
                capacidade = nova;
            }
            lidos = read(fd, antigo + tamanho, capacidade - tamanho);
            if (lidos < 0) {
                if (errno == EINTR)
                    continue;
                perror(caminho);
                free(antigo);
                close(fd);
                return 1;
            }
            if (lidos == 0)
                break;
            tamanho += (size_t)lidos;
        }
        close(fd);
    }

    fd = open(caminho, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) {
        perror(caminho);
        free(antigo);
        return 1;
    }
    ok = escrever_tudo(fd, poema, strlen(poema));
    if (ok && tamanho > 0)
        ok = escrever_tudo(fd, "\n", 1) &&
             escrever_tudo(fd, antigo, tamanho);
    if (!ok)
        perror(caminho);
    if (close(fd) != 0) {
        perror(caminho);
        ok = false;
    }
    free(antigo);
    return ok ? 0 : 1;
}

/* ---- ZIP com ZipCrypto, do zero, so com a biblioteca padrao/POSIX ---- */
static uint32_t tabela_crc[256];
static int tabela_crc_pronta = 0;
static void prepara_crc(void) {
    if (tabela_crc_pronta) return;
    for (uint32_t n = 0; n < 256; n++) {
        uint32_t c = n;
        for (int k = 0; k < 8; k++) c = (c & 1) ? 0xedb88320u ^ (c >> 1) : c >> 1;
        tabela_crc[n] = c;
    }
    tabela_crc_pronta = 1;
}
static uint32_t crc32_dados(const unsigned char *dados, size_t tamanho) {
    prepara_crc();
    uint32_t c = 0xffffffffu;
    for (size_t i = 0; i < tamanho; i++) c = tabela_crc[(c ^ dados[i]) & 0xff] ^ (c >> 8);
    return c ^ 0xffffffffu;
}
static uint32_t crc32_um(uint32_t c, unsigned char b) {
    prepara_crc();
    return tabela_crc[(c ^ b) & 0xff] ^ (c >> 8);
}
struct zipcrypto { uint32_t chave[3]; };
static void zipcrypto_atualiza(struct zipcrypto *z, unsigned char c) {
    z->chave[0] = crc32_um(z->chave[0], c);
    z->chave[1] = (z->chave[1] + (z->chave[0] & 0xff)) * 134775813u + 1;
    z->chave[2] = crc32_um(z->chave[2], (unsigned char)(z->chave[1] >> 24));
}
static void zipcrypto_inicia(struct zipcrypto *z, const char *senha) {
    z->chave[0] = 305419896u; z->chave[1] = 591751049u; z->chave[2] = 878082192u;
    for (const unsigned char *p = (const unsigned char *)senha; *p; p++) zipcrypto_atualiza(z, *p);
}
static unsigned char zipcrypto_byte(struct zipcrypto *z) {
    uint32_t t = z->chave[2] | 2;
    return (unsigned char)((t * (t ^ 1)) >> 8);
}
static unsigned char zipcrypto_cifra(struct zipcrypto *z, unsigned char c) {
    unsigned char r = (unsigned char)(c ^ zipcrypto_byte(z));
    zipcrypto_atualiza(z, c);
    return r;
}
static unsigned char zipcrypto_decifra(struct zipcrypto *z, unsigned char c) {
    unsigned char r = (unsigned char)(c ^ zipcrypto_byte(z));
    zipcrypto_atualiza(z, r);
    return r;
}
static int escreve16(FILE *f, unsigned v) { return fputc(v & 0xff, f) != EOF && fputc((v >> 8) & 0xff, f) != EOF; }
static int escreve32(FILE *f, uint32_t v) { return escreve16(f, v & 0xffff) && escreve16(f, (v >> 16) & 0xffff); }
static unsigned le16(const unsigned char *p) { return p[0] | (p[1] << 8); }
static uint32_t le32(const unsigned char *p) { return p[0] | (p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static unsigned char *le_arquivo(const char *nome, size_t *tamanho) {
    FILE *f = fopen(nome, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long n = ftell(f);
    if (n < 0 || fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
    unsigned char *dados = malloc(n ? (size_t)n : 1);
    if (!dados) { fclose(f); return NULL; }
    if (n && fread(dados, 1, (size_t)n, f) != (size_t)n) { free(dados); fclose(f); return NULL; }
    fclose(f); *tamanho = (size_t)n; return dados;
}
/* Inflate (DEFLATE, RFC 1951) do zero, para abrir zips comprimidos. */
struct bits { const unsigned char *dados; size_t tamanho, pos; unsigned reserva; int nbits; };
static int pega_bits(struct bits *b, int n) {
    while (b->nbits < n) {
        if (b->pos >= b->tamanho) return -1;
        b->reserva |= (unsigned)b->dados[b->pos++] << b->nbits;
        b->nbits += 8;
    }
    int v = (int)(b->reserva & ((1u << n) - 1));
    b->reserva >>= n; b->nbits -= n; return v;
}
struct huffman { short contagem[16]; short simbolos[288]; };
static int huffman_monta(struct huffman *h, const unsigned char *comprimentos, int n) {
    memset(h->contagem, 0, sizeof h->contagem);
    for (int i = 0; i < n; i++) h->contagem[comprimentos[i]]++;
    if (h->contagem[0] == n) return -1;
    int sobra = 1;
    for (int i = 1; i < 16; i++) { sobra = (sobra << 1) - h->contagem[i]; if (sobra < 0) return -1; }
    short desloc[16] = {0};
    for (int i = 1; i < 15; i++) desloc[i + 1] = desloc[i] + h->contagem[i];
    for (int i = 0; i < n; i++) if (comprimentos[i]) h->simbolos[desloc[comprimentos[i]]++] = (short)i;
    return 0;
}
static int huffman_decodifica(struct bits *b, const struct huffman *h) {
    int codigo = 0, primeiro = 0, indice = 0;
    for (int i = 1; i < 16; i++) {
        int bit = pega_bits(b, 1);
        if (bit < 0) return -1;
        codigo |= bit;
        int conta = h->contagem[i];
        if (codigo - primeiro < conta) return h->simbolos[indice + codigo - primeiro];
        indice += conta; primeiro = (primeiro + conta) << 1; codigo <<= 1;
    }
    return -1;
}
static int infla(const unsigned char *entrada, size_t tam_entrada, unsigned char *saida, size_t tam_saida) {
    static const short base_compr[] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
    static const short extra_compr[] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
    static const short base_dist[] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
    static const short extra_dist[] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
    struct bits b = {entrada, tam_entrada, 0, 0, 0};
    size_t produzido = 0;
    for (;;) {
        int ultimo = pega_bits(&b, 1), tipo = pega_bits(&b, 2);
        if (ultimo < 0 || tipo < 0 || tipo == 3) return -1;
        if (tipo == 0) {
            b.reserva = 0; b.nbits = 0;
            if (b.pos + 4 > b.tamanho) return -1;
            unsigned n = le16(b.dados + b.pos);
            if (n != (unsigned)(le16(b.dados + b.pos + 2) ^ 0xffff)) return -1;
            b.pos += 4;
            if (b.pos + n > b.tamanho || produzido + n > tam_saida) return -1;
            memcpy(saida + produzido, b.dados + b.pos, n);
            b.pos += n; produzido += n;
        } else {
            unsigned char compr[320];
            int nlit = 288, ndist = 32;
            if (tipo == 1) {
                for (int i = 0; i < 144; i++) compr[i] = 8;
                for (int i = 144; i < 256; i++) compr[i] = 9;
                for (int i = 256; i < 280; i++) compr[i] = 7;
                for (int i = 280; i < 288; i++) compr[i] = 8;
                for (int i = 0; i < 32; i++) compr[288 + i] = 5;
            } else {
                static const unsigned char ordem[] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
                nlit = pega_bits(&b, 5) + 257; ndist = pega_bits(&b, 5) + 1;
                int ncod = pega_bits(&b, 4) + 4;
                if (nlit > 288 || ndist > 32) return -1;
                unsigned char compr_cod[19] = {0};
                for (int i = 0; i < ncod; i++) { int v = pega_bits(&b, 3); if (v < 0) return -1; compr_cod[ordem[i]] = (unsigned char)v; }
                struct huffman hc;
                if (huffman_monta(&hc, compr_cod, 19) != 0) return -1;
                int total = nlit + ndist, i = 0;
                while (i < total) {
                    int simbolo = huffman_decodifica(&b, &hc);
                    if (simbolo < 0) return -1;
                    if (simbolo < 16) compr[i++] = (unsigned char)simbolo;
                    else if (simbolo == 16) {
                        if (!i) return -1;
                        int repete = pega_bits(&b, 2) + 3;
                        if (i + repete > total) return -1;
                        while (repete--) { compr[i] = compr[i - 1]; i++; }
                    } else if (simbolo == 17) {
                        int repete = pega_bits(&b, 3) + 3;
                        if (i + repete > total) return -1;
                        while (repete--) compr[i++] = 0;
                    } else {
                        int repete = pega_bits(&b, 7) + 11;
                        if (i + repete > total) return -1;
                        while (repete--) compr[i++] = 0;
                    }
                }
                if (!compr[256]) return -1;
            }
            struct huffman hl, hd;
            if (huffman_monta(&hl, compr, nlit) != 0 || huffman_monta(&hd, compr + nlit, ndist) != 0) return -1;
            for (;;) {
                int simbolo = huffman_decodifica(&b, &hl);
                if (simbolo < 0) return -1;
                if (simbolo == 256) break;
                if (simbolo < 256) {
                    if (produzido >= tam_saida) return -1;
                    saida[produzido++] = (unsigned char)simbolo;
                } else {
                    simbolo -= 257;
                    if (simbolo >= 29) return -1;
                    int comprimento = base_compr[simbolo];
                    if (extra_compr[simbolo]) { int v = pega_bits(&b, extra_compr[simbolo]); if (v < 0) return -1; comprimento += v; }
                    int ds = huffman_decodifica(&b, &hd);
                    if (ds < 0 || ds >= 30) return -1;
                    int distancia = base_dist[ds];
                    if (extra_dist[ds]) { int v = pega_bits(&b, extra_dist[ds]); if (v < 0) return -1; distancia += v; }
                    if ((size_t)distancia > produzido || produzido + (size_t)comprimento > tam_saida) return -1;
                    while (comprimento--) { saida[produzido] = saida[produzido - distancia]; produzido++; }
                }
            }
        }
        if (ultimo) break;
    }
    return produzido == tam_saida ? 0 : -1;
}
struct entrada_zip {
    char *nome; unsigned char *dados; size_t tamanho;
    uint32_t crc, deslocamento; unsigned hora, data;
};
static int termina_zip(const char *nome) {
    size_t n = strlen(nome);
    return n > 4 && igual_ci(nome + n - 4, ".zip");
}
static const char *nome_no_zip(const char *caminho) {
    while (caminho[0] == '.' && caminho[1] == '/') caminho += 2;
    while (*caminho == '/') caminho++;
    return caminho;
}
static void hora_dos(time_t quando, unsigned *hora, unsigned *data) {
    struct tm *t = localtime(&quando);
    if (!t || t->tm_year < 80) { *hora = 0; *data = (1 << 5) | 1; return; }
    if (t->tm_year > 207) t->tm_year = 207;
    *hora = (unsigned)(t->tm_hour << 11 | t->tm_min << 5 | t->tm_sec / 2);
    *data = (unsigned)((t->tm_year - 80) << 9 | (t->tm_mon + 1) << 5 | t->tm_mday);
}
static void cabecalho_aleatorio(unsigned char cab[12], uint32_t crc) {
    FILE *f = fopen("/dev/urandom", "rb");
    if (!f || fread(cab, 1, 11, f) != 11) {
        unsigned semente = (unsigned)time(NULL) ^ (unsigned)getpid() ^ crc;
        for (int i = 0; i < 11; i++) { semente = semente * 1103515245u + 12345u; cab[i] = (unsigned char)(semente >> 16); }
    }
    if (f) fclose(f);
    cab[11] = (unsigned char)(crc >> 24);
}
static int cria_zip_criptografado(const char *zip, int pos_zip, const char *senha, int pos_senha,
                                  char **arquivos, int *posicoes, int quantidade) {
    if (!termina_zip(zip)) {
        fprintf(stderr, "%s: falta a extensao .zip no nome da posicao %d: %s (esperado algo como nome.zip)\n", programa, pos_zip, zip);
        return 2;
    }
    if (!*senha) {
        fprintf(stderr, "%s: falta a senha: a da posicao %d esta vazia\n", programa, pos_senha);
        return 2;
    }
    struct entrada_zip *entradas = calloc((size_t)quantidade, sizeof *entradas);
    if (!entradas) { fprintf(stderr, "%s: sem memoria\n", programa); return 1; }
    int resultado = 1;
    for (int i = 0; i < quantidade; i++) {
        struct stat st;
        if (strcmp(arquivos[i], zip) == 0) {
            fprintf(stderr, "%s: o arquivo da posicao %d e o proprio zip da posicao %d: %s\n", programa, posicoes[i], pos_zip, zip);
            goto fim;
        }
        if (stat(arquivos[i], &st) != 0) {
            fprintf(stderr, "%s: nao consegui ler o arquivo da posicao %d: %s: %s\n", programa, posicoes[i], arquivos[i], strerror(errno));
            goto fim;
        }
        if (!S_ISREG(st.st_mode)) {
            fprintf(stderr, "%s: o item da posicao %d nao e um arquivo comum: %s\n", programa, posicoes[i], arquivos[i]);
            goto fim;
        }
        if (st.st_size > 0xffffff00LL) {
            fprintf(stderr, "%s: arquivo grande demais para zip de 32 bits na posicao %d: %s\n", programa, posicoes[i], arquivos[i]);
            goto fim;
        }
        const char *nome = nome_no_zip(arquivos[i]);
        if (!*nome || strstr(nome, "../") || strcmp(nome, "..") == 0) {
            fprintf(stderr, "%s: nome nao aceito dentro do zip na posicao %d: %s\n", programa, posicoes[i], arquivos[i]);
            goto fim;
        }
        entradas[i].nome = strdup(nome);
        entradas[i].dados = le_arquivo(arquivos[i], &entradas[i].tamanho);
        if (!entradas[i].nome || !entradas[i].dados) {
            fprintf(stderr, "%s: nao consegui ler o arquivo da posicao %d: %s\n", programa, posicoes[i], arquivos[i]);
            goto fim;
        }
        entradas[i].crc = crc32_dados(entradas[i].dados, entradas[i].tamanho);
        hora_dos(st.st_mtime, &entradas[i].hora, &entradas[i].data);
    }
    {
        FILE *f = fopen(zip, "wb");
        if (!f) {
            fprintf(stderr, "%s: nao consegui criar o zip da posicao %d: %s: %s\n", programa, pos_zip, zip, strerror(errno));
            goto fim;
        }
        int ok = 1;
        uint32_t deslocamento = 0;
        for (int i = 0; ok && i < quantidade; i++) {
            struct entrada_zip *e = &entradas[i];
            size_t nome_tam = strlen(e->nome);
            e->deslocamento = deslocamento;
            ok = escreve32(f, 0x04034b50u) && escreve16(f, 20) && escreve16(f, 0x0801) &&
                 escreve16(f, 0) && escreve16(f, e->hora) && escreve16(f, e->data) &&
                 escreve32(f, e->crc) && escreve32(f, (uint32_t)e->tamanho + 12) &&
                 escreve32(f, (uint32_t)e->tamanho) && escreve16(f, (unsigned)nome_tam) && escreve16(f, 0) &&
                 fwrite(e->nome, 1, nome_tam, f) == nome_tam;
            struct zipcrypto z; zipcrypto_inicia(&z, senha);
            unsigned char cab[12]; cabecalho_aleatorio(cab, e->crc);
            for (int k = 0; ok && k < 12; k++) ok = fputc(zipcrypto_cifra(&z, cab[k]), f) != EOF;
            for (size_t k = 0; ok && k < e->tamanho; k++) ok = fputc(zipcrypto_cifra(&z, e->dados[k]), f) != EOF;
            deslocamento += (uint32_t)(30 + nome_tam + 12 + e->tamanho);
        }
        uint32_t inicio_central = deslocamento;
        for (int i = 0; ok && i < quantidade; i++) {
            struct entrada_zip *e = &entradas[i];
            size_t nome_tam = strlen(e->nome);
            ok = escreve32(f, 0x02014b50u) && escreve16(f, 0x031e) && escreve16(f, 20) &&
                 escreve16(f, 0x0801) && escreve16(f, 0) && escreve16(f, e->hora) && escreve16(f, e->data) &&
                 escreve32(f, e->crc) && escreve32(f, (uint32_t)e->tamanho + 12) &&
                 escreve32(f, (uint32_t)e->tamanho) && escreve16(f, (unsigned)nome_tam) &&
                 escreve16(f, 0) && escreve16(f, 0) && escreve16(f, 0) && escreve16(f, 0) &&
                 escreve32(f, 0100644u << 16) && escreve32(f, e->deslocamento) &&
                 fwrite(e->nome, 1, nome_tam, f) == nome_tam;
            deslocamento += (uint32_t)(46 + nome_tam);
        }
        ok = ok && escreve32(f, 0x06054b50u) && escreve16(f, 0) && escreve16(f, 0) &&
             escreve16(f, (unsigned)quantidade) && escreve16(f, (unsigned)quantidade) &&
             escreve32(f, deslocamento - inicio_central) && escreve32(f, inicio_central) && escreve16(f, 0);
        if (fclose(f) != 0) ok = 0;
        if (!ok) {
            fprintf(stderr, "%s: erro ao escrever o zip da posicao %d: %s\n", programa, pos_zip, zip);
            remove(zip);
            goto fim;
        }
    }
    printf("Criado %s com %d arquivo(s), criptografado com ZipCrypto.\n", zip, quantidade);
    printf("Aviso: se perder a senha, o arquivo se perdera, nao ha recuperacao.\n");
    resultado = 0;
fim:
    for (int i = 0; i < quantidade; i++) { free(entradas[i].nome); free(entradas[i].dados); }
    free(entradas);
    return resultado;
}
static int caminho_seguro(const char *nome) {
    if (!*nome || nome[0] == '/' || strchr(nome, '\\')) return 0;
    const char *p = nome;
    while (*p) {
        const char *barra = strchr(p, '/');
        size_t n = barra ? (size_t)(barra - p) : strlen(p);
        if ((n == 1 && p[0] == '.') || (n == 2 && p[0] == '.' && p[1] == '.')) return 0;
        if (!barra) break;
        p = barra + 1;
    }
    return 1;
}
static int cria_pastas(const char *nome) {
    char *copia = strdup(nome);
    if (!copia) return -1;
    for (char *p = copia + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(copia, 0777) != 0 && errno != EEXIST) { free(copia); return -1; }
            *p = '/';
        }
    }
    free(copia); return 0;
}
struct saida_zip { char *nome; unsigned char *dados; size_t tamanho; int pasta; };
static int extrai_zip(const char *zip, int pos_zip, const char *senha, int pos_senha) {
    if (!termina_zip(zip)) {
        fprintf(stderr, "%s: falta a extensao .zip no nome da posicao %d: %s (esperado algo como arquivo.zip)\n", programa, pos_zip, zip);
        return 2;
    }
    if (!*senha) {
        fprintf(stderr, "%s: falta a senha: a da posicao %d esta vazia\n", programa, pos_senha);
        return 2;
    }
    size_t tamanho = 0;
    unsigned char *dados = le_arquivo(zip, &tamanho);
    if (!dados) {
        fprintf(stderr, "%s: nao consegui ler o zip da posicao %d: %s: %s\n", programa, pos_zip, zip, strerror(errno));
        return 1;
    }
    int resultado = 1;
    struct saida_zip *saidas = NULL;
    int quantidade = 0;
    size_t fim = 0;
    if (tamanho < 22) goto invalido;
    for (size_t i = tamanho - 22 + 1; i-- > 0;) {
        if (le32(dados + i) == 0x06054b50u && i + 22 + le16(dados + i + 20) == tamanho) { fim = i; break; }
        if (tamanho - i > 65557) break;
    }
    if (!fim && le32(dados) != 0x06054b50u) goto invalido;
    quantidade = le16(dados + fim + 10);
    {
        uint32_t central = le32(dados + fim + 16);
        size_t p = central;
        saidas = calloc(quantidade ? (size_t)quantidade : 1, sizeof *saidas);
        if (!saidas) { fprintf(stderr, "%s: sem memoria\n", programa); goto fim; }
        for (int i = 0; i < quantidade; i++) {
            if (p + 46 > tamanho || le32(dados + p) != 0x02014b50u) goto invalido;
            unsigned flags = le16(dados + p + 8), metodo = le16(dados + p + 10);
            unsigned hora = le16(dados + p + 12);
            uint32_t crc = le32(dados + p + 16);
            uint32_t comp = le32(dados + p + 20), original = le32(dados + p + 24);
            unsigned nome_tam = le16(dados + p + 28), extra_tam = le16(dados + p + 30), comentario_tam = le16(dados + p + 32);
            uint32_t local = le32(dados + p + 42);
            if (p + 46 + nome_tam + extra_tam + comentario_tam > tamanho) goto invalido;
            char *nome = malloc(nome_tam + 1);
            if (!nome) goto fim;
            memcpy(nome, dados + p + 46, nome_tam); nome[nome_tam] = '\0';
            saidas[i].nome = nome;
            saidas[i].pasta = nome_tam && nome[nome_tam - 1] == '/';
            if (!caminho_seguro(nome)) {
                fprintf(stderr, "%s: caminho perigoso dentro do zip da posicao %d, recusado: %s\n", programa, pos_zip, nome);
                goto fim;
            }
            if (local + 30 > tamanho || le32(dados + local) != 0x04034b50u) goto invalido;
            unsigned local_nome = le16(dados + local + 26), local_extra = le16(dados + local + 28);
            size_t inicio = (size_t)local + 30 + local_nome + local_extra;
            if (inicio + comp > tamanho) goto invalido;
            const unsigned char *conteudo = dados + inicio;
            size_t conteudo_tam = comp;
            unsigned char *decifrado = NULL;
            if (flags & 1) {
                if (comp < 12) goto invalido;
                decifrado = malloc(comp - 12 ? comp - 12 : 1);
                if (!decifrado) goto fim;
                struct zipcrypto z; zipcrypto_inicia(&z, senha);
                unsigned char cab[12];
                for (int k = 0; k < 12; k++) cab[k] = zipcrypto_decifra(&z, conteudo[k]);
                unsigned esperado = (flags & 8) ? (hora >> 8) & 0xff : (crc >> 24) & 0xff;
                if (cab[11] != esperado) {
                    fprintf(stderr, "%s: senha incorreta: a senha da posicao %d nao abre %s, do zip da posicao %d\n", programa, pos_senha, nome, pos_zip);
                    free(decifrado); goto fim;
                }
                for (size_t k = 12; k < comp; k++) decifrado[k - 12] = zipcrypto_decifra(&z, conteudo[k]);
                conteudo = decifrado; conteudo_tam = comp - 12;
            }
            saidas[i].dados = malloc(original ? original : 1);
            saidas[i].tamanho = original;
            int ok;
            if (!saidas[i].dados) ok = 0;
            else if (metodo == 0) { ok = conteudo_tam == original; if (ok) memcpy(saidas[i].dados, conteudo, original); }
            else if (metodo == 8) ok = infla(conteudo, conteudo_tam, saidas[i].dados, original) == 0;
            else {
                fprintf(stderr, "%s: metodo de compressao %u nao suportado em %s, do zip da posicao %d\n", programa, metodo, nome, pos_zip);
                free(decifrado); goto fim;
            }
            free(decifrado);
            if (!ok || crc32_dados(saidas[i].dados, original) != crc) {
                fprintf(stderr, "%s: conteudo corrompido ou senha incorreta em %s, do zip da posicao %d (senha da posicao %d)\n", programa, nome, pos_zip, pos_senha);
                goto fim;
            }
            p += 46 + nome_tam + extra_tam + comentario_tam;
        }
        for (int i = 0; i < quantidade; i++) {
            if (saidas[i].pasta) {
                if (cria_pastas(saidas[i].nome) != 0 || (mkdir(saidas[i].nome, 0777) != 0 && errno != EEXIST)) {
                    fprintf(stderr, "%s: nao consegui criar a pasta %s: %s\n", programa, saidas[i].nome, strerror(errno));
                    goto fim;
                }
                printf("Extraido %s\n", saidas[i].nome);
                continue;
            }
            if (cria_pastas(saidas[i].nome) != 0) {
                fprintf(stderr, "%s: nao consegui criar as pastas de %s: %s\n", programa, saidas[i].nome, strerror(errno));
                goto fim;
            }
            FILE *f = fopen(saidas[i].nome, "wb");
            if (!f || (saidas[i].tamanho && fwrite(saidas[i].dados, 1, saidas[i].tamanho, f) != saidas[i].tamanho) || fclose(f) != 0) {
                fprintf(stderr, "%s: nao consegui escrever %s: %s\n", programa, saidas[i].nome, strerror(errno));
                if (f) fclose(f);
                goto fim;
            }
            printf("Extraido %s\n", saidas[i].nome);
        }
    }
    resultado = 0;
    goto fim;
invalido:
    fprintf(stderr, "%s: o arquivo da posicao %d nao e um zip valido: %s\n", programa, pos_zip, zip);
fim:
    if (saidas) for (int i = 0; i < quantidade; i++) { free(saidas[i].nome); free(saidas[i].dados); }
    free(saidas); free(dados);
    return resultado;
}
static int modo_zip(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--") == 0) return -1;
        int cripto = igual_ci(argv[i], "-c") || igual_ci(argv[i], "--cripto");
        int decript = igual_ci(argv[i], "-d") || igual_ci(argv[i], "--decript");
        const char *zip_embutido = NULL;
        if (comeca_ci(argv[i], "--cripto=")) { cripto = 1; zip_embutido = argv[i] + 9; }
        if (comeca_ci(argv[i], "--decript=")) { decript = 1; zip_embutido = argv[i] + 10; }
        if (!cripto && !decript) continue;
        const char *flag = cripto ? "-c/--cripto" : "-d/--decript";
        int pos_zip = zip_embutido ? i : i + 1;
        const char *zip = zip_embutido ? zip_embutido : (i + 1 < argc ? argv[i + 1] : NULL);
        if (!zip || !*zip) {
            fprintf(stderr, "%s: falta o nome do zip depois de %s (posicao %d): esperado nome.zip na posicao %d\n", programa, flag, i, i + 1);
            return 2;
        }
        int pos_senha = zip_embutido ? i + 1 : i + 2;
        if (pos_senha >= argc) {
            fprintf(stderr, "%s: falta a senha depois de %s e de %s: esperada na posicao %d\n", programa, flag, zip, pos_senha);
            return 2;
        }
        const char *senha = argv[pos_senha];
        if (decript) {
            for (int k = 1; k < argc; k++) {
                if (k == i || k == pos_zip || k == pos_senha) continue;
                fprintf(stderr, "%s: argumento a mais para %s na posicao %d: %s (esperado apenas arquivo.zip e senha)\n", programa, flag, k, argv[k]);
                return 2;
            }
            return extrai_zip(zip, pos_zip, senha, pos_senha);
        }
        char **arquivos = malloc(sizeof(char *) * (size_t)argc);
        int *posicoes = malloc(sizeof(int) * (size_t)argc);
        if (!arquivos || !posicoes) { free(arquivos); free(posicoes); return 1; }
        int quantidade = 0;
        for (int k = 1; k < argc; k++) {
            if (k == i || k == pos_zip || k == pos_senha) continue;
            if (k < i && argv[k][0] == '-' && argv[k][1]) {
                fprintf(stderr, "%s: a opcao %s da posicao %d nao se combina com %s da posicao %d\n", programa, argv[k], k, flag, i);
                free(arquivos); free(posicoes); return 2;
            }
            arquivos[quantidade] = argv[k]; posicoes[quantidade] = k; quantidade++;
        }
        if (!quantidade) {
            fprintf(stderr, "%s: falta pelo menos um arquivo para criptografar depois de %s %s senha: esperado na posicao %d\n", programa, flag, zip, pos_senha + 1);
            free(arquivos); free(posicoes); return 2;
        }
        int r = cria_zip_criptografado(zip, pos_zip, senha, pos_senha, arquivos, posicoes, quantidade);
        free(arquivos); free(posicoes);
        return r;
    }
    return -1;
}

int main(int argc, char **argv)
{
    struct opcoes op = {0};
    bool fim_das_opcoes = false;
    int primeiro_arquivo = argc;
    int estado = 0;

    if (argc > 0 && argv[0][0] != '\0')
        programa = argv[0];
    { int r_zip = modo_zip(argc, argv); if (r_zip >= 0) return r_zip; }

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];

        if (fim_das_opcoes || arg[0] != '-' || arg[1] == '\0') {
            primeiro_arquivo = i;
            break;
        }
        if (strcmp(arg, "--") == 0) {
            fim_das_opcoes = true;
            primeiro_arquivo = i + 1;
            break;
        }

        if (arg[1] == '-') {
            /* Formas longas. */
            const char *valor = NULL;
            bool referencia = false;
            bool stamp = false;

            if (igual_ci(arg, "--man") ||
                igual_ci(arg, "--manual") ||
                igual_ci(arg, "--help")) {
                manual();
                return 0;
            } else if (igual_ci(arg, "--version")) {
                puts("archiv 1.3");
                return 0;
            } else if (igual_ci(arg, "--union")) {
                op.uniao = true; op.pos_uniao = i;
            } else if (igual_ci(arg, "--insert")) {
                op.inserir = true; op.pos_inserir = i;
            } else if (igual_ci(arg, "--Poem") ||
                       igual_ci(arg, "--poem")) {
                op.poema = true;
            } else if (igual_ci(arg, "--touch")) {
                /* Modo padrao, dito explicitamente. */
            } else if (igual_ci(arg, "--access-only")) {
                op.somente_acesso = true;
            } else if (igual_ci(arg, "--modification-only")) {
                op.somente_modificacao = true;
            } else if (igual_ci(arg, "--no-create")) {
                op.nao_criar = true;
            } else if (igual_ci(arg, "--reference")) {
                referencia = true;
            } else if (comeca_ci(arg, "--reference=")) {
                referencia = true;
                valor = arg + 12;
            } else if (igual_ci(arg, "--time") ||
                       igual_ci(arg, "--timestamp")) {
                stamp = true;
            } else if (comeca_ci(arg, "--time=")) {
                stamp = true;
                valor = arg + 7;
            } else if (comeca_ci(arg, "--timestamp=")) {
                stamp = true;
                valor = arg + 12;
            } else {
                fprintf(stderr, "%s: opcao desconhecida na posicao %d: %s\n", programa, i, arg);
                uso(stderr);
                return 2;
            }

            if (referencia || stamp) {
                if (valor == NULL) {
                    if (i + 1 >= argc) {
                        fprintf(stderr,
                                "%s: falta o valor da opcao %s (posicao %d): esperado na posicao %d\n", programa, arg, i, i + 1);
                        return 2;
                    }
                    valor = argv[++i];
                }
                if (referencia) {
                    if (!definir_referencia(&op, valor))
                        return 1;
                } else if (!definir_stamp(&op, valor)) {
                    return 2;
                }
            }
            continue;
        }

        for (size_t j = 1; arg[j] != '\0'; j++) {
            switch (tolower((unsigned char)arg[j])) {
            case 'a': op.somente_acesso = true; break;
            case 'c': case 'd':
                fprintf(stderr, "%s: -%c/--%s da posicao %d precisa vir sozinho, seguido de nome.zip e senha%s\n", programa, arg[j], arg[j] == 'c' || arg[j] == 'C' ? "cripto" : "decript", i, arg[j] == 'c' || arg[j] == 'C' ? " e dos arquivos" : "");
                return 2;
            case 'u': op.uniao = true; op.pos_uniao = i; break;
            case 'i': op.inserir = true; op.pos_inserir = i; break;
            case 'p': op.poema = true; break;
            case 'm':
            case 'h': manual(); return 0;
            case 'r':
            case 't': {
                const char *valor = arg[j + 1] != '\0' ? arg + j + 1 : NULL;
                if (valor == NULL) {
                    if (i + 1 >= argc) {
                        fprintf(stderr, "%s: falta o valor da opcao -%c (posicao %d): esperado na posicao %d\n", programa, arg[j], i, i + 1);
                        return 2;
                    }
                    valor = argv[++i];
                }
                if (arg[j] == 'r') {
                    if (!definir_referencia(&op, valor))
                        return 1;
                } else if (!definir_stamp(&op, valor)) {
                    return 2;
                }
                j = strlen(arg) - 1;
                break;
            }
            default:
                fprintf(stderr, "%s: opcao desconhecida na posicao %d (caractere %d de %s): -%c\n", programa, i, (int)j + 1, arg, arg[j]);
                uso(stderr);
                return 2;
            }
        }
    }

    if (op.uniao && op.inserir) {
        fprintf(stderr, "%s: -u/--union (posicao %d) e -i/--insert (posicao %d) nao se combinam\n", programa, op.pos_uniao, op.pos_inserir);
        uso(stderr);
        return 2;
    }

    if (op.poema)
        imprimir_poema();

    if (op.uniao) {
        if (argc - primeiro_arquivo < 2) {
            fprintf(stderr,
                    "%s: falta arquivo para -u/--union (posicao %d): sao precisos pelo menos dois arquivos, esperados a partir da posicao %d (o primeiro e um ou mais para acrescentar)\n", programa, op.pos_uniao, primeiro_arquivo);
            uso(stderr);
            return 2;
        }
        return unir(argv[primeiro_arquivo], argv + primeiro_arquivo + 1,
                    argc - primeiro_arquivo - 1, op.nao_criar);
    }

    if (op.inserir) {
        if (primeiro_arquivo >= argc) {
            if (!op.poema)
                imprimir_poema();
            return 0;
        }
        for (int i = primeiro_arquivo; i < argc; i++)
            estado |= inserir_poema(argv[i], op.nao_criar);
        return estado;
    }

    if (primeiro_arquivo >= argc) {
        if (op.poema)
            return 0;
        fprintf(stderr, "%s: falta o nome de um arquivo: esperado na posicao %d\n", programa, primeiro_arquivo);
        uso(stderr);
        return 2;
    }

    /* Padrao: touch. */
    for (int i = primeiro_arquivo; i < argc; i++)
        estado |= tocar(argv[i], &op);

    return estado;
}
