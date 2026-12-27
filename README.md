# Archiv

`archiv` é uma implementação do utilitário `touch` escrita em C, em [`archiv.c`](archiv.c), com as letras da Torá embutidas em [`tora.h`](tora.h) (gerado por [`tools/gerar_tora.py`](tools/gerar_tora.py)).

Por padrão, ele cria arquivos vazios, se ainda não existirem, e atualiza os horários de acesso e de modificação de arquivos existentes. Além do touch, ele tem um modo de união de arquivos, um poema que pode ser impresso ou inserido em arquivos e uma página de manual embutida.

## Compilação

É preciso um compilador C e um sistema compatível com POSIX (Linux, macOS etc.), pois o programa usa `utimensat`.

```sh
cc -std=c11 -Wall -Wextra -O2 -o archiv archiv.c
```

## Manual

```sh
./archiv --man   # ou: ./archiv -m
```

`--man`/`-m` (também `--manual`, `-h` e `--help`) mostra a página de manual completa do programa, documentando todas as flags: o touch padrão, `-u`/`--union`, `-i`/`--insert`, `-P`/`--Poem` e `-iP`, além das demais opções, exemplos e códigos de saída.

> **Atenção:** `-m` é o manual. Para alterar só o horário de modificação no modo touch, use `--modification-only`.

## Uso

```text
archiv [OPÇÕES] ARQUIVO...                    (touch, o padrão)
archiv -u|--union PRIMEIRO SEGUNDO [TERCEIRO...]
archiv -c|--cripto NOME.zip SENHA ARQUIVO...
archiv -d|--decript ARQUIVO.zip SENHA
archiv -i|--insert ARQUIVO...
archiv -P|--Poem [ARQUIVO...]
archiv -iP [ARQUIVO...]
archiv -t|--tora SKIP [--all] [SAIDA]
archiv -m|--man
```

As opções vêm antes dos nomes de arquivos; nomes que começam com hífen vêm depois de `--`. As opções curtas podem ser combinadas, como em `-iP` ou `--no-create -u`. Todas as flags têm forma longa, e as formas longas funcionam: `--union`, `--insert`, `--Poem`, `--man`, `--touch`, `--access-only`, `--modification-only`, `--no-create`, `--reference`, `--time` e `--version`.

### Touch (o padrão)

```sh
# Cria nota.txt, se não existir; se existir, atualiza seus horários
./archiv nota.txt

# Vários arquivos de uma vez (também: ./archiv --touch a.txt b.txt)
./archiv a.txt b.txt c.txt

# Apenas o horário de acesso / apenas o de modificação
./archiv -a nota.txt              # ou --access-only
./archiv --modification-only nota.txt

# Não cria o arquivo, caso ele não exista
./archiv --no-create talvez.txt            # ou --no-create

# Copia os horários de um arquivo de referência
./archiv -r original.txt copia.txt
./archiv --reference=original.txt copia.txt

# Usa uma data e hora específicas: [[CC]AA]MMDDhhmm[.ss]
./archiv -t 202612252041 nota.txt
./archiv --time=202612252041 nota.txt
```

### Instalar (curl)

```sh
curl -fsSL https://raw.githubusercontent.com/lehrerNelson/Archiv/main/install.sh | sh
```

Baixa, compila e instala em `/usr/local/bin/archiv`, para chamar
`archiv` de qualquer pasta.

### Cipher na tela ou nos arquivos

Regra geral: sem `-i` printa na tela; com `-i` insere no arquivo.

```sh
./archiv -c texto.txt        # printa cifrado (base64) + chave primaria, sem criar arquivo
./archiv -ic texto.txt       # insere em texto.txt.cipher + texto.txt.key (seed, sem zip)
./archiv -icz texto.txt      # com -z: zipado e cifrado
./archiv -d texto.txt.cipher texto.txt.key  # decifra de volta
./archiv -c texto.txt senha  # printa na tela cifrado com a senha
```

