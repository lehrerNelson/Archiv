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
 * -iP           insere o poema nos arquivos, sem printar;
 *               sem arquivos, apenas imprime o poema.
 * -t, --tora    imprime so as letras puladas da Tora embutida (tora.h),
 *               lado a lado; --all imprime todas, destacando
 *               no terminal uma a cada SKIP letras; SAIDA opcional
 *               grava em arquivo (sem cores) e nao imprime o texto no terminal.
 *               Com carimbo [[CC]YY]MMDDhhmm[.ss], -t segue sendo touch.
 * -m, --man     mostra a pagina de manual (tambem --manual, -h, --help).
 *
 * Uso: archiv [OPCOES] ARQUIVO...
 *      archiv -u PRIMEIRO SEGUNDO [TERCEIRO...]
 *      archiv -iP [ARQUIVO...]
 *      archiv -t SKIP [SAIDA]   (ou --tora SKIP [SAIDA])
 *      archiv --man
 */
#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700 /* realpath (XSI) */
#define _DARWIN_C_SOURCE 1 /* macOS: st_atimespec/st_mtimespec */
#if defined(_WIN32)
#define _CRT_SECURE_NO_WARNINGS
#define _CRT_NONSTDC_NO_WARNINGS
#endif

#include <ctype.h>
#include <stdint.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tora.h" /* letras da Tora embutidas (gerado) */
#include <sys/stat.h>
#include <time.h>
#if defined(_WIN32)
/* Compatibilidade Windows/MSVC (clang --target=x86_64-pc-windows-msvc). */
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <shellapi.h>
#include <conio.h>
#include <io.h>
#include <direct.h>
#include <process.h>
#include <stdarg.h>
typedef int mode_t;
typedef ptrdiff_t ssize_t;
#ifndef STDIN_FILENO
#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#endif
#ifndef F_OK
#define F_OK 0
#endif
#ifndef AT_FDCWD
#define AT_FDCWD (-100)
#define AT_SYMLINK_NOFOLLOW 0x100
#endif
#ifndef UTIME_OMIT
#define UTIME_OMIT ((1L << 30) - 2L)
#define UTIME_NOW ((1L << 30) - 1L)
#endif
#ifndef S_ISREG
#define S_ISREG(m) (((m) & _S_IFMT) == _S_IFREG)
#endif
#ifndef S_ISDIR
#define S_ISDIR(m) (((m) & _S_IFMT) == _S_IFDIR)
#endif
#define access _access
#define unlink _unlink
#define getpid _getpid
#define isatty _isatty
#define fileno _fileno
#define close _close
#define read _read
#define write _write
#define chmod _chmod
#define strdup _strdup
#define mkdir(p, ...) _mkdir(p)
static inline int archiv_open_win(const char *caminho, int flags, ...) {
    va_list ap; va_start(ap, flags);
    int modo = (flags & _O_CREAT) ? va_arg(ap, int) : 0;
    va_end(ap);
    return _open(caminho, flags | _O_BINARY, modo);
}
#define open archiv_open_win
static inline ssize_t pread(int fd, void *buf, size_t n, long long desloc) {
    if (_lseeki64(fd, desloc, SEEK_SET) < 0) return -1;
    return _read(fd, buf, (unsigned)n);
}
static inline int fchmod(int fd, mode_t modo) { (void)fd; (void)modo; return 0; }
static inline int fsync(int fd) { return _commit(fd); }
static inline struct tm *localtime_r(const time_t *t, struct tm *tmv) {
    return localtime_s(tmv, t) == 0 ? tmv : NULL;
}
static inline int nanosleep(const struct timespec *ts, struct timespec *resto) {
    (void)resto;
    Sleep((DWORD)(ts->tv_sec * 1000 + ts->tv_nsec / 1000000));
    return 0;
}
static inline ssize_t getline(char **linha, size_t *cap, FILE *f) {
    if (!*linha || *cap == 0) { *cap = 128; *linha = malloc(*cap); if (!*linha) return -1; }
    size_t n = 0; int c;
    while ((c = fgetc(f)) != EOF) {
        if (n + 2 > *cap) { *cap *= 2; char *novo = realloc(*linha, *cap); if (!novo) return -1; *linha = novo; }
        (*linha)[n++] = (char)c;
        if (c == '\n') break;
    }
    if (n == 0) return -1;
    (*linha)[n] = '\0';
    return (ssize_t)n;
}
static inline int mkstemp(char *modelo) {
    if (_mktemp_s(modelo, strlen(modelo) + 1) != 0) return -1;
    return _open(modelo, _O_CREAT | _O_EXCL | _O_RDWR | _O_BINARY, 0600);
}
static inline char *realpath(const char *caminho, char *resolvido) {
    return _fullpath(resolvido, caminho, resolvido ? MAX_PATH : 0);
}
static inline int utimensat(int fd, const char *caminho,
                            const struct timespec tempos[2], int flags) {
    (void)fd; (void)flags;
    HANDLE h = CreateFileA(caminho, FILE_WRITE_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1;
    FILETIME ft[2]; const FILETIME *ptr[2] = {NULL, NULL};
    for (int i = 0; i < 2; i++) {
        if (!tempos || tempos[i].tv_nsec == UTIME_NOW) {
            GetSystemTimeAsFileTime(&ft[i]); ptr[i] = &ft[i];
        } else if (tempos[i].tv_nsec != UTIME_OMIT) {
            unsigned long long v = ((unsigned long long)tempos[i].tv_sec + 11644473600ULL) * 10000000ULL
                                 + (unsigned long long)tempos[i].tv_nsec / 100ULL;
            ft[i].dwLowDateTime = (DWORD)v; ft[i].dwHighDateTime = (DWORD)(v >> 32);
            ptr[i] = &ft[i];
        }
    }
    BOOL ok = SetFileTime(h, NULL, ptr[0], ptr[1]);
    CloseHandle(h);
    return ok ? 0 : -1;
}
#endif
#else
#include <unistd.h>
#endif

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
        "     %s -t SKIP [SAIDA]   (ou --tora SKIP [SAIDA])\n"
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
        "  -t, --tora SKIP [SAIDA]  imprime so as letras puladas da Tora, lado a lado,\n"
        "                   destacadas no terminal; --all imprime todas as letras\n"
        "                   (SKIP numerico, pode ser negativo); SAIDA\n"
        "                   opcional grava em arquivo, sem imprimir o texto no terminal;\n"
        "                   barra unica estatica 0-100 no lugar, depois todos os caracteres de uma vez\n"
        "  -c, --cipher ARQUIVO [SENHA]  cria ARQUIVO.zip cifrado (ZipCrypto);\n"
        "        SENHA com exatamente 6 caracteres alfanumericos. Sem senha,\n"
        "        o conteudo do arquivo e a seed e a chave vai no .key.\n"
        "  -z, --zip ARQUIVO             cria ARQUIVO.zip sem cifra.\n"
        "  -cz, -c -z, --cipher --zip    cifra e zipa (o mesmo que -c).\n"
        "  -d, --decipher ARQUIVO.zip [SENHA|.key]\n"
        "        Decifra e extrai ARQUIVO.zip na pasta atual; sem senha,\n"
        "        extrai zip sem cifra. Aviso: se perder a senha e o .key,\n"
        "        o arquivo se perdera, nao ha recuperacao.\n"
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
        programa, programa, programa, programa, programa);
}


/* --manual --oneline / -mo: um comando por linha, com descricao
 * e exemplo, para ler de relance no terminal embarcado. */
