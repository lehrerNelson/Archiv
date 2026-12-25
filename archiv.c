/*
 * archiv - um touch escrito em C
 *
 * Cria arquivos vazios, se nao existirem, e atualiza os horarios
 * de acesso e/ou modificacao de arquivos existentes.
 *
 * A flag -iP imprime "Via Lactea", soneto de Olavo Bilac
 * (1865-1918, obra em dominio publico).
 *
 * A flag -u (uniao) acrescenta o conteudo do segundo arquivo em
 * diante ao fim do primeiro, que permanece no topo, intacto.
 *
 * Uso: archiv [OPCOES] ARQUIVO...
 *      archiv -iP
 *      archiv -u PRIMEIRO SEGUNDO [TERCEIRO...]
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

static void imprimir_poema(void)
{
    puts("Via Lactea");
    puts("Olavo Bilac");
    puts("");
    puts("Ora (direis) ouvir estrelas! Certo");
    puts("Perdeste o senso! E eu vos direi, no entanto,");
    puts("Que, para ouvi-las, muita vez desperto");
    puts("E abro as janelas, palido de espanto...");
    puts("");
    puts("E conversamos toda a noite, enquanto");
    puts("A Via Lactea, como um palio aberto,");
    puts("Cintila. E, ao vir do sol, saudoso e em pranto,");
    puts("Inda as procuro pelo ceu deserto.");
    puts("");
    puts("Direis agora: \"Tresloucado amigo!");
    puts("Que conversas com elas? Que sentido");
    puts("Tem o que dizem, quando estao contigo?\"");
    puts("");
    puts("E eu vos direi: \"Amai para entende-las!");
    puts("Pois so quem ama pode ter ouvido");
    puts("Capaz de ouvir e de entender estrelas.\"");
}

static void uso(FILE *saida)
{
    fprintf(saida,
        "Uso: %s [OPCOES] ARQUIVO...\n"
        "     %s -iP\n"
        "     %s -u PRIMEIRO SEGUNDO [TERCEIRO...]\n\n"
        "Cria cada ARQUIVO, se nao existir, e atualiza seus horarios\n"
        "de acesso e modificacao para o instante atual.\n\n"
        "Opcoes:\n"
        "  -a               altera apenas o horario de acesso\n"
        "  -c, --no-create  nao cria arquivo algum\n"
        "  -m               altera apenas o horario de modificacao\n"
        "  -r ARQUIVO       usa os horarios de ARQUIVO como referencia\n"
        "  -t STAMP         usa [[CC]AA]MMDDhhmm[.ss] em vez do instante atual\n"
        "  -u, --union      uniao: acrescenta o conteudo do SEGUNDO arquivo\n"
        "                   em diante ao fim do PRIMEIRO, na ordem dada; o\n"
        "                   conteudo original do PRIMEIRO fica no topo,\n"
        "                   intacto, e os demais arquivos nao sao alterados\n"
        "  -iP, --poem      imprime \"Via Lactea\", de Olavo Bilac; sem\n"
        "                   arquivos, imprime o poema e termina\n"
        "  -h, --help       mostra esta ajuda e termina\n"
        "      --version    mostra a versao e termina\n"
        "  --               encerra a leitura de opcoes\n",
        programa, programa, programa);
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
    bool uniao;
    bool tem_referencia;
    bool tem_stamp;
    struct timespec referencia[2];
    time_t stamp;
};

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
 * Uniao (-u): acrescenta, na ordem dada e sem nenhum separador,
 * o conteudo de cada arquivo de `fontes` ao fim de `primeiro`.
 * O conteudo original de `primeiro` permanece no topo, intacto;
 * as fontes nao sao alteradas. Se `primeiro` nao existir, ele e
 * criado (salvo com -c/--no-create). Uma fonte que seja o proprio
 * `primeiro` e recusada, para o arquivo nao crescer sem fim.
 */