### Torá com `-t`/`--tora`

```sh
# Só as letras puladas, lado a lado (máx. 30 letras por linha, justificado, sem nikud), destacadas no terminal
./archiv -t 50
./archiv --tora 50
# SKIP negativo começa na última letra e volta; SAIDA opcional grava
# grava em arquivo (sem cores) e não imprime o texto no terminal
./archiv --tora=-50 tora.txt
# --all imprime todas as letras, destacando uma a cada SKIP
./archiv --tora 50 --all
# -i/--insert insere no fim do arquivo (como >>), sem apagar o que existe
./archiv -it 50 texto.txt
./archiv --insert --tora 50 texto.txt
```

As letras da Torá (Gênesis a Deuteronômio, texto do Westminster Leningrad Codex, sem cantilação, espaços ou pontuação: 304.850 letras exibidas só como consoantes, sem nikud, como no rolo original — o salto (ELS) conta somente as letras) ficam embutidas no programa, em `tora.h`. A saída tem linhas de `|SKIP|` letras quando isso cabe no terminal, de modo que as letras destacadas (em cores ANSI, só no terminal) formam uma coluna; redirecionada ou gravada em `SAIDA`, a saída sai sem cores. No terminal, uma única barra de progresso estática atualiza no mesmo lugar de 0 a 100% (sem Enter repetido; um único Enter ao fim) e depois todos os caracteres saem de uma vez, cada linha em ordem visual da direita para a esquerda (em arquivo ou redirecionado, ordem lógica, sem controles). Com arquivo de saída, o texto não é impresso no terminal, só a barra.

### União com `-u` / `--union`

```sh
./archiv -u primeiro.txt segundo.txt
./archiv --union primeiro.txt segundo.txt terceiro.txt quarto.txt
```

O conteúdo de `segundo.txt`, `terceiro.txt` etc. é acrescentado, nessa ordem, ao fim de `primeiro.txt`, e cada conteúdo acrescentado começa em uma nova linha: se o que já está no arquivo não terminar com quebra de linha, uma é inserida antes do conteúdo acrescentado (também entre arquivos sucessivos); se já terminar, nenhuma linha em branco é criada. Arquivos vazios não inserem nada. O conteúdo que `primeiro.txt` já tinha permanece no topo, intacto, e os demais arquivos não são alterados. Por exemplo, se `primeiro.txt` contém `um`, `segundo.txt` contém `dois` e `terceiro.txt` contém `três` (cada um com sua quebra de linha), depois de `./archiv -u primeiro.txt segundo.txt terceiro.txt` o `primeiro.txt` passa a conter:

```text
um
dois
três
```

Se `primeiro.txt` ainda não existir, ele é criado (salvo com `--no-create`, que faz o programa recusar a união). É preciso informar pelo menos dois arquivos. Listar o próprio `primeiro.txt` entre os arquivos a acrescentar é recusado, para o arquivo não crescer sem fim; os outros arquivos da lista ainda são acrescentados.

### O poema: `-P` / `--Poem`, `-i` / `--insert` e `-iP`

O poema é **“Via Láctea”**, o soneto de Olavo Bilac (1865–1918, obra em domínio público) que termina com o conselho de amar para entender as estrelas.

```sh
# Imprime o poema e termina
./archiv -P          # ou: ./archiv --Poem   (também --poem)

# Insere o poema no início de nota.txt, antes do conteúdo que ela já tinha
./archiv -i nota.txt        # ou: ./archiv --insert nota.txt

# Imprime o poema e também o insere no início de nota.txt
./archiv -iP nota.txt       # equivale a: ./archiv --insert --Poem nota.txt

# Sem arquivos, -iP apenas imprime o poema
./archiv -iP
```