static void manual_oneline(const char *busca)
{
    static const char *linhas[] = {
"archiv nota.txt                            touch: cria/atualiza horarios\n",
"archiv -a nota.txt                         touch: so acesso\n",
"archiv --modification-only nota.txt        touch: so modificacao\n",
"archiv --no-create nota.txt                touch: nao cria\n",
"archiv -r outro.txt nota.txt               touch: copia horarios de outro\n",
"archiv -t 202612252041 nota.txt            touch: fixa data/hora\n",
"archiv --time=202612252041 nota.txt        touch: fixa data/hora, forma longa\n",
"archiv -P                                  poema: printa\n",
"archiv -p                                  poema: printa\n",
"archiv --Poem                              poema: printa\n",
"archiv --poem                              poema: printa\n",
"archiv -iP nota.txt                        poema: insere no inicio, sem printar\n",
"archiv -i nota.txt                         insere poema no inicio (legado)\n",
"archiv -u a.txt b.txt                      uniao/append: b no fim de a\n",
"archiv --union a.txt b.txt c.txt           uniao/append: b e c no fim de a\n",
"archiv -t 50                               Tora: printa salto 50, 30/linha\n",
"archiv --tora 50                           Tora: printa salto 50\n",
"archiv --tora=-50                          Tora: salto do fim para tras\n",
"archiv -t50                                Tora: salto colado na flag\n",
"archiv -t 50 texto.txt                     Tora: grava, sobrescreve\n",
"archiv -it 50 texto.txt                    Tora: insere no fim (>>)\n",
"archiv -ti 50 texto.txt                    Tora: insere no fim (>>)\n",
"archiv -i -t 50 texto.txt                  Tora: insere no fim (>>)\n",
"archiv --insert --tora 50 texto.txt        Tora: insere no fim, forma longa\n",
"archiv --tora 50 --all                     Tora: todas, destaca 1 a cada 50\n",
"archiv --tora 50 --only                    Tora: so as puladas\n",
"archiv -c texto.txt                        cipher: printa base64 + chave primaria\n",
"archiv --cipher texto.txt                  cipher: printa na tela, forma longa\n",
"archiv -c texto.txt senha                  cipher: printa na tela com senha\n",
"archiv -ic texto.txt                       cipher: insere em .cipher + .key\n",
"archiv -i -c texto.txt                     cipher: insere em .cipher + .key\n",
"archiv --insert --cipher texto.txt         cipher: insere, forma longa\n",
"archiv -z texto.txt                        zip sem cifra\n",
"archiv --zip texto.txt                     zip sem cifra, forma longa\n",
"archiv -cz texto.txt senha                 cifra e zipa\n",
"archiv -zc texto.txt senha                 zipa e cifra\n",
"archiv -c -z texto.txt senha               cifra e zipa, flags separadas\n",
"archiv --cipher --zip texto.txt senha      cifra e zipa, forma longa\n",
"archiv -d texto.txt.zip senha              decifra e extrai\n",
"archiv --decipher texto.txt.zip senha      decifra, forma longa\n",
"archiv -d texto.txt.zip texto.txt.key      decifra com a chave\n",
"archiv -ic a.txt b.txt                     combo: cada documento entrada no zip\n",
"archiv -ic a.txt b.txt senha               combo: entradas no zip, com senha\n",
"archiv --include --cipher a.txt b.txt      combo: entradas no zip, forma longa\n",
"archiv -iz a.txt b.txt                     combo: inclui e zipa\n",
"archiv -uz a.txt b.txt                     combo: une e zipa\n",
"archiv -u a.txt b.txt cipher               combo: une e cifra\n",
"archiv -u a.txt b.txt cipher senha         combo: une e cifra com senha\n",
"archiv -icuz a.txt b.txt                   combo: inclui, cifra, une, zipa\n",
"archiv -icuz a.txt b.txt senha             combo completo com senha\n",
"archiv --include --cipher --union --zip a.txt b.txt combo completo, forma longa\n",
"archiv -s texto.txt senha                  legado: cifra no lugar\n",
"archiv --sypher texto.txt senha            legado: cifra no lugar, forma longa\n",
"archiv -d texto.txt senha                  legado: decifra no lugar\n",
"archiv --desypher texto.txt senha          legado: decifra no lugar, forma longa\n",
"archiv --sypher-seed texto.txt senha       legado: seed convergente + .key\n",
"archiv -s texto.txt                        legado: chave aleatoria no .key\n",
"archiv --cripto nome.zip senha a.txt       legado: zip cifrado nomeado\n",
"archiv --manual                            manual completo\n",
"archiv -m                                  manual completo\n",
"archiv --manual --oneline                  esta lista\n",
"archiv -mo                                 esta lista\n",
"archiv -b [mensagem.txt]                   Botschaft: le seu texto local por blocos\n"
"archiv --botschaft caminho.txt             Botschaft: indice, entrar, voltar (b), sair (q)\n"
"archiv --version                           versao\n",
"archiv -d texto.txt.cipher senha           decifra .cipher (nome.decipher.ext)\n",
"archiv -mo -c                              busca no manual: so linhas com -c\n"
    };
    for (size_t i = 0; i < sizeof linhas / sizeof linhas[0]; i++)
        if (!busca || strstr(linhas[i], busca))
            fputs(linhas[i], stdout);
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
        "       archiv -t|--tora SKIP [SAIDA]\n"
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
"CIPHER E ZIP (-c/--cipher, -z/--zip, -d/--decipher)\n"
        "    archiv -c arquivo [senha]   sem -i: printa na tela o cifrado\n"
        "                                (base64) e a chave primaria, sem\n"
        "                                criar arquivo (terminal embarcado)\n"
        "    archiv -ic arquivo [senha]  insere nos arquivos arquivo.zip\n"
        "                                cifrado e, sem senha, arquivo.key\n"
        "    archiv --cipher arquivo senha   senha (6 caracteres\n"
        "                                alfanumericos, ZipCrypto)\n"
        "    archiv -c arquivo           sem senha: o proprio conteudo e\n"
        "                                a seed, sai arquivo.zip cifrado e\n"
        "                                a chave-senha vai no documento\n"
        "                                arquivo.key; decifre com\n"
        "                                archiv -d arquivo.zip arquivo.key\n"
        "    archiv -z arquivo           cria arquivo.zip sem cifra\n"
        "    archiv --zip arquivo        idem\n"
        "    archiv -cz arquivo [senha]  cifra e zipa; tambem -c -z,\n"
        "                                --cipher --zip e -zc\n"
        "    archiv -d arquivo.zip senha     decifra e extrai na pasta\n"
        "    archiv --decipher arquivo.zip arquivo.key   atual; sem senha,\n"
        "                                extrai zip sem cifra\n"
        "    A saida nunca sobrescreve um .zip ou .key existente. No\n"
        "    terminal, -c sem senha pede a senha mascarada: Enter vazio\n"
        "    usa a seed do conteudo e entrega a chave no .key. Guarde o\n"
        "    .key separado do .zip: quem tiver os dois decifra sem senha.\n"
        "\n"
        "COMBOS (varios documentos num so zip cifrado):\n"
        "    archiv -ic arquivo1 arquivo2... [senha]\n"
        "    archiv --cipher --include arquivo1 arquivo2... [senha]\n"
        "    archiv -u arquivo1 arquivo2... cipher [senha]\n"
        "    archiv -icuz arquivo1 arquivo2... [senha]\n"
        "    archiv --include --cipher --union --zip arquivo1 arquivo2... [senha]\n"
        "    Com -i/--include (sem -u), cada documento entra como entrada\n"
        "    propria do zip; com -u/--union, os conteudos sao unidos num\n"
        "    documento so (nome do primeiro, regra da nova linha do -u)\n"
        "    dentro do zip. -z/--zip pode entrar em qualquer combo\n"
        "    (-iz, -uz, -cz, -icuz...). A saida e primeiro.zip, ou o\n"
        "    primeiro operando se ele ja terminar em .zip (havendo pelo\n"
        "    menos dois documentos depois dele). Os originais nunca sao\n"
        "    alterados e a saida nunca sobrescreve um .zip/.key existente.\n"
        "    A senha (6 alfanumericos) e o ultimo operando, se ele nao for\n"
        "    um arquivo existente, ou o operando depois da palavra cipher;\n"
        "    sem senha, no terminal pede a senha mascarada (Enter vazio =\n"
        "    seed do conteudo + .key) e fora do terminal usa seed + .key.\n"
        "    -z sozinho com varios arquivos e sem senha cria zip comum;\n"
        "    com senha no fim, cria zip cifrado.\n"
        "\n"
"CRIPTOGRAFIA\n"
        "    archiv --cripto nome.zip senha arquivo...   (legado)\n"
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
                "CIPHER NO PROPRIO LUGAR (legado: -s/--sypher e -d/--desypher)\n"
        "    archiv -s arquivo senha      cifra arquivo no proprio lugar\n"
        "    archiv --sypher arquivo senha\n"
        "    archiv -d arquivo senha      decifra arquivo cifrado com cipher\n"
        "    archiv --desypher arquivo senha\n"
        "    A senha precisa ter exatamente 6 caracteres alfanumericos\n"
        "    (letras e numeros); asterisco e qualquer outro caractere nao\n"
        "    alfanumerico sao recusados com erro, sem alterar o arquivo.\n"
        "    Ao decifrar, uma barra de progresso vai ate 100 por cento.\n"
        "    Senha errada nao altera o arquivo. A cada 3 tentativas erradas\n"
        "    (3, 6, 9) ha pausa de 5 minutos; com 10 tentativas erradas, o\n"
        "    desypher desse arquivo fica bloqueado por 24 horas. Tentativas\n"
        "    e bloqueio ficam num arquivo de estado local:\n"
        "    $XDG_STATE_HOME/archiv/sypher-state ou, sem ele,\n"
        "    ~/.local/state/archiv/sypher-state (ARCHIV_SYPHER_STATE muda o\n"
        "    caminho). Acerto apaga o registro desse arquivo.\n"
        "    Aviso honesto: e uma trava local, nao protecao absoluta.\n"
        "    Copiar o arquivo cifrado para outro caminho ou maquina, apagar\n"
        "    o arquivo de estado ou adiantar o relogio do sistema contorna\n"
        "    a pausa e o bloqueio. Guarde a senha: sem ela nao ha recuperacao.\n"
        "    -d num .zip continua sendo o decript acima; --decript idem.\n"
        "\n"
        "    MODO SEED (convergente): archiv --sypher-seed arquivo senha\n"
        "    ou archiv -s arquivo senha --seed. O proprio conteudo do\n"
        "    arquivo e a semente (seed): a chave combina a senha de 6\n"
        "    caracteres com um resumo do conteudo. Risco: e deterministico;\n"
        "    conteudo igual com a mesma senha gera a mesma cifra (vaza\n"
        "    igualdade) e quem tiver a seed pode confirmar um conteudo\n"
        "    adivinhado. Nao use para conteudo previsivel.\n"
        "    A seed nao fica no arquivo cifrado: ela vai num documento de\n"
        "    chave com o mesmo nome-base e extensao .key (por exemplo,\n"
        "    segredo.txt -> segredo.key; archiv_DDMMYYYY.archiv.zip ->\n"
        "    archiv_DDMMYYYY.archiv.key), com a seed e informacoes da\n"
        "    chave (a senha nao vai nele). Sem o .key, o desypher seed\n"
        "    nao decifra; --key=outro.key indica outro caminho. Guarde o\n"
        "    .key separado do zip/arquivo cifrado: juntos, facilitam o\n"
        "    ataque. O .key nao e sobrescrito se ja existir.\n"
        "    No modo seed, o programa oferece renomear a saida para\n"
        "    archiv_DDMMYYYY.archiv.zip (data de hoje; --renomear aceita\n"
        "    sem perguntar, --sem-renomear recusa). Aviso: esse nome\n"
        "    revela a data e pode dar pista sobre o conteudo a um atacante.\n"
        "\n"
                "    DECIPHER COM DOCUMENTO DE CHAVE:\n"
        "    archiv -d arquivo.zip arquivo.key\n"
        "    archiv --desypher arquivo.zip arquivo.key\n"
        "    O .key vai no lugar da senha (posicao da senha); erros dizem\n"
        "    a posicao esperada. Todo sypher entrega um .key com o mesmo\n"
        "    nome-base, contendo a chave completa: quem tiver o .key e o\n"
        "    arquivo cifrado decifra sem senha, entao guarde o .key\n"
        "    separado do zip/arquivo cifrado, nunca os dois juntos.\n"
        "    SEM SENHA: archiv -s arquivo (sem a senha de 6 caracteres)\n"
        "    gera uma chave aleatoria e a entrega no documento .key;\n"
        "    decifre com archiv -d arquivo arquivo.key.\n"
        "    EMAIL DA CHAVE: ao gerar a chave, no Windows o programa\n"
        "    oferece abrir o cliente de email padrao para voce enviar a\n"
        "    chave para voce mesmo, tentando anexar o .key via MAPI\n"
        "    (melhor esforco). mailto nao anexa arquivos: no fallback,\n"
        "    assunto e corpo vem preenchidos e voce anexa o .key na mao.\n"
        "    --email forca a oferta em qualquer sistema; --sem-email recusa.\n"
        "    Envie so para voce mesmo, nunca a terceiros, e guarde o\n"
        "    .key separado do arquivo cifrado.\n"
        "\n"
                "    Durante a pausa de 5 minutos, tentar decifrar mostra no\n"
        "    terminal uma ampulheta/relogio verde animado contando o\n"
        "    tempo restante (MM:SS) ate zerar; entao a tentativa segue\n"
        "    (Ctrl+C cancela a espera). O bloqueio de 24 horas nao anima:\n"
        "    apenas mostra o tempo restante e sai.\n"
        "\n"
                "    SENHA MASCARADA: sem senha no terminal, o cipher/decipher\n"
        "    pede a senha num campo abaixo do rotulo, mostrando um\n"
        "    asterisco por caractere digitado (eco desligado; Backspace\n"
        "    archiv -d arquivo --senha-mascarada. No cipher, Enter vazio\n"
        "    gera a chave no .key. Funciona em POSIX e no Windows.\n"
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
"       -iP    As duas letras juntas: insere o poema, sem printar,\n"
"              arquivos, insere-o no inicio de cada um. Sem arquivos,\n"
"              apenas imprime o poema. Equivale a --insert --Poem.\n"
"\n"
"       -t SKIP [--all] [SAIDA], --tora SKIP [--all] [SAIDA]\n"
        "              Imprime so as letras puladas da Tora embutida, lado a lado\n"
        "              (30 letras por linha, justificado, na ordem do salto)\n"
        "              (Genesis a Deuteronomio, texto consonantal, sem\n"
        "              vogais nem espacos), destacando no terminal, em\n"
        "              cores ANSI; com --all, imprime todas as letras,\n"
        "              destacando uma a cada SKIP \(a primeira\n"
        "              incluida). SKIP e numerico, diferente de zero;\n"
        "              negativo comeca na ultima letra e volta. Com --all, as linhas tem\n"
        "              |SKIP| letras quando isso cabe no terminal, de\n"
        "              modo que as destacadas formam uma coluna. SAIDA\n"
        "              e opcional: grava em arquivo, sem imprimir o texto no terminal, sem\n"
        "              cores, nesse arquivo. Sem terminal (redirecionado),\n"
        "              a saida padrao tambem sai sem cores. barra unica estatica de 0 a 100%% no lugar, sem Enter repetido, e depois todos os caracteres de uma vez.\n"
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
        "              Insere o poema no inicio de nota.txt, sem printar\n"
        "\n"
        "       archiv -t 50\n"
        "              Destaca no terminal uma a cada 50 letras da Tora.\n"
        "       archiv --tora -50 tora.txt\n"
        "              O mesmo, contando do fim, e grava copia simples\n"
        "              (sem cores) em tora.txt.\n"
        "       archiv -it 50 texto.txt\n"
        "              Insere (acrescenta, como >>) as letras do salto\n"
        "              no fim de texto.txt, sem apagar o que ja existe.\n"
        "              O mesmo: -i -t 50 texto.txt, --insert --tora 50 texto.txt.\n"
"              \n"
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
#if defined(_WIN32)
    op->referencia[0].tv_sec = st.st_atime; op->referencia[0].tv_nsec = 0;
    op->referencia[1].tv_sec = st.st_mtime; op->referencia[1].tv_nsec = 0;
#elif defined(__APPLE__)
    op->referencia[0] = st.st_atimespec;
    op->referencia[1] = st.st_mtimespec;
#else
    op->referencia[0] = st.st_atim;
    op->referencia[1] = st.st_mtim;
#endif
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
                                  char **arquivos, int *posicoes, int quantidade, const unsigned char *conteudo_unido, size_t tamanho_unido) {
    int quantidade_efetiva = conteudo_unido ? 1 : quantidade;
    if (!termina_zip(zip)) {
        fprintf(stderr, "%s: falta a extensao .zip no nome da posicao %d: %s (esperado algo como nome.zip)\n", programa, pos_zip, zip);
        return 2;
    }
    if (senha && !*senha) {
        fprintf(stderr, "%s: falta a senha: a da posicao %d esta vazia\n", programa, pos_senha);
        return 2;
    }
    struct entrada_zip *entradas = calloc((size_t)quantidade, sizeof *entradas);
    if (!entradas) { fprintf(stderr, "%s: sem memoria\n", programa); return 1; }
    int resultado = 1;
    for (int i = 0; i < quantidade_efetiva; i++) {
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
        
            if (conteudo_unido) {
                entradas[i].tamanho = tamanho_unido;
                entradas[i].dados = malloc(tamanho_unido ? tamanho_unido : 1);
                if (entradas[i].dados && tamanho_unido)
                    memcpy(entradas[i].dados, conteudo_unido, tamanho_unido);
            } else {
                entradas[i].dados = le_arquivo(arquivos[i], &entradas[i].tamanho);
            }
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
        for (int i = 0; ok && i < quantidade_efetiva; i++) {
            struct entrada_zip *e = &entradas[i];
            size_t nome_tam = strlen(e->nome);
            e->deslocamento = deslocamento;
            ok = escreve32(f, 0x04034b50u) && escreve16(f, 20) && escreve16(f, senha ? 0x0801 : 0x0800) &&
                 escreve16(f, 0) && escreve16(f, e->hora) && escreve16(f, e->data) &&
                 escreve32(f, e->crc) && escreve32(f, (uint32_t)e->tamanho + (senha ? 12 : 0)) &&
                 escreve32(f, (uint32_t)e->tamanho) && escreve16(f, (unsigned)nome_tam) && escreve16(f, 0) &&
                 fwrite(e->nome, 1, nome_tam, f) == nome_tam;
            if (senha) {
                struct zipcrypto z; zipcrypto_inicia(&z, senha);
                unsigned char cab[12]; cabecalho_aleatorio(cab, e->crc);
                for (int k = 0; ok && k < 12; k++) ok = fputc(zipcrypto_cifra(&z, cab[k]), f) != EOF;
                for (size_t k = 0; ok && k < e->tamanho; k++) ok = fputc(zipcrypto_cifra(&z, e->dados[k]), f) != EOF;
            } else if (ok && e->tamanho) {
                ok = fwrite(e->dados, 1, e->tamanho, f) == e->tamanho;
            }
            deslocamento += (uint32_t)(30 + nome_tam + (senha ? 12 : 0) + e->tamanho);
        }
        uint32_t inicio_central = deslocamento;
        for (int i = 0; ok && i < quantidade_efetiva; i++) {
            struct entrada_zip *e = &entradas[i];
            size_t nome_tam = strlen(e->nome);
            ok = escreve32(f, 0x02014b50u) && escreve16(f, 0x031e) && escreve16(f, 20) &&
                 escreve16(f, senha ? 0x0801 : 0x0800) && escreve16(f, 0) && escreve16(f, e->hora) && escreve16(f, e->data) &&
                 escreve32(f, e->crc) && escreve32(f, (uint32_t)e->tamanho + (senha ? 12 : 0)) &&
                 escreve32(f, (uint32_t)e->tamanho) && escreve16(f, (unsigned)nome_tam) &&
                 escreve16(f, 0) && escreve16(f, 0) && escreve16(f, 0) && escreve16(f, 0) &&
                 escreve32(f, 0100644u << 16) && escreve32(f, e->deslocamento) &&
                 fwrite(e->nome, 1, nome_tam, f) == nome_tam;
            deslocamento += (uint32_t)(46 + nome_tam);
        }
        ok = ok && escreve32(f, 0x06054b50u) && escreve16(f, 0) && escreve16(f, 0) &&
             escreve16(f, (unsigned)quantidade_efetiva) && escreve16(f, (unsigned)quantidade_efetiva) &&
             escreve32(f, deslocamento - inicio_central) && escreve32(f, inicio_central) && escreve16(f, 0);
        if (fclose(f) != 0) ok = 0;
        if (!ok) {
            fprintf(stderr, "%s: erro ao escrever o zip da posicao %d: %s\n", programa, pos_zip, zip);
            remove(zip);
            goto fim;
        }
    }
    if (senha) {
        if (!strstr(zip, ".tmp-archiv.zip")) printf("Criado %s com %d arquivo(s), cifrado com ZipCrypto.\n", zip, quantidade_efetiva);
        printf("Aviso: se perder a senha, o arquivo se perdera, nao ha recuperacao.\n");
    } else {
        if (!strstr(zip, ".tmp-archiv.zip")) printf("Criado %s com %d arquivo(s), sem cifra.\n", zip, quantidade_efetiva);
    }
    resultado = 0;
fim:
    for (int i = 0; i < quantidade_efetiva; i++) { free(entradas[i].nome); free(entradas[i].dados); }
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
                if (!senha || !*senha) {
                    fprintf(stderr, "%s: %s esta cifrado; falta a senha ou o documento .key na posicao %d\n", programa, zip, pos_senha);
                    goto fim;
                }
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
/* sypher/desypher: cifra um arquivo no proprio lugar. */
#define SYPHER_MAGIC "ARCHIV-SYPHER-1\n"
#define SYPHER_MAGIC_TAM 16
#define SYPHER_CABECALHO_TAM 28

static bool senha_sypher_valida(const char *senha, const char *flag, int posicao) {
    size_t tam = strlen(senha);
    for (size_t i = 0; i < tam; i++) {
        unsigned char c = (unsigned char)senha[i];
        if (!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9'))) {
            fprintf(stderr, "erro: senha invalida para %s na posicao %d: e preciso uma senha de "
                "exatamente 6 caracteres alfanumericos (letras e numeros); "
                "caracteres nao alfanumericos, como o asterisco '*', nao sao permitidos\n", flag, posicao);
            return false;
        }
    }
    if (tam != 6) {
        fprintf(stderr, "erro: senha invalida para %s na posicao %d: e preciso uma senha de "
            "exatamente 6 caracteres alfanumericos (letras e numeros); "
            "a senha informada tem %zu caractere(s)\n", flag, posicao, tam);
        return false;
    }
    return true;
}
static bool tem_magic_sypher(const unsigned char *d, size_t tam);
static int ler_arquivo_inteiro(const char *caminho, unsigned char **dados,
                               size_t *tam, mode_t *permissoes) {
    struct stat st;
    if (stat(caminho, &st) != 0) {
        fprintf(stderr, "erro: nao foi possivel acessar %s: %s\n", caminho, strerror(errno));
        return 1;
    }
    if (!S_ISREG(st.st_mode)) {
        fprintf(stderr, "erro: %s nao e um arquivo regular\n", caminho); return 1;
    }
    *permissoes = st.st_mode & 07777; *tam = (size_t)st.st_size;
    *dados = malloc(*tam ? *tam : 1);
    if (!*dados) { fprintf(stderr, "erro: sem memoria\n"); return 1; }
    FILE *f = fopen(caminho, "rb");
    if (!f) {
        fprintf(stderr, "erro: nao foi possivel abrir %s: %s\n", caminho, strerror(errno));
        free(*dados); *dados = NULL; return 1;
    }
    size_t lidos = *tam ? fread(*dados, 1, *tam, f) : 0;
    bool ok = lidos == *tam && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    if (!ok) {
        fprintf(stderr, "erro: nao foi possivel ler %s por inteiro\n", caminho);
        free(*dados); *dados = NULL; return 1;
    }
    return 0;
}
static int gravar_arquivo_atomico(const char *caminho, const unsigned char *dados,
                                  size_t tam, mode_t permissoes) {
    size_t cap = strlen(caminho) + 32;
    char *tmp = malloc(cap);
    if (!tmp) { fprintf(stderr, "erro: sem memoria\n"); return 1; }
    snprintf(tmp, cap, "%s.archiv-tmp-XXXXXX", caminho);
    int fd = mkstemp(tmp);
    if (fd < 0) {
        fprintf(stderr, "erro: nao foi possivel criar temporario para %s: %s\n", caminho, strerror(errno));
        free(tmp); return 1;
    }
    bool ok = fchmod(fd, permissoes) == 0;
    size_t gravados = 0;
    while (ok && gravados < tam) {
        ssize_t n = write(fd, dados + gravados, tam - gravados);
        if (n <= 0) ok = false; else gravados += (size_t)n;
    }
    if (ok && fsync(fd) != 0) ok = false;
    if (close(fd) != 0) ok = false;
    if (ok && rename(tmp, caminho) != 0) ok = false;
    if (!ok) {
        fprintf(stderr, "erro: nao foi possivel gravar %s: %s\n", caminho, strerror(errno));
        unlink(tmp); free(tmp); return 1;
    }
    free(tmp); return 0;
}
static void guardar_u32(unsigned char *p, uint32_t v) {
    for (int i = 0; i < 4; i++) p[i] = (unsigned char)(v >> (8 * i));
}
static uint32_t ler_u32(const unsigned char *p) {
    uint32_t v = 0; for (int i = 3; i >= 0; i--) v = (v << 8) | p[i]; return v;
}
static void guardar_u64(unsigned char *p, uint64_t v) {
    for (int i = 0; i < 8; i++) p[i] = (unsigned char)(v >> (8 * i));
}
static uint64_t ler_u64(const unsigned char *p) {
    uint64_t v = 0; for (int i = 7; i >= 0; i--) v = (v << 8) | p[i]; return v;
}
static void mostrar_progresso(int porcento) {
    char barra[21]; int cheios = porcento / 5;
    for (int i = 0; i < 20; i++) barra[i] = i < cheios ? '#' : '-';
    barra[20] = '\0';
    printf("\rdecipher: [%s] %d%%", barra, porcento);
    if (porcento >= 100) printf("\n");
    fflush(stdout);
}
/* Estado local das tentativas erradas do desypher. E apenas uma trava
   local: copiar o arquivo (outro caminho/maquina), apagar este estado
   ou adiantar o relogio do sistema contorna o bloqueio. */
static char *juntar_caminho(const char *a, const char *b) {
    size_t cap = strlen(a) + strlen(b) + 2;
    char *p = malloc(cap);
    if (p) snprintf(p, cap, "%s/%s", a, b);
    return p;
}
static char *caminho_estado(void) {
    const char *env = getenv("ARCHIV_SYPHER_STATE");
    if (env && *env) return strdup(env);
    const char *xdg = getenv("XDG_STATE_HOME");
    const char *home = getenv("HOME");
    char *dir = NULL;
    if (xdg && *xdg) dir = juntar_caminho(xdg, "archiv");
    else if (home && *home) {
        char *base = juntar_caminho(home, ".local/state");
        if (base) { dir = juntar_caminho(base, "archiv"); free(base); }
    } else dir = strdup(".archiv-state");
    if (!dir) return NULL;
    char *arquivo = juntar_caminho(dir, "sypher-state");
    if (arquivo) cria_pastas(arquivo);
    free(dir);
    return arquivo;
}
static char *chave_arquivo(const char *arquivo) {
    char *abs = realpath(arquivo, NULL);
    const char *origem = abs ? abs : arquivo;
    size_t tam = strlen(origem);
    char *hex = malloc(tam * 2 + 1);
    if (hex) {
        static const char digitos[] = "0123456789abcdef";
        for (size_t i = 0; i < tam; i++) {
            unsigned char c = (unsigned char)origem[i];
            hex[2*i] = digitos[c >> 4]; hex[2*i+1] = digitos[c & 15];
        }
        hex[tam * 2] = '\0';
    }
    free(abs);
    return hex;
}
static void estado_ler(const char *arquivo, int *tentativas, long long *bloqueado_ate) {
    *tentativas = 0; *bloqueado_ate = 0;
    char *estado = caminho_estado(); char *chave = chave_arquivo(arquivo);
    if (!estado || !chave) { free(estado); free(chave); return; }
    FILE *f = fopen(estado, "r");
    if (f) {
        char *linha = NULL; size_t cap = 0;
        while (getline(&linha, &cap, f) >= 0) {
            int t; long long ate; char hexbuf[8192]; char *hex = NULL;
            if (sscanf(linha, "%d %lld %8191s", &t, &ate, hexbuf) == 3 && (hex = strdup(hexbuf))) {
                if (strcmp(hex, chave) == 0) { *tentativas = t; *bloqueado_ate = ate; }
                free(hex);
            }
        }
        free(linha); fclose(f);
    }
    free(estado); free(chave);
}
static void estado_gravar(const char *arquivo, int tentativas, long long bloqueado_ate) {
    char *estado = caminho_estado(); char *chave = chave_arquivo(arquivo);
    if (!estado || !chave) { free(estado); free(chave); return; }
    cria_pastas(estado);
    char **outras = NULL; size_t n = 0, cap = 0;
    FILE *f = fopen(estado, "r");
    if (f) {
        char *linha = NULL; size_t lcap = 0;
        while (getline(&linha, &lcap, f) >= 0) {
            int t; long long ate; char hexbuf[8192]; char *hex = NULL;
            bool mesma = sscanf(linha, "%d %lld %8191s", &t, &ate, hexbuf) == 3 && (hex = strdup(hexbuf)) &&
                         hex && strcmp(hex, chave) == 0;
            free(hex);
            if (!mesma) {
                if (n == cap) { cap = cap ? cap * 2 : 8; outras = realloc(outras, cap * sizeof *outras); }
                if (outras) outras[n++] = strdup(linha);
            }
        }
        free(linha); fclose(f);
    }
    f = fopen(estado, "w");
    if (f) {
        chmod(estado, 0600);
        for (size_t i = 0; i < n; i++) fputs(outras[i], f);
        if (tentativas > 0) fprintf(f, "%d %lld %s\n", tentativas, bloqueado_ate, chave);
        fclose(f);
    } else {
        fprintf(stderr, "aviso: nao foi possivel gravar o estado em %s: %s\n", estado, strerror(errno));
    }
    for (size_t i = 0; i < n; i++) free(outras[i]);
    free(outras); free(estado); free(chave);
}

/* Animacao verde de ampulheta/relogio durante a pausa de 5 minutos:
   conta o tempo restante no terminal e, ao zerar, a tentativa segue. */
static void animar_espera_bloqueio(long long bloqueado_ate) {
    static const char *quadros[] = {
        "\xE2\x8F\xB3", /* ampulheta */
        "\xE2\x8C\x9B", /* ampulheta */
        "\xF0\x9F\x95\x9B", /* relogio 12h */
        "\xF0\x9F\x95\x90", /* relogio 1h */
        "\xF0\x9F\x95\x91", /* relogio 2h */
        "\xF0\x9F\x95\x92", /* relogio 3h */
        "\xF0\x9F\x95\x93", /* relogio 4h */
        "\xF0\x9F\x95\x94", /* relogio 5h */
    };
    size_t quadro = 0;
    for (;;) {
        long long resta = bloqueado_ate - (long long)time(NULL);
        if (resta <= 0) break;
        printf("\r\033[1;32m%s aguardando o fim da pausa: %02lld:%02lld restantes\033[0m   ",
               quadros[quadro % (sizeof quadros / sizeof *quadros)],
               resta / 60, resta % 60);
        fflush(stdout);
        quadro++;
        struct timespec pausa = {0, 250000000};
        nanosleep(&pausa, NULL);
    }
    printf("\r\033[1;32m\xE2\x8F\xB3 pausa encerrada: 00:00 restantes\033[0m          \n");
    fflush(stdout);
}

static int verificar_bloqueio(const char *arquivo) {
    int tentativas; long long ate;
    estado_ler(arquivo, &tentativas, &ate);
    long long agora = (long long)time(NULL);
    if (ate > agora) {
        long long resta = ate - agora;
        /* Pausa curta (5 min): anima a contagem e depois segue.
           Bloqueio de 24 h: so mostra o restante e sai. */
        if (resta <= 5 * 60 &&
            (isatty(STDOUT_FILENO) || getenv("ARCHIV_ESPERA_ANIMADA"))) {
            fprintf(stderr, "decipher de %s em pausa apos %d tentativa(s) errada(s); "
                "aguardando %lld min %lld s (Ctrl+C cancela)\n",
                arquivo, tentativas, resta / 60, resta % 60);
            animar_espera_bloqueio(ate);
            return 0;
        }
        fprintf(stderr, "erro: decipher de %s bloqueado apos %d tentativa(s) errada(s); "
            "tente novamente em %lld min %lld s\n", arquivo, tentativas, resta / 60, resta % 60);
        return 1;
    }
    return 0;
}
static void registrar_tentativa_errada(const char *arquivo) {
    int tentativas; long long ate;
    estado_ler(arquivo, &tentativas, &ate);
    tentativas++;
    long long agora = (long long)time(NULL);
    if (tentativas >= 10) {
        ate = agora + 24 * 60 * 60;
        fprintf(stderr, "erro: senha incorreta (tentativa errada %d); %s bloqueado por 24 horas\n",
                tentativas, arquivo);
    } else if (tentativas % 3 == 0) {
        ate = agora + 5 * 60;
        fprintf(stderr, "erro: senha incorreta (tentativa errada %d); pausa de 5 minutos "
            "antes da proxima tentativa em %s\n", tentativas, arquivo);
    } else {
        ate = 0;
        fprintf(stderr, "erro: senha incorreta (tentativa errada %d); a cada 3 erros ha "
            "pausa de 5 minutos e, com 10 erros, bloqueio de 24 horas\n", tentativas);
    }
    estado_gravar(arquivo, tentativas, ate);
}
#define SYPHER_MAGIC_SEED "ARCHIV-SYPHER-2\n"
static int versao_sypher(const unsigned char *d, size_t tam) {
    if (tam < SYPHER_MAGIC_TAM) return 0;
    if (memcmp(d, SYPHER_MAGIC, SYPHER_MAGIC_TAM) == 0) return 1;
    if (memcmp(d, SYPHER_MAGIC_SEED, SYPHER_MAGIC_TAM) == 0) return 2;
    return 0;
}
static bool tem_magic_sypher(const unsigned char *d, size_t tam) { return versao_sypher(d, tam) != 0; }
static uint64_t seed_de_conteudo(const unsigned char *d, size_t tam) {
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < tam; i++) { h ^= d[i]; h *= 1099511628211ULL; }
    h ^= (uint64_t)tam; h *= 1099511628211ULL;
    return h;
}
static char *nome_com_extensao_key(const char *arquivo) {
    const char *barra = strrchr(arquivo, '/');
    const char *ponto = strrchr(arquivo, '.');
    size_t base = strlen(arquivo);
    if (ponto && ponto != arquivo && (!barra || ponto > barra + 1))
        base = (size_t)(ponto - arquivo);
    char *nome = malloc(base + 5);
    if (nome) { memcpy(nome, arquivo, base); memcpy(nome + base, ".key", 5); }
    return nome;
}
static int escrever_documento_chave(const char *chave, const char *arquivo_final,
                                    int tem_seed, uint64_t seed,
                                    const char *chave_cifra) {
    int fd = open(chave, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return -1;
    FILE *f = fdopen(fd, "w");
    if (!f) { close(fd); unlink(chave); return -1; }
    time_t agora = time(NULL); struct tm tmv; localtime_r(&agora, &tmv);
    fprintf(f, "ARCHIV CIPHER KEY\n");
    fprintf(f, "versao: %d%s\n", tem_seed ? 2 : 1, tem_seed ? " (seed/convergente)" : "");
    fprintf(f, "arquivo: %s\n", arquivo_final);
    fprintf(f, "data: %02d/%02d/%04d\n", tmv.tm_mday, tmv.tm_mon + 1, tmv.tm_year + 1900);
    if (tem_seed) fprintf(f, "seed: %016llx\n", (unsigned long long)seed);
    else fprintf(f, "seed: nenhuma (modo sem seed)\n");
    fprintf(f, "key: ");
    for (const unsigned char *q = (const unsigned char *)chave_cifra; *q; q++)
        fprintf(f, "%02x", *q);
    fprintf(f, "\n");
    fprintf(f, "uso: archiv -d/--decipher %s %s (este .key no lugar da senha)\n",
            arquivo_final, chave);
    fprintf(f, "aviso: quem tiver este documento .key e o arquivo cifrado "
               "decifra sem a senha; guarde o .key separado do zip/arquivo "
               "cifrado, nunca os dois juntos.\n");
    bool ok = fclose(f) == 0;
    if (!ok) unlink(chave);
    return ok ? 0 : -1;
}
static int ler_seed_documento_chave(const char *chave, uint64_t *seed) {
    FILE *f = fopen(chave, "r");
    if (!f) return -1;
    char *linha = NULL; size_t cap = 0; int achou = -1;
    while (getline(&linha, &cap, f) >= 0) {
        unsigned long long valor; char extra;
        if (sscanf(linha, "seed: %llx %c", &valor, &extra) == 1) {
            *seed = (uint64_t)valor; achou = 0; break;
        }
    }
    free(linha); fclose(f);
    return achou;
}
static int ler_chave_documento(const char *chave, char *saida, size_t cap) {
    FILE *f = fopen(chave, "r");
    if (!f) return -1;
    char *linha = NULL; size_t lcap = 0; int achou = -1;
    while (getline(&linha, &lcap, f) >= 0) {
        char hexbuf[8192]; char *hex = NULL;
        if (sscanf(linha, "key: %8191s", hexbuf) == 1 && (hex = strdup(hexbuf))) {
            size_t n = strlen(hex);
            if (n >= 2 && n % 2 == 0 && n / 2 < cap) {
                achou = 0;
                for (size_t i = 0; i < n / 2; i++) {
                    unsigned int byte;
                    if (sscanf(hex + 2 * i, "%2x", &byte) != 1) { achou = -1; break; }
                    saida[i] = (char)byte;
                }
                if (achou == 0) saida[n / 2] = '\0';
            }
            free(hex);
            if (achou == 0) break;
        }
    }
    free(linha); fclose(f);
    return achou;
}
static int termina_com_key(const char *nome) {
    size_t n = strlen(nome);
    return n > 4 && igual_ci(nome + n - 4, ".key");
}
/* renomear: 1 = renomear sem perguntar, 0 = oferecer no terminal,
   -1 = nao renomear. Devolve o destino ou NULL (manter o nome). */
static char *decidir_renomear_seed(const char *arquivo, int renomear) {
    if (renomear < 0) return NULL;
    time_t agora = time(NULL); struct tm tmv; localtime_r(&agora, &tmv);
    char nome[64];
    snprintf(nome, sizeof nome, "archiv_%02d%02d%04d.archiv.zip",
             tmv.tm_mday, tmv.tm_mon + 1, tmv.tm_year + 1900);
    const char *barra = strrchr(arquivo, '/');
    char *destino;
    if (barra) {
        size_t dir = (size_t)(barra - arquivo) + 1;
        destino = malloc(dir + strlen(nome) + 1);
        if (destino) { memcpy(destino, arquivo, dir); strcpy(destino + dir, nome); }
    } else destino = strdup(nome);
    if (!destino) return NULL;
    if (strcmp(destino, arquivo) == 0) { free(destino); return NULL; }
    if (access(destino, F_OK) == 0) {
        fprintf(stderr, "aviso: %s ja existe; a saida nao sera renomeada\n", destino);
        free(destino); return NULL;
    }
    if (renomear == 0) {
        if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) { free(destino); return NULL; }
        printf("Renomear a saida para %s? Aviso: o nome revela a data "
               "(DDMMYYYY) e pode dar pista sobre o conteudo a um atacante. [s/N] ", destino);
        fflush(stdout);
        char *resposta = NULL; size_t cap = 0;
        ssize_t lidos = getline(&resposta, &cap, stdin);
        bool aceita = false;
        if (lidos > 0) {
            char *r = resposta;
            while (*r == ' ' || *r == '\t') r++;
            char c = (char)tolower((unsigned char)*r);
            aceita = c == 's' || c == 'y';
        }
        free(resposta);
        if (!aceita) { free(destino); return NULL; }
    }
    fprintf(stderr, "aviso: o nome %s revela a data e pode dar pista sobre "
                    "o conteudo a um atacante\n", destino);
    return destino;
}
#if defined(_WIN32)
#include <Windows.h>
typedef struct { ULONG ulReserved; ULONG flFlags; ULONG nPosition;
                 LPSTR lpszPathName; LPSTR lpszFileName; LPVOID lpFileType; } ArchivMapiFile;
