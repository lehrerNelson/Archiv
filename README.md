# Archiv

`archiv` é uma implementação do utilitário `touch` escrita em C, em um único arquivo: [`archiv.c`](archiv.c).

Ele cria arquivos vazios, se ainda não existirem, e atualiza os horários de acesso e de modificação de arquivos existentes — por padrão, para o instante atual.

E tem um desvio poético: a flag `-iP` imprime **“Via Láctea”**, o soneto de Olavo Bilac (1865–1918, obra em domínio público) que termina com o conselho de amar para entender as estrelas.

## Compilação

É preciso um compilador C e um sistema compatível com POSIX (Linux, macOS etc.), pois o programa usa `utimensat`.

```sh
cc -std=c11 -Wall -Wextra -O2 -o archiv archiv.c
```

## Uso

```text
archiv [OPÇÕES] ARQUIVO...
archiv -iP
```

### Exemplos

```sh
# Cria nota.txt, se não existir; se existir, atualiza seus horários
./archiv nota.txt

# Vários arquivos de uma vez
./archiv a.txt b.txt c.txt

# Apenas o horário de acesso / apenas o de modificação
./archiv -a nota.txt
./archiv -m nota.txt

# Não cria o arquivo, caso ele não exista
./archiv -c talvez.txt

# Copia os horários de um arquivo de referência
./archiv -r original.txt copia.txt

# Usa uma data e hora específicas: [[CC]AA]MMDDhhmm[.ss]
./archiv -t 202612252041 nota.txt
./archiv -t 12252041.30 nota.txt

# Imprime o poema e termina (sem tocar em arquivo algum)
./archiv -iP

# Com arquivos, imprime o poema e também atualiza os arquivos
./archiv -iP nota.txt

# Nomes que começam com hífen vêm depois de --
./archiv -- -arquivo-estranho.txt
```

## Opções

| Opção | Efeito |
| --- | --- |
| `-a` | Altera apenas o horário de acesso. |
| `-c`, `--no-create` | Não cria arquivo algum; arquivos inexistentes são ignorados. |
| `-m` | Altera apenas o horário de modificação. |
| `-r ARQUIVO` | Usa os horários de acesso e modificação de `ARQUIVO` como referência. |
| `-t STAMP` | Usa `[[CC]AA]MMDDhhmm[.ss]` (hora local) em vez do instante atual. Anos de dois dígitos de 69 a 99 são lidos como 19xx; de 00 a 68, como 20xx. |
| `-iP`, `--poem` | Imprime “Via Láctea”, de Olavo Bilac. Sem arquivos, imprime o poema e termina; com arquivos, imprime o poema e atualiza os arquivos. |
| `-h`, `--help` | Mostra a ajuda e termina. |
| `--version` | Mostra a versão e termina. |
| `--` | Encerra a leitura de opções; o restante são nomes de arquivos. |

As opções curtas podem ser combinadas, como em `-am` ou no próprio `-iP`. As opções `-r` e `-t` aceitam o valor colado ou separado: `-t202612252041` ou `-t 202612252041`.

## Comportamento

- Arquivos novos são criados vazios, com as permissões usuais (`0666` antes da `umask`).
- O conteúdo de arquivos existentes nunca é alterado; só os horários mudam.
- Sem `-a` nem `-m`, os dois horários são atualizados. Com `-a` e `-m` juntos, também.
- Se algo falhar em um arquivo, o erro é mostrado, os demais arquivos ainda são processados e o programa termina com código de saída diferente de zero (`1` para erros de arquivo, `2` para uso incorreto).

## O poema

```sh
$ ./archiv -iP
Via Lactea
Olavo Bilac

Ora (direis) ouvir estrelas! Certo
Perdeste o senso! E eu vos direi, no entanto,
...
```

> “Amai para entendê-las! / Pois só quem ama pode ter ouvido / Capaz de ouvir e de entender estrelas.”