Na inserção, o poema vem primeiro, seguido de uma linha em branco e do conteúdo anterior do arquivo. Arquivos inexistentes são criados contendo só o poema, salvo com `--no-create`, que os ignora. Sem arquivos, `-i`/`--insert` apenas imprime o poema. Com arquivos e sem `-i` nem `-u`, `-P`/`--Poem` imprime o poema e faz o touch dos arquivos. `-u`/`--union` e `-i`/`--insert` não podem ser combinados.

### Criptografia: `-c` / `--cripto` e `-d` / `--decript`

```sh
# Cria segredo.zip com os arquivos nomeados, criptografado com ZipCrypto.
./archiv -c segredo.zip minha-senha a.txt pasta/b.bin
# ou: ./archiv --cripto segredo.zip minha-senha a.txt pasta/b.bin

# Descriptografa e extrai segredo.zip na pasta atual.
./archiv -d segredo.zip minha-senha
# ou: ./archiv --decript segredo.zip minha-senha
```

O ZipCrypto tradicional (e o CRC32 e a descompressão DEFLATE usados na
leitura) é implementado do zero, em C puro, no próprio `archiv.c`, sem
bibliotecas de zip. A extração confere o CRC de cada arquivo e recusa
senha errada sem extrair nada; também abre zips criptografados com
DEFLATE feitos por outras ferramentas.

> **Aviso: se perder a senha, o arquivo se perdera, nao ha recuperacao.**

As flags não distinguem maiúsculas de minúsculas: `-C`, `--CRIPTO`, `-D`,
`--DECRIPT`, `-IP`, `--INSERT`, `--POEM` e `--MAN` também funcionam.
Erros de uso dizem o que falta e em que posição era esperado, por
exemplo: `falta a senha depois de -c/--cripto e de x.zip: esperada na
posicao 3`.

### Cipher e zip: `-c` / `--cipher`, `-z` / `--zip`, `-d` / `--decipher`

```sh
./archiv -c arquivo senha        # cria arquivo.zip cifrado (senha de 6 caracteres alfanumericos)
./archiv --cipher arquivo senha  # idem
./archiv -c arquivo              # sem senha: o conteudo e a seed, sai arquivo.zip
                                 # cifrado e a chave-senha vai em arquivo.key
./archiv -z arquivo              # cria arquivo.zip sem cifra
./archiv --zip arquivo           # idem
./archiv -cz arquivo [senha]     # cifra e zipa (tambem -c -z, --cipher --zip, -zc)
./archiv -d arquivo.zip senha    # decifra e extrai na pasta atual
./archiv --decipher arquivo.zip arquivo.key
./archiv -d arquivo.zip          # extrai zip sem cifra
```

A saida nunca sobrescreve um `.zip` ou `.key` existente. No terminal, `-c` sem
senha pede a senha mascarada; Enter vazio usa a seed do conteudo e entrega a
chave no `.key`. Guarde o `.key` separado do `.zip`: quem tiver os dois decifra
sem senha.

### Combos: vários documentos num só zip cifrado (`-ic`, `-u ... cipher`, `-icuz`)

```sh
./archiv -ic arquivo1 arquivo2... [senha]
./archiv --cipher --include arquivo1 arquivo2... [senha]
./archiv -u arquivo1 arquivo2... cipher [senha]
./archiv -icuz arquivo1 arquivo2... [senha]
./archiv --include --cipher --union --zip arquivo1 arquivo2... [senha]
```