typedef struct { ULONG ulReserved; LPSTR lpszSubject; LPSTR lpszNoteText;
                 LPSTR lpszMessageType; LPSTR lpszDateReceived;
                 LPSTR lpszConversationID; ULONG flFlags; LPVOID lpOriginator;
                 ULONG nRecipCount; LPVOID lpRecips; ULONG nFileCount;
                 ArchivMapiFile *lpFiles; } ArchivMapiMessage;
typedef ULONG (WINAPI *ArchivMapiSendMail)(ULONG_PTR, ULONG_PTR,
                                           ArchivMapiMessage *, ULONG, ULONG);
static int tentar_mapi_com_anexo(const char *chave, const char *assunto,
                                 const char *corpo) {
    HMODULE dll = LoadLibraryA("mapi32.dll");
    if (!dll) return 0;
    ArchivMapiSendMail enviar = (ArchivMapiSendMail)(void *)
        GetProcAddress(dll, "MAPISendMail");
    if (!enviar) { FreeLibrary(dll); return 0; }
    char caminho[MAX_PATH];
    if (!_fullpath(caminho, chave, sizeof caminho))
        snprintf(caminho, sizeof caminho, "%s", chave);
    ArchivMapiFile anexo = {0, 0, (ULONG)-1, caminho, (LPSTR)chave, NULL};
    ArchivMapiMessage msg = {0};
    msg.lpszSubject = (LPSTR)assunto;
    msg.lpszNoteText = (LPSTR)corpo;
    msg.nFileCount = 1;
    msg.lpFiles = &anexo;
    /* MAPI_DIALOG (8) | MAPI_LOGON_UI (1): abre o cliente padrao. */
    ULONG rc = enviar(0, 0, &msg, 8 | 1, 0);
    FreeLibrary(dll);
    return rc == 0;
}
#endif
static void gerar_chave_aleatoria(char *saida, size_t cap) {
    unsigned char bytes[16];
    FILE *f = fopen("/dev/urandom", "rb");
    size_t lidos = f ? fread(bytes, 1, sizeof bytes, f) : 0;
    if (f) fclose(f);
    if (lidos != sizeof bytes) {
        srand((unsigned)(time(NULL) ^ (getpid() << 16)));
        for (size_t i = 0; i < sizeof bytes; i++) bytes[i] = (unsigned char)rand();
    }
    size_t pos = 0;
    for (size_t i = 0; i < sizeof bytes && pos + 2 < cap; i++)
        pos += (size_t)snprintf(saida + pos, cap - pos, "%02x", bytes[i]);
}
static void codificar_url(const char *texto, char *saida, size_t cap) {
    size_t pos = 0;
    for (const unsigned char *p = (const unsigned char *)texto; *p && pos + 4 < cap; p++) {
        if ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') ||
            (*p >= '0' && *p <= '9') || *p == '-' || *p == '_' || *p == '.')
            saida[pos++] = (char)*p;
        else pos += (size_t)snprintf(saida + pos, cap - pos, "%%%02X", *p);
    }
    saida[pos] = '\0';
}
/* Melhor esforco: no Windows, tenta MAPI (cliente padrao com o .key
   anexado); mailto nao anexa arquivos, entao o fallback mailto apenas
   preenche assunto/corpo e pede para anexar o .key manualmente. */
