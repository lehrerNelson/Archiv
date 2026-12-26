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
        "  -m, --man        mostra a pagina de manual e termina\n"
        "                   (tambem --manual, -h e --help)\n"
        "  -a, --access-only        altera apenas o horario de acesso\n"
        "      --modification-only  altera apenas o horario de modificacao\n"
        "  -c, --no-create  nao cria arquivo algum\n"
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
"       -iP e -cu).\n"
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
"              salvo com -c/--no-create. Listar o proprio primeiro entre\n"
"              os arquivos a acrescentar e recusado, para ele nao crescer\n"
"              sem fim; os outros ainda sao acrescentados.\n"
"\n"
"       Insercao do poema (-i, --insert)\n"
"              Insere \"Via Lactea\", de Olavo Bilac, no inicio de cada\n"
"              ARQUIVO, seguido de uma linha em branco e do conteudo que\n"
"              o arquivo ja tinha. Arquivos inexistentes sao criados\n"
"              contendo so o poema, salvo com -c/--no-create, que os\n"
"              ignora. Sem arquivos, -i apenas imprime o poema.\n"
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
"       -c, --no-create\n"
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
 * criado (salvo com -c/--no-create). Uma fonte que seja o proprio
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

int main(int argc, char **argv)
{
    struct opcoes op = {0};
    bool fim_das_opcoes = false;
    int primeiro_arquivo = argc;
    int estado = 0;

    if (argc > 0 && argv[0][0] != '\0')
        programa = argv[0];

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
            case 'c': op.nao_criar = true; break;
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