- `-ic` / `--cipher --include` (e `--include` sozinho): **inclui** cada documento como entrada própria de um único zip cifrado — para guardar vários documentos juntos sem misturar os conteúdos.
- `-u arquivo1 arquivo2... cipher [senha]` (também `-uc`, `--union --cipher`): **une** os conteúdos num documento só (nome do primeiro, mesma regra da nova linha do `-u`) dentro do zip cifrado — para entregar um documento único já cifrado, sem alterar os originais (ao contrário do `-u` sozinho, que escreve no primeiro arquivo).
- `-icuz` / `--include --cipher --union --zip`: as quatro flags juntas — inclui os documentos, une os conteúdos, cifra e empacota em zip; o resultado é o documento unido cifrado, como no `-u ... cipher`. O `-z`/`--zip` pode entrar em qualquer combo (`-iz`, `-uz`, `-cz` com vários arquivos...), porque a saída é sempre um zip.
- Saída: `primeiro.zip` (ex.: `a.txt` → `a.txt.zip`); se o primeiro operando já terminar em `.zip` e houver pelo menos dois documentos depois dele, ele é o nome da saída (`./archiv -ic pacote.zip a.txt b.txt Abc123`). Nunca sobrescreve `.zip`/`.key` existente e nunca altera os originais.
- Senha: 6 caracteres alfanuméricos, como último operando — desde que ele não seja um arquivo existente (assim, `./archiv -ic a.txt b.txt` não confunde `b.txt` com senha) — ou logo depois da palavra `cipher`. Sem senha, no terminal o programa pede a senha mascarada (Enter vazio usa a seed do conteúdo e entrega o `.key`); fora do terminal, usa seed + `.key`, como no `-c` sem senha. Decifre com `./archiv -d primeiro.zip senha` ou com o `.key`.
- `-z` sozinho com vários arquivos e sem senha continua zip comum (sem cifra); com senha no fim, vira zip cifrado. É preciso pelo menos dois documentos nos combos; para um só, use `-c arquivo senha`.

### Cipher no proprio lugar (legado: sypher e desypher): `-s` / `--sypher` e `-d` / `--desypher`

```sh
# Cifra segredo.txt no próprio lugar (o nome não muda).
./archiv -s segredo.txt Abc123
./archiv --sypher segredo.txt Abc123
# Decifra, com barra de progresso até 100%.
./archiv -d segredo.txt Abc123
./archiv --desypher segredo.txt Abc123
# Ou decifra com o documento de chave no lugar da senha:
./archiv -d segredo.txt segredo.key
./archiv --desypher arquivo.zip arquivo.key
```

A senha precisa ter **exatamente 6 caracteres alfanuméricos** (letras e
números). Sem senha no sypher (`./archiv -s segredo.txt`), o programa
gera uma chave aleatória e a entrega no documento `.key` (decifre com
`./archiv -d segredo.txt segredo.key`). Senha com outro tamanho, ou com caractere não
alfanumérico — asterisco `*` incluído — é recusada com erro claro, sem
crash e sem alterar o arquivo. As flags não distinguem maiúsculas de
minúsculas (`-S`, `--SYPHER`, `-D`, `--DESYPHER` funcionam). Senha errada
também não altera o arquivo (o CRC confere antes de gravar). `-d` num
`.zip` continua sendo o decript acima; `--decript` idem.

Tentativas erradas de desypher são contadas num arquivo de estado local
(`$XDG_STATE_HOME/archiv/sypher-state` ou
`~/.local/state/archiv/sypher-state`; `ARCHIV_SYPHER_STATE` muda o
caminho): a cada 3 erros (3, 6, 9) há **pausa de 5 minutos** e, com
**10 erros, bloqueio de 24 horas** para aquele arquivo. Acertar apaga o
registro. Durante a pausa de 5 minutos, tentar decifrar mostra no
terminal uma ampulheta/relógio **verde animado** contando o tempo
restante (`MM:SS`) até zerar; então a tentativa segue (Ctrl+C cancela
a espera). O bloqueio de 24 horas não anima: apenas mostra o tempo
restante e sai. Aviso honesto: é uma trava local, não proteção absoluta —
copiar o arquivo cifrado para outro caminho ou máquina, apagar o
arquivo de estado ou adiantar o relógio do sistema contorna a pausa e
o bloqueio.

#### Modo seed (convergente): `--sypher-seed` ou `--seed`

```sh
./archiv --sypher-seed segredo.txt Abc123
./archiv -s segredo.txt Abc123 --seed --renomear
./archiv -d archiv_26122026.archiv.zip Abc123
```