static void oferecer_email_chave(const char *chave, const char *arquivo, int forcado) {
#if defined(_WIN32)
    (void)forcado;
#else
    if (!forcado) return;
#endif
    if (!forcado && (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO))) return;
    if (isatty(STDIN_FILENO) && isatty(STDOUT_FILENO)) {
        printf("Abrir o cliente de email padrao para voce enviar sua chave "
               "(%s) para voce mesmo? Guarde-a separada de %s. [s/N] ", chave, arquivo);
        fflush(stdout);
        char *resposta = NULL; size_t cap = 0;
        ssize_t lidos = getline(&resposta, &cap, stdin);
        int aceita = 0;
        if (lidos > 0) {
            char *r = resposta;
            while (*r == ' ' || *r == '\t') r++;
            char c = (char)tolower((unsigned char)*r);
            aceita = c == 's' || c == 'y';
        }
        free(resposta);
        if (!aceita) return;
    }
    char assunto[512], corpo[1024], assunto_url[1024], corpo_url[2048], url[4096];
    snprintf(assunto, sizeof assunto, "Minha chave Archiv: %s", chave);
    snprintf(corpo, sizeof corpo,
        "Envie este email para voce mesmo para guardar sua chave Archiv.\n"
        "Anexe o documento %s antes de enviar (mailto nao anexa arquivos; "
        "no Windows, o MAPI tenta anexar automaticamente).\n"
        "Guarde a chave separada do arquivo cifrado %s e nao a envie a terceiros.\n",
        chave, arquivo);
    codificar_url(assunto, assunto_url, sizeof assunto_url);
    codificar_url(corpo, corpo_url, sizeof corpo_url);
    snprintf(url, sizeof url, "mailto:?subject=%s&body=%s", assunto_url, corpo_url);
    if (getenv("ARCHIV_EMAIL_DRY_RUN")) {
        printf("email (mailto, sem anexo automatico): %s\n", url);
        printf("anexe manualmente: %s\n", chave);
        return;
    }
#if defined(_WIN32)
    if (tentar_mapi_com_anexo(chave, assunto, corpo)) return;
    fprintf(stderr, "aviso: MAPI indisponivel; abrindo mailto sem anexo, "
                    "anexe %s manualmente\n", chave);
    ShellExecuteA(NULL, "open", url, NULL, NULL, SW_SHOWNORMAL);
#elif defined(__APPLE__)
    char comando[8192];
    snprintf(comando, sizeof comando, "open '%s'", url);
    if (system(comando) != 0) printf("abra manualmente: %s\nanexe: %s\n", url, chave);
#else
    char comando[8192];
    snprintf(comando, sizeof comando, "xdg-open '%s' >/dev/null 2>&1", url);
    if (system(comando) != 0) printf("abra manualmente: %s\nanexe: %s\n", url, chave);
#endif
}
static int modo_sypher(const char *arquivo, const char *senha, int desypher,
                       int seed, int renomear, const char *chave_caminho,
                       int pos_chave, int email) {
    unsigned char *dados = NULL; size_t tam = 0; mode_t permissoes = 0644;
    int rc = ler_arquivo_inteiro(arquivo, &dados, &tam, &permissoes);
    if (rc != 0) return rc;
    int versao = versao_sypher(dados, tam);
    if (!desypher && versao) {
        fprintf(stderr, "erro: %s ja esta cifrado com cipher; use -d/--decipher\n", arquivo);
        free(dados); return 1;
    }
    if (desypher && !versao) {
        if (!senha) fprintf(stderr, "erro: %s nao esta cifrado com cipher; documento de chave na posicao %d (%s) nao pode decifra-lo\n", arquivo, pos_chave, chave_caminho ? chave_caminho : "(.key)");
        else fprintf(stderr, "erro: %s nao esta cifrado com cipher\n", arquivo);
        free(dados); return 1;
    }
    if (!desypher) {
        char *destino = seed ? decidir_renomear_seed(arquivo, renomear) : NULL;
        const char *final = destino ? destino : arquivo;
        char *chave = nome_com_extensao_key(final);
        if (chave && access(chave, F_OK) == 0) {
            fprintf(stderr, "erro: o documento de chave %s ja existe; nao vou "
                            "sobrescreve-lo nem cifrar %s\n", chave, arquivo);
            free(chave); free(destino); free(dados); return 1;
        }
        uint64_t semente = seed ? seed_de_conteudo(dados, tam) : 0;
        char gerada[64] = "";
        int sem_senha = !senha || !*senha;
        if (sem_senha) gerar_chave_aleatoria(gerada, sizeof gerada);
        const char *base_chave = sem_senha ? gerada : senha;
        char chave_cifra[128];
        if (seed) snprintf(chave_cifra, sizeof chave_cifra, "%s:%016llx",
                           base_chave, (unsigned long long)semente);
        else snprintf(chave_cifra, sizeof chave_cifra, "%s", base_chave);
        unsigned char *saida = malloc(tam + SYPHER_CABECALHO_TAM);
        if (!saida) { fprintf(stderr, "erro: sem memoria\n"); free(chave); free(destino); free(dados); return 1; }
        memcpy(saida, seed ? SYPHER_MAGIC_SEED : SYPHER_MAGIC, SYPHER_MAGIC_TAM);
        guardar_u32(saida + 16, crc32_dados(dados, tam));
        guardar_u64(saida + 20, (uint64_t)tam);
        struct zipcrypto z; zipcrypto_inicia(&z, chave_cifra);
        for (size_t i = 0; i < tam; i++)
            saida[SYPHER_CABECALHO_TAM + i] = zipcrypto_cifra(&z, dados[i]);
        rc = gravar_arquivo_atomico(arquivo, saida, tam + SYPHER_CABECALHO_TAM, permissoes);
        free(saida); free(dados);
        if (rc != 0) { free(chave); free(destino); return rc; }
        estado_gravar(arquivo, 0, 0);
        if (destino) {
            if (rename(arquivo, destino) != 0) {
                fprintf(stderr, "aviso: nao foi possivel renomear para %s: %s\n", destino, strerror(errno));
                final = arquivo;
                free(chave); chave = nome_com_extensao_key(final);
            }
        }
        printf("%s: cifrado com cipher%s (%zu bytes)\n", final, seed ? " seed" : "", tam);
        if (sem_senha)
            printf("sem senha de 6 caracteres: chave gerada e entregue no documento .key\n");
        if (seed) {
            fprintf(stderr, "aviso: modo seed (convergente): o conteudo e a semente; "
                "conteudo igual com a mesma senha gera a mesma cifra e a seed "
                "permite confirmar um conteudo adivinhado.\n");
        }
        if (!chave || escrever_documento_chave(chave, final, seed, semente, chave_cifra) != 0) {
            fprintf(stderr, "erro: nao foi possivel criar o documento de chave %s; anote a chave num lugar seguro, separado de %s\n", chave ? chave : "(.key)", final);
            free(chave); free(destino); return 1;
        }
        printf("documento de chave: %s\n", chave);
        fprintf(stderr, "aviso: guarde %s separado de %s; quem tiver os dois decifra sem senha. Nao envie nem guarde os dois juntos.\n", chave, final);
        if (sem_senha || email) oferecer_email_chave(chave, final, email);
        free(chave); free(destino);
        return 0;
    }
    if (verificar_bloqueio(arquivo) != 0) { free(dados); return 1; }
    if (tam < SYPHER_CABECALHO_TAM ||
        ler_u64(dados + 20) != (uint64_t)(tam - SYPHER_CABECALHO_TAM)) {
        fprintf(stderr, "erro: %s esta truncado ou corrompido\n", arquivo);
        free(dados); return 1;
    }
    char chave_cifra[128];
    if (!senha) {
        if (!chave_caminho || ler_chave_documento(chave_caminho, chave_cifra, sizeof chave_cifra) != 0) {
            fprintf(stderr, "erro: documento de chave invalido ou ausente na posicao %d: %s "
                "nao contem uma linha 'key:' valida; esperado archiv -d/--decipher arquivo arquivo.key\n",
                pos_chave, chave_caminho ? chave_caminho : "(.key)");
            free(dados); return 1;
        }
    } else if (versao == 2) {
        char *padrao = nome_com_extensao_key(arquivo);
        const char *chave = chave_caminho ? chave_caminho : padrao;
        uint64_t semente = 0;
        if (!chave || ler_seed_documento_chave(chave, &semente) != 0) {
            fprintf(stderr, "erro: falta o documento de chave %s com a seed de %s; "
                "informe --key=arquivo.key se ele estiver em outro lugar\n",
                chave ? chave : "(.key)", arquivo);
            free(padrao); free(dados); return 1;
        }
        snprintf(chave_cifra, sizeof chave_cifra, "%s:%016llx",
                 senha, (unsigned long long)semente);
        free(padrao);
    } else {
        snprintf(chave_cifra, sizeof chave_cifra, "%s", senha);
    }
    size_t tam_saida = tam - SYPHER_CABECALHO_TAM;
    unsigned char *saida = malloc(tam_saida ? tam_saida : 1);
    if (!saida) { fprintf(stderr, "erro: sem memoria\n"); free(dados); return 1; }
    struct zipcrypto z; zipcrypto_inicia(&z, chave_cifra);
    int ultimo = 0; mostrar_progresso(0);
    for (size_t i = 0; i < tam_saida; i++) {
        saida[i] = zipcrypto_decifra(&z, dados[SYPHER_CABECALHO_TAM + i]);
        int porcento = (int)((double)(i + 1) * 100.0 / (double)tam_saida);
        if (porcento != ultimo) { mostrar_progresso(porcento); ultimo = porcento; }
    }
    if (ultimo < 100) mostrar_progresso(100);
    if (crc32_dados(saida, tam_saida) != ler_u32(dados + 16)) {
        registrar_tentativa_errada(arquivo);
        fprintf(stderr, "o arquivo nao foi alterado\n");
        free(saida); free(dados); return 1;
    }
    rc = gravar_arquivo_atomico(arquivo, saida, tam_saida, permissoes);
    free(saida); free(dados);
    if (rc == 0) { estado_gravar(arquivo, 0, 0); printf("%s: decifrado com decipher (%zu bytes)\n", arquivo, tam_saida); }
    return rc;
}