static int unir(const char *primeiro, char **fontes, int nfontes,
                bool nao_criar)
{
    struct stat st_destino;
    int destino;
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

    destino = open(primeiro, O_WRONLY | O_CREAT | O_APPEND, 0666);
    if (destino < 0) {
        perror(primeiro);
        return 1;
    }
    if (fstat(destino, &st_destino) != 0) {
        perror(primeiro);
        close(destino);
        return 1;
    }

    for (int i = 0; i < nfontes; i++) {
        struct stat st_fonte;
        char buffer[8192];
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
            ssize_t escritos = 0;
            while (escritos < lidos) {
                ssize_t n = write(destino, buffer + escritos,
                                  (size_t)(lidos - escritos));
                if (n < 0) {
                    if (errno == EINTR)
                        continue;
                    perror(primeiro);
                    estado = 1;
                    break;
                }
                escritos += n;
            }
            if (estado != 0)
                break;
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
        if (strcmp(arg, "--help") == 0) {
            uso(stdout);
            return 0;
        }
        if (strcmp(arg, "--version") == 0) {
            puts("archiv 1.1");
            return 0;
        }
        if (strcmp(arg, "--poem") == 0) {
            op.poema = true;
            continue;
        }
        if (strcmp(arg, "--union") == 0) {
            op.uniao = true;
            continue;
        }
        if (strcmp(arg, "--no-create") == 0) {
            op.nao_criar = true;
            continue;
        }
        if (arg[1] == '-') {
            fprintf(stderr, "%s: opcao desconhecida: %s\n", programa, arg);
            uso(stderr);
            return 2;
        }

        for (size_t j = 1; arg[j] != '\0'; j++) {
            switch (arg[j]) {
            case 'a': op.somente_acesso = true; break;
            case 'c': op.nao_criar = true; break;
            case 'm': op.somente_modificacao = true; break;
            case 'u': op.uniao = true; break;
            case 'h': uso(stdout); return 0;
            /* -iP: as duas letras juntas pedem o poema. */
            case 'i':
            case 'P': op.poema = true; break;
            case 'r':
            case 't': {
                const char *valor = arg[j + 1] != '\0' ? arg + j + 1 : NULL;
                if (valor == NULL) {
                    if (i + 1 >= argc) {
                        fprintf(stderr, "%s: a opcao -%c exige um argumento\n",
                                programa, arg[j]);
                        return 2;
                    }
                    valor = argv[++i];
                }
                if (arg[j] == 'r') {
                    struct stat st;
                    if (stat(valor, &st) != 0) {
                        perror(valor);
                        return 1;
                    }
                    op.referencia[0] = st.st_atim;
                    op.referencia[1] = st.st_mtim;
                    op.tem_referencia = true;
                    op.tem_stamp = false;
                } else {
                    if (!analisar_stamp(valor, &op.stamp)) {
                        fprintf(stderr, "%s: data invalida: %s\n",
                                programa, valor);
                        return 2;
                    }
                    op.tem_stamp = true;
                    op.tem_referencia = false;
                }
                j = strlen(arg) - 1;
                break;
            }
            default:
                fprintf(stderr, "%s: opcao desconhecida: -%c\n",
                        programa, arg[j]);
                uso(stderr);
                return 2;
            }
        }
    }

    if (op.poema)
        imprimir_poema();

    if (op.uniao) {
        if (argc - primeiro_arquivo < 2) {
            fprintf(stderr,
                    "%s: -u exige pelo menos dois arquivos: "
                    "o primeiro e um ou mais para acrescentar\n",
                    programa);
            uso(stderr);
            return 2;
        }
        return unir(argv[primeiro_arquivo], argv + primeiro_arquivo + 1,
                    argc - primeiro_arquivo - 1, op.nao_criar);
    }

    if (primeiro_arquivo >= argc) {
        if (op.poema)
            return 0;
        fprintf(stderr, "%s: nenhum arquivo informado\n", programa);
        uso(stderr);
        return 2;
    }

    for (int i = primeiro_arquivo; i < argc; i++)
        estado |= tocar(argv[i], &op);

    return estado;
}