No modo seed, o próprio conteúdo do arquivo é a semente: a chave
combina a senha de 6 caracteres com um resumo do conteúdo.
**Risco (estilo convergente):** é determinístico — conteúdo igual com
a mesma senha gera a mesma cifra, o que vaza igualdade entre arquivos,
e quem tiver a seed pode confirmar um conteúdo adivinhado. Não use
para conteúdo previsível.

Todo sypher entrega um **documento de chave `.key`** com o mesmo
nome-base, contendo a chave completa; no modo seed, a seed também não
fica no arquivo cifrado e vai nesse documento. Ele é entregue num **documento de
chave com o mesmo nome-base e extensão `.key`** (`segredo.txt` →
`segredo.key`; `archiv_DDMMYYYY.archiv.zip` →
`archiv_DDMMYYYY.archiv.key`), contendo a seed e informações da chave
(a senha não vai nele), com permissões `0600` e sem sobrescrever um
`.key` existente. Sem o `.key`, o desypher seed não decifra;
`--key=outro.key` indica outro caminho. **Guarde o `.key` separado do
zip/arquivo cifrado**: juntos, eles facilitam o ataque.

No modo seed, o programa **oferece renomear a saída para
`archiv_DDMMYYYY.archiv.zip`** (data de hoje; `--renomear` aceita sem
perguntar e `--sem-renomear` recusa). Aviso: esse nome **revela a data
e pode dar pista sobre o conteúdo a um atacante**.

Sem senha no terminal, o sypher/desypher pede a senha num **campo
mascarado abaixo do rótulo**, exatamente `[      ]` (seis espaços),
preenchendo um asterisco por caractere digitado até `[******]`, com
limite de 6 caracteres, eco desligado e Backspace apagando (POSIX e
Windows). Ex.: `./archiv -s segredo.txt
--prompt-senha` ou `./archiv -d segredo.txt --senha-mascarada`. No
sypher, Enter vazio gera a chave no `.key`.

## Opções

| Opção | Efeito |
| --- | --- |
| `-u`, `--union` | União: acrescenta o conteúdo do segundo arquivo em diante ao fim do primeiro, na ordem dada, cada um começando em nova linha (quebra inserida só se necessária, sem linha em branco extra). O conteúdo original do primeiro fica no topo, intacto; os demais arquivos não são alterados. Exige pelo menos dois arquivos. |
| `-i`, `--insert` | Insere “Via Láctea”, de Olavo Bilac, no início de cada arquivo nomeado, antes do conteúdo anterior. Sem arquivos, apenas imprime o poema. |
| `-P`, `--Poem`, `--poem` | Imprime “Via Láctea”. Com arquivos e sem `-i` nem `-u`, imprime o poema e faz o touch dos arquivos. |
| `-iP` | Imprime o poema e, havendo arquivos, insere-o no início de cada um. Sem arquivos, apenas imprime o poema. Equivale a `--insert --Poem`. |
| `-m`, `--man`, `--manual`, `-h`, `--help` | Mostra a página de manual completa e termina. |
| `-c`, `--cripto nome.zip senha arquivo...` | Cria `nome.zip` criptografado com ZipCrypto. **Aviso: se perder a senha, o arquivo se perdera, nao ha recuperacao.** |
| `-d`, `--decript arquivo.zip senha` | Descriptografa e extrai `arquivo.zip` na pasta atual, conferindo o CRC. |
| `-s, --sypher arquivo senha` | Cifra `arquivo` no próprio lugar; senha de exatamente 6 caracteres alfanuméricos (asterisco e outros não alfanuméricos são recusados). |
| `-d, --desypher arquivo senha` | Decifra arquivo cifrado com sypher, com barra de progresso até 100%; 3 erros = pausa de 5 min, 10 erros = bloqueio de 24 h (estado local, contornável copiando o arquivo ou adiantando o relógio). |
| `--sypher-seed arquivo senha`, `--seed` | Modo seed convergente: o conteúdo é a semente da chave; entrega documento `.key` com a seed (guardar separado do zip) e oferece renomear para `archiv_DDMMYYYY.archiv.zip` (o nome revela a data/pista do conteúdo). `--renomear`/`--sem-renomear`, `--key=arquivo.key`. |
| `--touch` | Modo touch explícito; é o comportamento padrão. |
| `-a`, `--access-only` | No modo touch, altera apenas o horário de acesso. |
| `--modification-only` | No modo touch, altera apenas o horário de modificação. |
| `--no-create` | Não cria arquivo algum. No touch e na inserção, arquivos inexistentes são ignorados; na união, se o primeiro não existir, a união é recusada. |
| `-r ARQUIVO`, `--reference=ARQUIVO`, `--reference ARQUIVO` | No modo touch, usa os horários de acesso e modificação de `ARQUIVO` como referência. |
| `-t STAMP`, `--time=STAMP`, `--time STAMP` | No modo touch, usa `[[CC]AA]MMDDhhmm[.ss]` (hora local) em vez do instante atual. Anos de dois dígitos de 69 a 99 são lidos como 19xx; de 00 a 68, como 20xx. |
| `--version` | Mostra a versão e termina. |
| `--` | Encerra a leitura de opções; o restante são nomes de arquivos. |