/* Prompt de senha mascarada: campo abaixo do rotulo, cada caractere
   digitado aparece como '*', com eco desligado. POSIX e Windows. */
#if !defined(_WIN32)
#include <termios.h>
#endif
static int ler_senha_mascarada(char *saida, size_t cap, int sypher) {
    printf("Cipher, digite uma senha com seis caracteres alfanumericos%s:\n[      ]\r[",
           sypher ? "; se deixar em branco, uso o proprio arquivo como seed (chave primaria)" : "");
    fflush(stdout);
    size_t n = 0;
#if defined(_WIN32)
    HANDLE entrada = GetStdHandle(STD_INPUT_HANDLE);
    DWORD modo_original = 0;
    int console = GetConsoleMode(entrada, &modo_original);
    if (console) SetConsoleMode(entrada, modo_original &
        ~(ENABLE_ECHO_INPUT | ENABLE_LINE_INPUT));
#else
    struct termios original;
    int terminal = tcgetattr(STDIN_FILENO, &original) == 0;
    if (terminal) {
        struct termios sem_eco = original;
        sem_eco.c_lflag &= ~(ECHO | ICANON);
        sem_eco.c_cc[VMIN] = 1; sem_eco.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &sem_eco);
    }
#endif
    int resultado = 0;
    for (;;) {
#if defined(_WIN32)
        int c = console ? _getch() : fgetc(stdin);
#else
        int c = fgetc(stdin);
#endif
        if (c == EOF || c == 3) { resultado = -1; break; } /* EOF ou Ctrl+C */
        if (c == '\r' || c == '\n') break;
        if (c == 8 || c == 127) { /* Backspace */
            if (n > 0) { n--; printf("\b \b"); fflush(stdout); }
            continue;
        }
        if (c < 32 || c > 126) continue;
        if (n < 6 && n + 1 < cap) {
            saida[n++] = (char)c;
            putchar('*');
            fflush(stdout);
        } else {
            putchar('\a'); /* limite de 6 caracteres */
            fflush(stdout);
        }
    }
#if defined(_WIN32)
    if (console) SetConsoleMode(entrada, modo_original);
#else
    if (terminal) tcsetattr(STDIN_FILENO, TCSANOW, &original);
#endif
    printf("\n");
    fflush(stdout);
    saida[n] = '\0';
    return resultado;
}
static int deve_pedir_senha_mascarada(int forcado) {
    return forcado || getenv("ARCHIV_SENHA_MASCARADA") ||
           (isatty(STDIN_FILENO) && isatty(STDOUT_FILENO));
}

/* Cipher/zip (sintaxe nova):
 *   archiv -c arquivo [senha]        cria arquivo.zip cifrado com a senha
 *   archiv --cipher arquivo [senha]  idem; sem senha, o proprio conteudo
 *                                    e a seed e a chave vai no .key
 *   archiv -z arquivo                cria arquivo.zip sem cifra
 *   archiv --zip arquivo             idem
 *   archiv -cz arquivo [senha]       cifra e zipa (tambem -c -z,
 *                                    --cipher --zip, -zc)
 * Devolve -1 quando nenhum desses modos foi pedido (segue o legado). */
/* Combos de varios documentos num so zip cifrado:
 *   archiv -ic arquivo1 arquivo2... [senha]
 *   archiv --cipher --include arquivo1 arquivo2... [senha]
 *   archiv -u arquivo1 arquivo2... cipher [senha]
 *   archiv -icuz arquivo1 arquivo2... [senha]
 *   archiv --include --cipher --union --zip arquivo1 arquivo2... [senha]
 * Com -i/--include (sem -u) cada documento entra como entrada propria;
 * com -u/--union os conteudos sao unidos (regra da nova linha do -u)
 * num documento so, com o nome do primeiro, dentro do zip. Os originais
 * nunca sao alterados. A saida e "primeiro.zip" (ou o primeiro operando,
 * se ele ja terminar em .zip e houver pelo menos dois documentos).
 * Senha: ultimo operando de 6 alfanumericos que nao seja um arquivo
 * existente, ou o operando depois da palavra cipher; sem senha, no
 * terminal pede a senha mascarada (Enter vazio = seed + .key) e fora
 * do terminal usa a seed do conteudo e entrega a .key. Devolve -1
 * quando a combinacao nao e deste modo (os modos antigos seguem). */

static int senha_formato(const char *s)
{
    int i;
    if (strlen(s) != 6)
        return 0;
    for (i = 0; i < 6; i++)
        if (!isalnum((unsigned char) s[i]))
            return 0;
    return 1;
}

static int anexar_bytes(unsigned char **buf, size_t *tam, size_t *cap,
                        const void *dados, size_t n)
{
    if (*tam + n + 1 > *cap) {
        size_t novo = *cap ? *cap : 4096;
        unsigned char *p;
        while (novo < *tam + n + 1)
            novo *= 2;
        p = realloc(*buf, novo);
        if (!p)
            return -1;
        *buf = p; *cap = novo;
    }
    if (n)
        memcpy(*buf + *tam, dados, n);
    *tam += n;
    (*buf)[*tam] = '\0';
    return 0;
}


/* Base64 para printar o cifrado na tela (terminal embarcado):
 * sem -i, -c nao cria arquivo; mostra cifrado + chave primaria. */
static void printa_base64(const unsigned char *d, size_t tam)
{
    static const char tab[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t i; int col = 0;
    for (i = 0; i < tam; i += 3) {
        unsigned v = (unsigned) d[i] << 16;
        int resto = (int) (tam - i);
        if (resto > 1) v |= (unsigned) d[i + 1] << 8;
        if (resto > 2) v |= d[i + 2];
        putchar(tab[(v >> 18) & 63]);
        putchar(tab[(v >> 12) & 63]);
        putchar(resto > 1 ? tab[(v >> 6) & 63] : '=');
        putchar(resto > 2 ? tab[v & 63] : '=');
        col += 4;
        if (col >= 76) { putchar('\n'); col = 0; }
    }
    if (col) putchar('\n');
}

static int cipher_na_tela(const char *saida, int pos, const char *arquivo,
                          const char *chave_cifra, const char *chave_primaria)
{
    char *tmp = malloc(strlen(saida) + 16);
    char *arquivos[1] = { (char *) arquivo };
    int pos_arquivo[1] = { pos };
    unsigned char *dados; size_t tam = 0; int rc;
    if (!tmp) return 1;
    sprintf(tmp, "%s.tmp-archiv.zip", saida);
    if (access(tmp, F_OK) == 0) {
        fprintf(stderr, "%s: %s ja existe; nao vou sobrescreve-lo\n", programa, tmp);
        free(tmp); return 1;
    }
    rc = cria_zip_criptografado(tmp, pos, chave_cifra, pos, arquivos,
                                pos_arquivo, 1, NULL, 0);
    if (rc != 0) { free(tmp); return rc; }
    dados = le_arquivo(tmp, &tam);
    unlink(tmp); free(tmp);
    if (!dados) return 1;
    printf("chave primaria: %s\n", chave_primaria);
    printf("cifrado (base64, %s):\n", saida);
    printa_base64(dados, tam);
    free(dados);
    fprintf(stderr, "aviso: chave na tela fica no historico do terminal; "
                    "use -ic para inserir nos arquivos .zip/.key\n");
    return 0;
}

static int modo_combinado_cipher(int argc, char **argv)
{
    int include = 0, include_longo = 0, cipher = 0, zip = 0, uniao = 0;
    int pede_senha = 0, so_opcoes = 1, n = 0, i, resultado = 1;
    char **operandos = malloc(sizeof *operandos * (size_t) (argc > 1 ? argc : 1));
    char **arquivos;
    const char *senha = NULL;
    char *saida = NULL, *chave = NULL;
    unsigned char *conteudo = NULL;
    size_t tam = 0, cap = 0;
    int cifrar, usa_seed = 0, efetivos = 0;
    char senha_digitada[64], chave_cifra[40];
    const char *senha_ou_chave = NULL;
    uint64_t seed = 0;
    struct stat st_primeiro;

    if (!operandos)
        return 1;
    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (so_opcoes && strcmp(a, "--") == 0) { so_opcoes = 0; continue; }
        if (so_opcoes && a[0] == '-' && a[1] == '-' && a[2]) {
            if (igual_ci(a, "--include")) { include = 1; include_longo = 1; }
            else if (igual_ci(a, "--insert")) include = 1;
            else if (igual_ci(a, "--cipher") || igual_ci(a, "--cripto")) cipher = 1;
            else if (igual_ci(a, "--union")) uniao = 1;
            else if (igual_ci(a, "--zip")) zip = 1;
            else if (igual_ci(a, "--prompt-senha") ||
                     igual_ci(a, "--senha-mascarada")) pede_senha = 1;
            else { free(operandos); return -1; }
            continue;
        }
        if (so_opcoes && a[0] == '-' && a[1]) {
            int j, ok = 1;
            for (j = 1; a[j]; j++) {
                char c = (char) tolower((unsigned char) a[j]);
                if (c == 'i') include = 1;
                else if (c == 'c') cipher = 1;
                else if (c == 'u') uniao = 1;
                else if (c == 'z') zip = 1;
                else ok = 0;
            }
            if (!ok) { free(operandos); return -1; }
            continue;
        }
        operandos[n++] = argv[i];
    }
    /* palavra cipher depois dos documentos: archiv -u a b cipher [senha] */
    {
        int k;
        for (k = 1; k < n; k++) {
            if (!igual_ci(operandos[k], "cipher"))
                continue;
            if (!uniao && !include && !zip)
                break;
            cipher = 1;
            if (n - k - 1 > 1) {
                fprintf(stderr, "%s: depois de cipher so pode vir a senha "
                        "(6 caracteres alfanumericos)\n", programa);
                free(operandos);
                return 2;
            }
            if (n - k - 1 == 1)
                senha = operandos[k + 1];
            n = k;
            break;
        }
    }
    if (!include && !uniao && !(cipher && zip) && !zip) {
        free(operandos); return -1;
    }
    if (include && !include_longo && !cipher && !zip && !uniao) {
        free(operandos); return -1; /* -i sozinho continua sendo o poema */
    }
    if (uniao && !cipher && !zip && !include) {
        free(operandos); return -1; /* -u sozinho continua sendo a uniao */
    }
    if (cipher && !zip && !include && !uniao) {
        free(operandos); return -1; /* -c sozinho continua o modo antigo */
    }
    if (zip && !cipher && !include && !uniao && n < 2) {
        free(operandos); return -1; /* -z de um arquivo: modo antigo */
    }
    if (cipher && zip && !include && !uniao &&
        (n < 3 || (n >= 1 && termina_zip(operandos[0])))) {
        free(operandos); return -1; /* -cz arquivo senha / -cz saida.zip ... */
    }
    if (!senha && n >= 2 && senha_formato(operandos[n - 1]) &&
        access(operandos[n - 1], F_OK) != 0) {
        senha = operandos[n - 1];
        n--;
    }
    arquivos = operandos;
    if (n >= 3 && termina_zip(operandos[0])) {
        saida = strdup(operandos[0]);
        arquivos = operandos + 1;
        n--;
    } else if (n >= 1) {
        saida = malloc(strlen(operandos[0]) + 5);
        if (saida)
            sprintf(saida, "%s.zip", operandos[0]);
    }
    if (!saida) { free(operandos); return 1; }
    if (n < 2 && !(include && cipher && !uniao && n == 1)) {
        fprintf(stderr, "%s: faltam documentos: use archiv -ic arquivo1 "
                "arquivo2... [senha], archiv -u arquivo1 arquivo2... cipher "
                "[senha] ou archiv -icuz arquivo1 arquivo2... [senha] "
                "(pelo menos dois documentos; para um so, -c arquivo senha)\n",
                programa);
        free(saida); free(operandos);
        return 2;
    }
    if (senha && !senha_sypher_valida(senha, "--cipher", argc)) {
        free(saida); free(operandos);
        return 2;
    }
    if (access(saida, F_OK) == 0) {
        fprintf(stderr, "%s: %s ja existe; nao sobrescrevo\n", programa, saida);
        free(saida); free(operandos);
        return 1;
    }
    for (i = 0; i < n; i++) {
        struct stat st;
        unsigned char *dados;
        size_t tam_dados = 0;
        if (stat(arquivos[i], &st) != 0 || !S_ISREG(st.st_mode)) {
            fprintf(stderr, "%s: %s: nao e um arquivo regular existente\n",
                    programa, arquivos[i]);
            goto fim;
        }
        if (i == 0)
            st_primeiro = st;
        if (uniao && i > 0 && st.st_dev == st_primeiro.st_dev &&
            st.st_ino == st_primeiro.st_ino)
            continue; /* como no -u: o primeiro nao se une a si mesmo */
        dados = le_arquivo(arquivos[i], &tam_dados);
        if (!dados) {
            fprintf(stderr, "%s: %s: nao consegui ler\n", programa, arquivos[i]);
            goto fim;
        }
        if (uniao) {
            if (tam_dados > 0 && tam > 0 && conteudo[tam - 1] != '\n') {
                if (anexar_bytes(&conteudo, &tam, &cap, "\n", 1) != 0) {
                    free(dados); goto fim;
                }
            }
            if (anexar_bytes(&conteudo, &tam, &cap, dados, tam_dados) != 0) {
                free(dados); goto fim;
            }
        } else {
            /* para a seed: nome + conteudo de cada documento, na ordem */
            if (anexar_bytes(&conteudo, &tam, &cap, arquivos[i],
                             strlen(arquivos[i]) + 1) != 0 ||
                anexar_bytes(&conteudo, &tam, &cap, dados, tam_dados) != 0 ||
                anexar_bytes(&conteudo, &tam, &cap, "", 1) != 0) {
                free(dados); goto fim;
            }
        }
        free(dados);
        efetivos++;
    }
    if (efetivos < 2 && !(include && cipher && !uniao && efetivos == 1)) {
        fprintf(stderr, "%s: faltam documentos diferentes para unir\n", programa);
        goto fim;
    }
    if (!conteudo) { /* documentos vazios: buffer vazio valido */
        conteudo = malloc(1);
        if (!conteudo) goto fim;
        conteudo[0] = '\0';
    }
    /* -z sozinho, sem senha, continua zip comum (sem cifra) de varios */
    cifrar = cipher || include || uniao || senha != NULL || pede_senha;
    senha_ou_chave = senha;
    if (cifrar && !senha) {
        if (pede_senha || deve_pedir_senha_mascarada(0)) {
            if (ler_senha_mascarada(senha_digitada, sizeof senha_digitada, 1) != 0)
                goto fim;
            if (senha_digitada[0]) {
                if (!senha_sypher_valida(senha_digitada, "--cipher", argc)) {
                    resultado = 2;
                    goto fim;
                }
                senha_ou_chave = senha_digitada;
            } else {
                usa_seed = 1;
            }
        } else {
            usa_seed = 1;
        }
    }
    if (usa_seed) {
        seed = seed_de_conteudo(conteudo, tam);
        snprintf(chave_cifra, sizeof chave_cifra, "seed:%016llx",
                 (unsigned long long) seed);
        senha_ou_chave = chave_cifra;
        chave = nome_com_extensao_key(saida);
        if (!chave)
            goto fim;
        if (access(chave, F_OK) == 0) {
            fprintf(stderr, "%s: %s ja existe; nao sobrescrevo\n",
                    programa, chave);
            goto fim;
        }
    }
    {
        int *posicoes = malloc(sizeof *posicoes * (size_t) n);
        if (!posicoes) goto fim;
        for (i = 0; i < n; i++) posicoes[i] = i + 2;
        resultado = cria_zip_criptografado(saida, 0,
                                       cifrar ? senha_ou_chave : NULL, 0,
                                       arquivos, posicoes, n,
                                       uniao ? conteudo : NULL,
                                       uniao ? tam : 0);
        free(posicoes);
    }
    if (resultado == 0 && usa_seed) {
        if (escrever_documento_chave(chave, saida, 1, seed, chave_cifra) != 0) {
            unlink(saida);
            fprintf(stderr, "%s: nao consegui escrever %s; %s removido\n",
                    programa, chave, saida);
            resultado = 1;
            goto fim;
        }
    }
    if (resultado == 0) {
        if (uniao)
            printf("%s criado: %d documentos unidos num so (%s), %s\n",
                   saida, efetivos, arquivos[0],
                   cifrar ? "cifrado com senha" : "sem cifra");
        else
            printf("%s criado: %d documentos incluidos, %s\n",
                   saida, efetivos,
                   cifrar ? "cifrado com senha" : "sem cifra");
        if (usa_seed)
            printf("chave em %s (guarde separada do zip)\n", chave);
    }
fim:
    free(conteudo);
    free(chave);
    free(saida);
    free(operandos);
    return resultado;
}


/* Cipher puro (sem zip): -c printa na tela, -ic insere em
 * arquivo.cipher (+ arquivo.key no modo seed). Zip so com -z:
 * nem todo mundo tem unzip na maquina. */
static int modo_cipher_puro(int argc, char **argv)
{
    int cipher = 0, zipar = 0, inserir = 0, prompt = 0, n_op = 0;
    const char *operandos[4]; int posicoes[4];
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (igual_ci(a, "--cipher")) { cipher = 1; continue; }
        if (igual_ci(a, "--zip")) { zipar = 1; continue; }
        if (igual_ci(a, "--insert") || igual_ci(a, "--include")) { inserir = 1; continue; }
        if (igual_ci(a, "--prompt-senha") || igual_ci(a, "--senha-mascarada") ||
            igual_ci(a, "--masked-password")) { prompt = 1; continue; }
        if (a[0] == '-' && a[1] && !strchr(a, '=') && a[1] != '-') {
            int j, ok = 1, c = 0, z = 0, ins = 0;
            for (j = 1; a[j]; j++) {
                char ch = (char) tolower((unsigned char) a[j]);
                if (ch == 'c') c = 1;
                else if (ch == 'z') z = 1;
                else if (ch == 'i') ins = 1;
                else ok = 0;
            }
            if (ok && (c || z || ins)) {
                cipher |= c; zipar |= z; inserir |= ins; continue;
            }
        }
        if (n_op < 4) { operandos[n_op] = a; posicoes[n_op] = i; }
        n_op++;
    }
    if (!cipher || zipar || n_op < 1 || n_op > 2) return -1;
    const char *arquivo = operandos[0];
    const char *senha = n_op == 2 ? operandos[1] : NULL;
    if (senha && !*senha) senha = NULL;
    char senha_digitada[64] = "";
    if (!senha && deve_pedir_senha_mascarada(prompt)) {
        if (ler_senha_mascarada(senha_digitada, sizeof senha_digitada, 1) != 0) {
            fprintf(stderr, "%s: entrada de senha cancelada\n", programa);
            return 2;
        }
        if (*senha_digitada) senha = senha_digitada;
    }
    if (senha && !senha_sypher_valida(senha, "-c/--cipher",
                                      n_op == 2 ? posicoes[1] : argc))
        return 2;
    unsigned char *dados = NULL; size_t tam = 0; mode_t permissoes = 0644;
    int rc = ler_arquivo_inteiro(arquivo, &dados, &tam, &permissoes);
    if (rc != 0) return rc;
    if (versao_sypher(dados, tam)) {
        fprintf(stderr, "erro: %s ja esta cifrado com cipher; use -d/--decipher\n", arquivo);
        free(dados); return 1;
    }
    uint64_t seed = seed_de_conteudo(dados, tam);
    char chave_cifra[64];
    if (senha) snprintf(chave_cifra, sizeof chave_cifra, "%s", senha);
    else snprintf(chave_cifra, sizeof chave_cifra, "seed:%016llx",
                  (unsigned long long) seed);
    unsigned char *saida = malloc(tam + SYPHER_CABECALHO_TAM);
    if (!saida) { free(dados); return 1; }
    memcpy(saida, senha ? SYPHER_MAGIC : SYPHER_MAGIC_SEED, SYPHER_MAGIC_TAM);
    guardar_u32(saida + 16, crc32_dados(dados, tam));
    guardar_u64(saida + 20, (uint64_t) tam);
    struct zipcrypto z; zipcrypto_inicia(&z, chave_cifra);
    for (size_t i = 0; i < tam; i++)
        saida[SYPHER_CABECALHO_TAM + i] = zipcrypto_cifra(&z, dados[i]);
    free(dados);
    size_t tam_saida = tam + SYPHER_CABECALHO_TAM;
    if (!inserir) {
        printf("chave primaria: %s\n", chave_cifra);
        printf("cifrado (base64, %s.cipher):\n", arquivo);
        printa_base64(saida, tam_saida);
        fprintf(stderr, "aviso: chave na tela fica no historico do terminal; "
                        "use -ic para inserir em %s.cipher\n", arquivo);
        free(saida); return 0;
    }
    char *destino = malloc(strlen(arquivo) + 8);
    if (!destino) { free(saida); return 1; }
    sprintf(destino, "%s.cipher", arquivo);
    if (access(destino, F_OK) == 0) {
        fprintf(stderr, "%s: %s ja existe; nao vou sobrescreve-lo\n", programa, destino);
        free(destino); free(saida); return 1;
    }
    char *chave = senha ? NULL : nome_com_extensao_key(destino);
    if (!senha && (!chave || access(chave, F_OK) == 0)) {
        fprintf(stderr, "%s: o documento de chave %s ja existe; nao vou sobrescreve-lo\n",
                programa, chave ? chave : "(.key)");
        free(chave); free(destino); free(saida); return 1;
    }
    rc = gravar_arquivo_atomico(destino, saida, tam_saida, permissoes);
    free(saida);
    if (rc != 0) { free(chave); free(destino); return rc; }
    printf("%s criado: cifrado com cipher, sem zip (%zu bytes)\n", destino, tam);
    if (!senha) {
        if (escrever_documento_chave(chave, destino, 1, seed, chave_cifra) != 0) {
            fprintf(stderr, "erro: nao consegui escrever %s\n", chave);
            free(chave); free(destino); return 1;
        }
        printf("chave em %s (guarde separada do .cipher)\n", chave);
        printf("decifre com: %s -d %s %s\n", programa, destino, chave);
    } else {
        printf("decifre com: %s -d %s senha\n", programa, destino);
    }
    free(chave); free(destino);
    return 0;
}

static int modo_cipher_zip(int argc, char **argv) {
    { int puro = modo_cipher_puro(argc, argv); if (puro >= 0) return puro; }
    { int combinado = modo_combinado_cipher(argc, argv); if (combinado >= 0) return combinado; }
    int cipher = 0, zipar = 0, prompt = 0;
    const char *operandos[4]; int posicoes[4]; int n_op = 0;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (igual_ci(a, "--cipher")) { cipher = 1; continue; }
        if (igual_ci(a, "--zip")) { zipar = 1; continue; }
        if (igual_ci(a, "--prompt-senha") || igual_ci(a, "--senha-mascarada") ||
            igual_ci(a, "--masked-password")) { prompt = 1; continue; }
        if (a[0] == '-' && a[1] && !a[2] &&
            (a[1] == 'c' || a[1] == 'C' || a[1] == 'z' || a[1] == 'Z')) {
            if (a[1] == 'c' || a[1] == 'C') cipher = 1; else zipar = 1;
            continue;
        }
        if (a[0] == '-' && a[2] && !a[3] &&
            (((a[1] == 'c' || a[1] == 'C') && (a[2] == 'z' || a[2] == 'Z')) ||
             ((a[1] == 'z' || a[1] == 'Z') && (a[2] == 'c' || a[2] == 'C')))) {
            cipher = 1; zipar = 1; continue;
        }
        if (n_op < 4) { operandos[n_op] = a; posicoes[n_op] = i; }
        n_op++;
    }
    if (!cipher && !zipar) return -1;
    const char *flag = cipher ? "-c/--cipher" : "-z/--zip";
    if (n_op == 0) {
        fprintf(stderr, "%s: falta o arquivo depois de %s: esperado na posicao %d (uso: %s %s arquivo%s)\n",
                programa, flag, argc, programa, flag, cipher ? " [senha]" : "");
        return 2;
    }
    if (n_op > (cipher ? 2 : 1)) {
        fprintf(stderr, "%s: argumento a mais na posicao %d: '%s' (uso: %s %s arquivo%s)\n",
                programa, posicoes[cipher ? 2 : 1], operandos[cipher ? 2 : 1],
                programa, flag, cipher ? " [senha]" : "");
        return 2;
    }
    const char *arquivo = operandos[0];
    const char *senha = n_op == 2 ? operandos[1] : NULL;
    if (senha && !*senha) senha = NULL;
    char senha_digitada[64] = "";
    if (cipher && !senha && deve_pedir_senha_mascarada(prompt)) {
        if (ler_senha_mascarada(senha_digitada, sizeof senha_digitada, 1) != 0) {
            fprintf(stderr, "%s: entrada de senha cancelada\n", programa);
            return 2;
        }
        if (*senha_digitada) senha = senha_digitada;
    }
    if (senha && !senha_sypher_valida(senha, flag, n_op == 2 ? posicoes[1] : argc)) return 2;
    size_t tam_nome = strlen(arquivo);
    char *saida = malloc(tam_nome + 5);
    if (!saida) { fprintf(stderr, "erro: sem memoria\n"); return 1; }
    memcpy(saida, arquivo, tam_nome); memcpy(saida + tam_nome, ".zip", 5);
    if (access(saida, F_OK) == 0) {
        fprintf(stderr, "%s: %s ja existe; nao vou sobrescreve-lo\n", programa, saida);
        free(saida); return 1;
    }
    char *arquivos[1] = { (char *)arquivo };
    int pos_arquivo[1] = { posicoes[0] };
    if (!cipher) {
        int r = cria_zip_criptografado(saida, posicoes[0], NULL, posicoes[0],
                                       arquivos, pos_arquivo, 1, NULL, 0);
        free(saida); return r;
    }
    if (senha) {
        /* Regra geral: sem -i printa na tela; -ic insere nos arquivos. */
        int r = cipher_na_tela(saida, posicoes[0], arquivo, senha, senha);
        free(saida); return r;
    }
    /* Sem senha: o proprio conteudo e a seed; a chave derivada cifra o
       zip e vai no documento .key, entregue a quem cifrou. */
    unsigned char *dados = NULL; size_t tam = 0; mode_t permissoes = 0644;
    int rc = ler_arquivo_inteiro(arquivo, &dados, &tam, &permissoes);
    if (rc != 0) { free(saida); return rc; }
    uint64_t seed = seed_de_conteudo(dados, tam);
    free(dados);
    char chave_cifra[64];
    snprintf(chave_cifra, sizeof chave_cifra, "seed:%016llx",
             (unsigned long long)seed);
    {
        int r = cipher_na_tela(saida, posicoes[0], arquivo, chave_cifra, chave_cifra);
        free(saida); return r;
    }
}

/* Decipher de zip: -d/--decipher arquivo.zip [senha|.key]; sem senha,
   extrai zip sem cifra. Devolve -1 para os demais casos (legado). */