As opções `-r` e `-t` aceitam o valor colado ou separado: `-t202612252041` ou `-t 202612252041`; nas formas longas, `--time=202612252041` ou `--time 202612252041`.

## Comportamento

- Arquivos novos são criados vazios, com as permissões usuais (`0666` antes da `umask`); na inserção, são criados já com o poema.
- No modo touch, o conteúdo de arquivos existentes nunca é alterado; só os horários mudam. Sem `--access-only` nem `--modification-only`, os dois horários são atualizados.
- No modo `-u`/`--union`, cada conteúdo acrescentado começa em uma nova linha: uma quebra de linha é inserida antes dele apenas se o destino (ou a fonte anterior) não terminar com uma; sem linha em branco extra e sem nada para arquivos vazios.
- Se algo falhar em um arquivo, o erro é mostrado, os demais arquivos ainda são processados e o programa termina com código de saída diferente de zero (`1` para erros de arquivo, `2` para uso incorreto, como opção desconhecida ou `-u` com menos de dois arquivos).

## O poema

```sh
$ ./archiv --Poem
Via Lactea
Olavo Bilac

Ora (direis) ouvir estrelas! Certo
Perdeste o senso! E eu vos direi, no entanto,
...
```

> “Amai para entendê-las! / Pois só quem ama pode ter ouvido / Capaz de ouvir e de entender estrelas.”

## Licença

MIT — Copyright (c) 2026 Nelson. Veja [LICENSE](LICENSE).



## Biblioteca: libarchiv

`make lib` gera `libarchiv.a` e `libarchiv.so` a partir de `libarchiv.c`,
expondo em `libarchiv.h` a API cipher/decipher convergente por seed
(mesmo modelo do `--sypher-seed`): a seed deriva do conteudo, nao vai na
cifra e deve ser guardada separada, como o `.key`.

```c
#include "libarchiv.h"
uint8_t seed[ARCHIV_SEED_SIZE], cipher[256], plain[256];
size_t clen, plen;
archiv_cipher("Abc123", msg, len, cipher, sizeof cipher, &clen, seed);
archiv_decipher("Abc123", seed, cipher, clen, plain, sizeof plain, &plen);
```

`make example` compila `examples/libarchiv_example.c` (ligacao estatica);
`make test-lib` compila e roda `tests/test_libarchiv.c` contra a `.so`.
Para usar: `cc -I. prog.c -L. -larchiv`. `make install` instala tambem
`libarchiv.a`, `libarchiv.so` e `libarchiv.h`.