static int modo_decipher_zip(int argc, char **argv) {
    if (argc < 3) return -1;
    if (!igual_ci(argv[1], "-d") && !igual_ci(argv[1], "--decipher")) return -1;
    const char *arquivo = argv[2];
    /* Decipher puro: -d arquivo.cipher [senha|arquivo.key] grava
     * de volta sem o .cipher, sem sobrescrever. */
    {
        size_t la = strlen(arquivo);
        if (la > 7 && igual_ci(arquivo + la - 7, ".cipher")) {
            unsigned char *dados = NULL; size_t tam = 0; mode_t permissoes = 0644;
            int rc = ler_arquivo_inteiro(arquivo, &dados, &tam, &permissoes);
            if (rc != 0) return rc;
            int versao = versao_sypher(dados, tam);
            if (!versao || tam < SYPHER_CABECALHO_TAM ||
                ler_u64(dados + 20) != (uint64_t) (tam - SYPHER_CABECALHO_TAM)) {
                fprintf(stderr, "erro: %s nao e um .cipher valido do archiv\n", arquivo);
                free(dados); return 1;
            }
            char chave_cifra[256];
            if (argc == 4 && termina_com_key(argv[3])) {
                if (ler_chave_documento(argv[3], chave_cifra, sizeof chave_cifra) != 0) {
                    fprintf(stderr, "%s: documento de chave invalido na posicao 3: %s\n",
                            programa, argv[3]);
                    free(dados); return 1;
                }
            } else if (argc == 4 && versao == 1) {
                snprintf(chave_cifra, sizeof chave_cifra, "%s", argv[3]);
            } else if (argc == 4) {
                fprintf(stderr, "erro: %s foi cifrado no modo seed; decifre com o .key: "
                        "%s -d %s arquivo.key\n", arquivo, programa, arquivo);
                free(dados); return 1;
            } else {
                fprintf(stderr, "erro: falta a senha ou o .key depois de %s (posicao 3)\n", arquivo);
                free(dados); return 1;
            }
            size_t tam_saida = tam - SYPHER_CABECALHO_TAM;
            unsigned char *saida = malloc(tam_saida ? tam_saida : 1);
            if (!saida) { free(dados); return 1; }
            struct zipcrypto z; zipcrypto_inicia(&z, chave_cifra);
            for (size_t i = 0; i < tam_saida; i++)
                saida[i] = zipcrypto_decifra(&z, dados[SYPHER_CABECALHO_TAM + i]);
            if (crc32_dados(saida, tam_saida) != ler_u32(dados + 16)) {
                fprintf(stderr, "erro: senha/chave incorreta para %s; nada foi gravado\n", arquivo);
                free(saida); free(dados); return 1;
            }
            char *base = strndup(arquivo, la - 7);
            free(dados);
            if (!base) { free(saida); return 1; }
            /* Se o original ainda existe, grava nome.decipher.ext;
               se esse tambem existir, nome.decipher-2.ext, -3, ... */
            char *destino = NULL;
            if (access(base, F_OK) != 0) {
                destino = base; base = NULL;
            } else {
                const char *ponto = strrchr(base, '.');
                const char *barra = strrchr(base, '/');
                if (!ponto || (barra && ponto < barra) || ponto == base)
                    ponto = base + strlen(base);
                for (int n = 1; n < 1000 && !destino; n++) {
                    char sufixo[32];
                    if (n == 1) snprintf(sufixo, sizeof sufixo, ".decipher");
                    else snprintf(sufixo, sizeof sufixo, ".decipher-%d", n);
                    size_t need = strlen(base) + strlen(sufixo) + 1;
                    char *cand = malloc(need);
                    if (!cand) break;
                    snprintf(cand, need, "%.*s%s%s",
                             (int) (ponto - base), base, sufixo, ponto);
                    if (access(cand, F_OK) != 0) destino = cand;
                    else free(cand);
                }
                free(base);
            }
            if (!destino) { free(saida); return 1; }
            rc = gravar_arquivo_atomico(destino, saida, tam_saida, permissoes);
            free(saida);
            if (rc == 0) printf("%s criado: decifrado (%zu bytes)\n", destino, tam_saida);
            free(destino);
            return rc;
        }
    }
    unsigned char cab[2]; size_t lidos = 0;
    FILE *f = fopen(arquivo, "rb");
    if (f) { lidos = fread(cab, 1, 2, f); fclose(f); }
    if (!(lidos == 2 && cab[0] == 'P' && cab[1] == 'K')) return -1;
    if (argc == 3) {
        char senha_digitada[64] = "";
        if (deve_pedir_senha_mascarada(0) &&
            ler_senha_mascarada(senha_digitada, sizeof senha_digitada, 0) == 0 &&
            senha_digitada[0])
            return extrai_zip(arquivo, 2, senha_digitada, 3);
        return extrai_zip(arquivo, 2, NULL, 3);
    }
    if (argc == 4 && termina_com_key(argv[3])) {
        char chave_cifra[256];
        if (ler_chave_documento(argv[3], chave_cifra, sizeof chave_cifra) != 0) {
            fprintf(stderr, "%s: documento de chave invalido na posicao 3: %s nao contem uma linha 'key:' valida\n",
                    programa, argv[3]);
            return 1;
        }
        return extrai_zip(arquivo, 2, chave_cifra, 3);
    }
    return -1;
}

/* ---------------- Tora (-t, --tora) ---------------- */
/* Imprime as letras da Tora embutidas (TORA_LETRAS, de tora.h),
 * destacadas no terminal; --all imprime todas as letras. SAIDA opcional
 * grava tambem uma copia simples, sem cores. Retorna -1 se nao for
 * este modo. Com carimbo [[CC]AA]MMDDhhmm[.ss], -t continua sendo
 * o touch; por isso -t so entra aqui com SKIP numerico que nao
 * tenha a forma de carimbo. */
static int tora_eh_numero(const char *s)
{
    if (*s == '+' || *s == '-') s++;
    if (!*s) return 0;
    for (; *s; s++) if (!isdigit((unsigned char)*s)) return 0;
    return 1;
}

static int tora_eh_carimbo(const char *s)
{
    size_t i, n = strlen(s), ponto = n;
    for (i = 0; i < n; i++) {
        if (s[i] == '.') { ponto = i; break; }
        if (!isdigit((unsigned char)s[i])) return 0;
    }
    if (ponto != 8 && ponto != 10 && ponto != 12) return 0;
    if (ponto == n) return 1;
    return n == ponto + 3 && isdigit((unsigned char)s[ponto + 1]) &&
           isdigit((unsigned char)s[ponto + 2]);
}

static void tora_utf8(FILE *f, unsigned cp)
{
    fputc((int)(0xC0u | (cp >> 6)), f);
    fputc((int)(0x80u | (cp & 0x3Fu)), f);
}

/* Letra pelo indice, so a consoante, sem nikud: como no rolo
 * original (o nikud e camada posterior, dos massoretas). */
static void tora_letra(FILE *f, size_t indice, int destaque, int cor)
{
    if (cor && destaque) { fputc(27, f); fputs("[1;43;30m", f); }
    tora_utf8(f, 0x05D0u + (unsigned)(TORA_LETRAS[indice] - 'A'));
    if (cor && destaque) { fputc(27, f); fputs("[0m", f); }
}

/* Progresso no terminal (stderr, para nao poluir a saida nem o
 * arquivo): Tora: feitas/total (pct%) [####----] */
static void tora_progresso(size_t feitas, size_t total)
{
    char barra[31];
    size_t cheio = total ? feitas * 30 / total : 30, k;
    for (k = 0; k < 30; k++) barra[k] = k < cheio ? '#' : '-';
    barra[30] = '\0';
    fprintf(stderr, "\rTora: %zu/%zu (%3zu%%) [%s]", feitas, total,
            total ? feitas * 100 / total : 100, barra);
    fflush(stderr);
}

static void tora_dormir_5ms(void)
{
#if defined(_WIN32)
    Sleep(5);
#else
    struct timespec ts;
    ts.tv_sec = 0;
    ts.tv_nsec = 5 * 1000 * 1000;
    nanosleep(&ts, NULL);
#endif
}

/* Barra unica estatica: atualiza no mesmo lugar de 0 a 100% (so \r,
 * sem Enter repetido), um unico \n ao fim; depois todos os
 * caracteres de uma vez. No terminal cada linha sai em ordem visual
 * RTL justificado, max. 30 letras/linha, sem nikud, sem controles
 * no inicio da linha); em arquivo/redirecionado, ordem logica. */
static int tora_imprimir(FILE *destino, int cor, int todas,
                         long long skip, long long passo, long largura,
                         int progresso, int digitando, int barra_abaixo,
                         size_t total)
{
    size_t esperadas = todas ? total
                             : (total + (size_t)passo - 1) / (size_t)passo;
    size_t por_linha = 30; /* max. 30 letras/linha, como no rolo */    (void)largura;
    size_t emitidas = 0;
    long long pos = skip > 0 ? 0 : (long long)total - 1;
    (void)digitando; (void)barra_abaixo;
    if (progresso) {
        int pct, i;
        for (pct = 0; pct <= 100; pct++) {
            tora_progresso(esperadas * (size_t)pct / 100, esperadas);
            for (i = 0; i < 4; i++) tora_dormir_5ms();
        }
        fputc('\n', stderr);
    }
    while (emitidas < esperadas) {
        size_t indices[128];
        int destaques[128];
        size_t seg = por_linha, k;
        if (seg > esperadas - emitidas) seg = esperadas - emitidas;
        for (k = 0; k < seg; k++) {
            if (todas) {
                size_t i = emitidas + k;
                indices[k] = i;
                destaques[k] = skip > 0 ? (i % (size_t)passo == 0)
                                        : ((total - 1 - i) % (size_t)passo == 0);
            } else {
                indices[k] = (size_t)pos;
                destaques[k] = 1;
                pos += skip;
            }
        }
        if (destino && cor) {
            /* Justificado a direita, sem controles no inicio da
             * linha: espacos contam letras. */
            size_t pad;
            for (pad = seg; pad < por_linha; pad++) fputc(' ', destino);
            if (!todas) { fputc(27, destino); fputs("[1;43;30m", destino); }
            for (k = seg; k-- > 0;)
                tora_letra(destino, indices[k], destaques[k], todas ? cor : 0);
            if (!todas) { fputc(27, destino); fputs("[0m", destino); }
        } else if (destino) {
            size_t pad;
            for (k = 0; k < seg; k++)
                tora_letra(destino, indices[k], destaques[k], cor);
            for (pad = seg; pad < por_linha; pad++) fputc(' ', destino);
        }
        emitidas += seg;
        if (destino) fputc('\n', destino);
    }
    if (destino) fflush(destino);
    return destino && ferror(destino);
}

static int modo_tora(int argc, char **argv)
{
    const char *skip_txt = NULL, *saida_nome = NULL;
    char *fim = NULL;
    long long skip, passo;
    size_t total = strlen(TORA_LETRAS);
    long largura;
    int idx, cor = 0, progresso = 0, todas = 0, erro = 0;
    int tem_tora = 0, inserir = 0;
    FILE *saida = NULL;
    if (argc < 2) return -1;
    /* -i/--insert e geral, como o >> do shell: com SAIDA, insere
     * (acrescenta) no fim do arquivo em vez de sobrescrever.
     * Formas: -t 50 arq | -it 50 arq | -i -t 50 arq |
     *         --insert --tora 50 arq | --tora=50 arq */
    for (idx = 1; idx < argc; idx++) {
        const char *arg = argv[idx];
        if (igual_ci(arg, "-i") || igual_ci(arg, "--insert")) {
            inserir = 1;
        } else if (igual_ci(arg, "-it") || igual_ci(arg, "-ti")) {
            inserir = 1; tem_tora = 1;
            if (idx + 1 >= argc || !tora_eh_numero(argv[idx + 1])) {
                fprintf(stderr, "%s: -it exige SKIP numerico\n", programa);
                uso(stderr); return 2;
            }
            skip_txt = argv[++idx];
        } else if (igual_ci(arg, "--tora") || igual_ci(arg, "--torah") ||
                   strcmp(arg, "-t") == 0) {
            if (idx + 1 >= argc || !tora_eh_numero(argv[idx + 1]) ||
                tora_eh_carimbo(argv[idx + 1])) {
                if (!tem_tora && !inserir && idx == 1 && strcmp(arg, "-t") == 0)
                    return -1; /* touch: -t STAMP */
                fprintf(stderr, "%s: --tora exige SKIP numerico\n", programa);
                uso(stderr); return 2;
            }
            tem_tora = 1; skip_txt = argv[++idx];
        } else if (comeca_ci(arg, "--torah=")) {
            tem_tora = 1; skip_txt = arg + 8;
        } else if (comeca_ci(arg, "--tora=")) {
            tem_tora = 1; skip_txt = arg + 7;
        } else if (arg[0] == '-' && arg[1] == 't' && arg[2] &&
                   tora_eh_numero(arg + 2) && !tora_eh_carimbo(arg + 2)) {
            tem_tora = 1; skip_txt = arg + 2;
        } else if (igual_ci(arg, "--all") || igual_ci(arg, "--todas") ||
                   igual_ci(arg, "--full")) {
            todas = 1;
        } else if (igual_ci(arg, "--only") || igual_ci(arg, "--somente")) {
            todas = 0;
        } else if (!saida_nome && tem_tora) {
            saida_nome = arg;
        } else {
            return -1; /* nao e modo Tora: outro modo decide */
        }
    }
    if (!tem_tora) return -1;
    errno = 0;
    skip = strtoll(skip_txt, &fim, 10);
    if (errno || !fim || *fim || skip == 0) {
        fprintf(stderr, "%s: SKIP deve ser um numero diferente de zero: %s\n",
                programa, skip_txt);
        return 2;
    }
    passo = skip < 0 ? -skip : skip;
    if (saida_nome && strcmp(saida_nome, "-") != 0) {
        /* -i/--insert: acrescenta no fim (como >>), sem apagar o
         * que ja existe; sem -i, sobrescreve. */
        saida = fopen(saida_nome, inserir ? "ab+" : "wb");
        if (saida && inserir) {
            /* Se o arquivo nao termina em nova linha, comeca uma. */
            if (fseek(saida, 0, SEEK_END) == 0 && ftell(saida) > 0 &&
                fseek(saida, -1, SEEK_END) == 0 && fgetc(saida) != '\n')
                fputc('\n', saida);
            fseek(saida, 0, SEEK_END);
        }
        if (!saida) {
            fprintf(stderr, "%s: %s: %s\n", programa, saida_nome,
                    strerror(errno));
            return 1;
        }
    }
#if defined(_WIN32)
    cor = _isatty(_fileno(stdout));
    progresso = _isatty(_fileno(stderr));
    if (cor) {
        HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD modo = 0;
        SetConsoleOutputCP(CP_UTF8);
        if (GetConsoleMode(h, &modo))
            SetConsoleMode(h, modo | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
#else
    cor = isatty(STDOUT_FILENO);
    progresso = isatty(STDERR_FILENO);
#endif
    largura = (todas && passo >= 2 && passo <= 120) ? (long)passo : 72;
    /* Sem SAIDA: texto digitado letra a letra, com a barra de progresso
     * abaixo dele, empurrada para baixo a cada linha e enchendo na
     * proporcao digitadas/total de letras puladas, ao mesmo tempo.
     * Com SAIDA em arquivo: nao imprime o texto no terminal, so o
     * progresso numa linha. */
    if (saida)
        erro = tora_imprimir(saida, 0, todas, skip, passo, largura,
                             progresso, 0, 0, total);
    else
        erro = tora_imprimir(stdout, cor, todas, skip, passo, largura,
                             progresso, cor, progresso && cor, total);
    if (fflush(stdout) != 0 || ferror(stdout)) erro = 1;
    if (saida && (fflush(saida) != 0 || ferror(saida))) erro = 1;
    if (saida && fclose(saida) != 0) erro = 1;
    if (erro)
        fprintf(stderr, "%s: erro ao escrever a saida da Tora\n", programa);
    return erro ? 1 : 0;
}

static int modo_zip(int argc, char **argv) {
    { int r = modo_cipher_zip(argc, argv); if (r != -1) return r; }
    { int r = modo_decipher_zip(argc, argv); if (r != -1) return r; }
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--") == 0) return -1;
        int cripto = igual_ci(argv[i], "-c") || igual_ci(argv[i], "--cripto");
        int decript = igual_ci(argv[i], "-d") || igual_ci(argv[i], "--decript");
        int sypher = igual_ci(argv[i], "-s") || igual_ci(argv[i], "--sypher") || igual_ci(argv[i], "--sypher-seed");
        int seed = igual_ci(argv[i], "--sypher-seed") || igual_ci(argv[i], "--desypher-seed");
        int desypher = igual_ci(argv[i], "--desypher") || igual_ci(argv[i], "--desypher-seed");
        int decipher = igual_ci(argv[i], "--decipher");
        int d_curto = igual_ci(argv[i], "-d") || decipher;
        const char *zip_embutido = NULL;
        if (comeca_ci(argv[i], "--cripto=") || comeca_ci(argv[i], "--decript=") || comeca_ci(argv[i], "--sypher=") || comeca_ci(argv[i], "--desypher=")) {
            cripto = comeca_ci(argv[i], "--cripto=");
            sypher = comeca_ci(argv[i], "--sypher=");
            desypher = comeca_ci(argv[i], "--desypher=");
            decript = comeca_ci(argv[i], "--decript=");
            zip_embutido = argv[i] + (desypher ? 11 : decript ? 10 : 9); }
        if (!cripto && !decript && !sypher && !desypher && !decipher) continue;
        const char *flag = cripto ? "-c/--cripto" : sypher ? "-s/--sypher" : desypher || d_curto ? "-d/--decipher" : "--decript";
        int pos_zip = zip_embutido ? i : i + 1;
        const char *zip = zip_embutido ? zip_embutido : (i + 1 < argc ? argv[i + 1] : NULL);
        if (!zip || !*zip) {
            fprintf(stderr, "%s: falta o arquivo%s depois de %s (posicao %d): esperado na posicao %d%s\n", programa, cripto || (decript && !d_curto) ? " .zip" : "", flag, i, i + 1, sypher || desypher || d_curto ? "; depois dele e preciso uma senha de exatamente 6 caracteres alfanumericos" : "");
            return 2;
        }
        int pos_senha = zip_embutido ? i + 1 : i + 2;
        int sem_senha = 0;
        int prompt_senha = pos_senha < argc &&
            (igual_ci(argv[pos_senha], "--prompt-senha") ||
             igual_ci(argv[pos_senha], "--senha-mascarada") ||
             igual_ci(argv[pos_senha], "--masked-password"));
        if (pos_senha >= argc || ((sypher || desypher || d_curto) && pos_senha < argc &&
            (igual_ci(argv[pos_senha], "--seed") || igual_ci(argv[pos_senha], "--renomear") ||
             igual_ci(argv[pos_senha], "--rename") || igual_ci(argv[pos_senha], "--sem-renomear") ||
             igual_ci(argv[pos_senha], "--email") || igual_ci(argv[pos_senha], "--enviar-email") ||
             igual_ci(argv[pos_senha], "--prompt-senha") || igual_ci(argv[pos_senha], "--senha-mascarada") ||
             igual_ci(argv[pos_senha], "--masked-password")))) {
            if (!sypher && !deve_pedir_senha_mascarada(prompt_senha)) {
                fprintf(stderr, "%s: falta a senha%s depois de %s e de %s: esperada na posicao %d%s\n", programa, desypher || d_curto ? " ou o documento de chave (.key)" : "", flag, zip, pos_senha, desypher || d_curto ? "; e preciso uma senha de exatamente 6 caracteres alfanumericos (letras e numeros) ou um arquivo.key" : "");
                return 2;
            }
            sem_senha = 1;
        }
        const char *senha = sem_senha ? NULL : argv[pos_senha];
        if (sypher && senha && !*senha) { senha = NULL; sem_senha = 1; }
        char senha_digitada[64] = "";
        if (sem_senha && deve_pedir_senha_mascarada(prompt_senha)) {
            if (ler_senha_mascarada(senha_digitada, sizeof senha_digitada, sypher) != 0) {
                fprintf(stderr, "%s: entrada de senha cancelada na posicao %d\n", programa, pos_senha);
                return 2;
            }
            if (*senha_digitada) { senha = senha_digitada; sem_senha = 0; }
            else if (!sypher) {
                fprintf(stderr, "%s: falta a senha ou o documento de chave (.key) depois de %s e de %s: esperada na posicao %d; e preciso uma senha de exatamente 6 caracteres alfanumericos (letras e numeros) ou um arquivo.key\n", programa, flag, zip, pos_senha);
                return 2;
            }
        }
        int d_sypher = 0;
        if (d_curto) {
            /* -d: desypher se cifrado com cipher; senao, decript de zip. */
            unsigned char cab[SYPHER_MAGIC_TAM]; size_t lidos = 0;
            FILE *f = fopen(zip, "rb"); int erro_abertura = errno;
            if (f) { lidos = fread(cab, 1, sizeof cab, f); fclose(f); }
            d_sypher = tem_magic_sypher(cab, lidos);
            if (!d_sypher && !(lidos >= 2 && cab[0] == 'P' && cab[1] == 'K')) {
                if (senha && termina_com_key(senha)) {
                    fprintf(stderr, "%s: documento de chave na posicao %d (%s), mas o arquivo na posicao %d (%s) nao esta cifrado com cipher\n", programa, pos_senha, senha, pos_zip, zip);
                    return 2;
                }
                if (!senha_sypher_valida(senha, flag, pos_senha)) return 2;
                if (!f) fprintf(stderr, "%s: nao foi possivel abrir %s: %s\n", programa, zip, strerror(erro_abertura));
                else fprintf(stderr, "%s: %s nao esta cifrado com cipher nem e um zip para -d/--decript\n", programa, zip);
                return 1;
            }
        }
        {
            int renomear = 0; int email = 0; const char *chave_caminho = NULL; int modificador = 0;
            for (int k = 1; k < argc; k++) {
                if (k == i || k == pos_zip || (k == pos_senha && !sem_senha)) continue;
                if (igual_ci(argv[k], "--seed")) { seed = 1; modificador = 1; continue; }
                if (igual_ci(argv[k], "--renomear") || igual_ci(argv[k], "--rename")) { renomear = 1; modificador = 1; continue; }
                if (igual_ci(argv[k], "--sem-renomear") || igual_ci(argv[k], "--no-rename")) { renomear = -1; modificador = 1; continue; }
                if (comeca_ci(argv[k], "--key=")) { chave_caminho = argv[k] + 6; modificador = 1; continue; }
                if (comeca_ci(argv[k], "--chave=")) { chave_caminho = argv[k] + 8; modificador = 1; continue; }
                if (igual_ci(argv[k], "--email") || igual_ci(argv[k], "--enviar-email")) { email = 1; modificador = 1; continue; }
                if (igual_ci(argv[k], "--sem-email")) { email = -1; modificador = 1; continue; }
                if (igual_ci(argv[k], "--prompt-senha") || igual_ci(argv[k], "--senha-mascarada") || igual_ci(argv[k], "--masked-password")) { modificador = 1; continue; }
                if (sypher || desypher || d_sypher) {
                    fprintf(stderr, "%s: argumento a mais depois da senha: '%s' (posicao %d); uso: %s %s arquivo senha (senha de exatamente 6 caracteres alfanumericos)\n", programa, argv[k], k, programa, flag);
                    return 2;
                }
            }
            if (modificador && !(sypher || desypher || d_sypher)) {
                fprintf(stderr, "%s: --seed/--renomear/--key= so valem com -s/--sypher ou -d/--desypher\n", programa);
                return 2;
            }
            if (sypher || desypher || d_sypher) {
                if ((desypher || d_sypher) && senha && termina_com_key(senha)) {
                    if (chave_caminho) {
                        fprintf(stderr, "%s: documento de chave repetido: posicao %d (%s) e --key=%s; informe so um\n", programa, pos_senha, senha, chave_caminho);
                        return 2;
                    }
                    return modo_sypher(zip, NULL, 1, seed, renomear, senha, pos_senha, 0);
                }
                if (senha && !senha_sypher_valida(senha, flag, pos_senha)) return 2;
                return modo_sypher(zip, senha, desypher || d_sypher, seed, renomear, chave_caminho, pos_senha, email > 0);
            }
        }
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
        int r = cria_zip_criptografado(zip, pos_zip, senha, pos_senha, arquivos, posicoes, quantidade, NULL, 0);
        free(arquivos); free(posicoes);
        return r;
    }
    return -1;
}


/* ---------- Botschaft (-b, --botschaft): leitor local de texto ----------
   Le um arquivo de texto do usuario (padrao: mensagem.txt, ou o caminho
   dado) e navega por blocos separados por linhas em branco: indice ->
   bloco -> texto. Nenhum texto vem embutido; o arquivo e do usuario. */
static int modo_botschaft(int argc, char **argv) {
    if (argc < 2) return -1;
    if (!igual_ci(argv[1], "-b") && !igual_ci(argv[1], "--botschaft")) return -1;
    const char *caminho = argc >= 3 ? argv[2] : "mensagem.txt";
    FILE *f = fopen(caminho, "rb");
    if (!f) {
        fprintf(stderr, "archiv: nao achei %s\n"
            "Extraia o texto do seu PDF para esse arquivo, ex.:\n"
            "  pdftotext -layout \"Biblia - A Mensagem.pdf\" mensagem.txt\n"
            "ou passe o caminho: archiv -b caminho.txt\n", caminho);
        return 1;
    }
    fseek(f, 0, SEEK_END); long tam = ftell(f); fseek(f, 0, SEEK_SET);
    char *texto = malloc((size_t)tam + 1);
    if (!texto) { fclose(f); return 1; }
    if (fread(texto, 1, (size_t)tam, f) != (size_t)tam) { fclose(f); free(texto); return 1; }
    fclose(f); texto[tam] = 0;
    /* blocos separados por linha em branco */
    int cap = 1024, n = 0;
    char **blocos = malloc(sizeof(char*) * cap);
    char *inicio = texto;
    for (long i = 0; i <= tam; i++) {
        int fim = (i == tam) || (texto[i] == '\n' && i + 1 < tam && texto[i+1] == '\n');
        if (fim) {
            if (i > inicio - texto) {
                if (n == cap) { cap *= 2; blocos = realloc(blocos, sizeof(char*) * cap); }
                texto[i] = 0;
                blocos[n++] = inicio;
            }
            inicio = texto + i + 2;
            i++;
        }
    }
    int atual = -1;
    for (;;) {
        printf("\033[2J\033[H");
        if (atual < 0) {
            printf("Botschaft - %s (%d blocos)\n\n", caminho, n);
            int mostrar = n < 60 ? n : 60;
            for (int i = 0; i < mostrar; i++) {
                char titulo[72]; int j = 0;
                for (const char *c = blocos[i]; *c && *c != '\n' && j < 70; c++)
                    titulo[j++] = *c;
                titulo[j] = 0;
                printf("%4d. %s\n", i + 1, titulo);
            }
            if (n > mostrar) printf("... digite o numero do bloco (1 a %d)\n", n);
            printf("\nNumero + Enter (q sai): ");
        } else {
            printf("%s\n\nEnter/b volta, n proximo, p anterior, q sai: ", blocos[atual]);
        }
        fflush(stdout);
        char linha[64];
        if (!fgets(linha, sizeof linha, stdin)) break;
        if (linha[0] == 'q' || linha[0] == 'Q') break;
        if (atual >= 0 && (linha[0] == 'n' || linha[0] == 'N')) {
            if (atual + 1 < n) atual++;
            continue;
        }
        if (atual >= 0 && (linha[0] == 'p' || linha[0] == 'P')) {
            if (atual > 0) atual--;
            continue;
        }
        if (linha[0] == 'b' || linha[0] == 'B' || linha[0] == 27 || linha[0] == '\n') {
            atual = -1; continue;
        }
        int num = atoi(linha);
        if (num >= 1 && num <= n) atual = num - 1;
    }
    free(blocos); free(texto);
    return 0;
}

int main(int argc, char **argv)
{
    struct opcoes op = {0};
    bool fim_das_opcoes = false;
    int primeiro_arquivo = argc;
    int estado = 0;

    if (argc > 0 && argv[0][0] != '\0')
        programa = argv[0];
    for (int i = 1; i < argc; i++)
        if (igual_ci(argv[i], "-mo") || igual_ci(argv[i], "--oneline")) {
            /* Busca secundaria: archiv -mo -c lista so linhas com -c. */
            manual_oneline(i + 1 < argc ? argv[i + 1] : NULL);
            return 0;
        }
    { int r_b = modo_botschaft(argc, argv); if (r_b >= 0) return r_b; }
    { int r_tora = modo_tora(argc, argv); if (r_tora >= 0) return r_tora; }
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
            case 'c': case 'd': case 's':
                fprintf(stderr, "%s: -%c/--%s da posicao %d precisa vir sozinho, seguido de arquivo e senha%s\n", programa, arg[j], tolower((unsigned char)arg[j]) == 'c' ? "cripto" : tolower((unsigned char)arg[j]) == 's' ? "sypher" : "desypher/decript", i, arg[j] == 'c' || arg[j] == 'C' ? " e dos arquivos" : "");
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

    /* Regra geral: sem -i printa na tela; com -i insere no arquivo
     * e nao printa. -P printa; -iP so insere. */
    if (op.poema && !op.inserir)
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
            fprintf(stderr, "%s: -i/--insert exige o arquivo que recebe "
                    "a insercao (posicao %d)\n", programa, primeiro_arquivo);
            uso(stderr);
            return 2;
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
