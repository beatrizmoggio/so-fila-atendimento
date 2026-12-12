# Gerenciador de Fila de Atendimento — Módulo do Núcleo Linux

Projeto prático da disciplina **BCC5002 — Sistemas Operacionais** (UTFPR — Campus Campo Mourão), implementando um driver de dispositivo de caracteres virtual (`fila de atendimento`) no kernel Linux para emissão, chamada e finalização de senhas de atendimento.

## Equipe
* Beatriz Caroline Moggio (RA: 2251604)
* Isabela Camille Barotto Janguas (RA: 2251779)
* Luiza Batista Basseto (RA: 2251825)

## Estrutura do projeto
 
| Arquivo | Descrição |
|---|---|
| `fila.c` | Módulo do kernel: fila circular, `/dev/fila`, `/proc/fila`, estatísticas e `mutex` |
| `fila_ioctl.h` | Comandos `ioctl`, compartilhados entre o módulo e os programas de usuário |
| `teste.c` | Programa de usuário com menu interativo e modo de comando único |
| `concorrencia.c` | Teste de concorrência: vários processos pedindo senhas ao mesmo tempo |
| `demo.sh` | Demonstração completa no terminal |
| `Makefile` | Compila o módulo e os programas de usuário |

## Pré-requisitos

Debian/Ubuntu com os cabeçalhos do kernel em execução:
```bash
sudo apt install build-essential linux-headers-$(uname -r)
make
```

## Compilação e Limpeza
Compila o módulo (`fila.ko`) e os programas `teste` e `concorrencia`:
```bash
make
```

Remove os arquivos gerados pela compilação:
``` bash
make clean
```

# Execução
Carregar o módulo:
```bash
sudo insmod fila.ko
```

Conferir que o dispositivo foi criado:
```bash
ls -l /dev/fila
```

Usar o programa de teste, no menu interativo:
```bash
./teste
```

Também é possível executar um comando só. Opções: 
`pegar`, `nova`, `status`, `chamar`, `finalizar`, `tamanho`, `atual`, `capacidade`

```bash
./teste chamar
```

Ver o estado da fila e as estatísticas:
```bash
cat /proc/fila
```

Alterar pelo `/proc`. Opções:
Um número muda a capacidade. `reset` zera as estatísticas. `zerar` reinicia a fila.

```bash
echo 20 | sudo tee /proc/fila
```

Rodar a demonstração completa:
```bash
./demo.sh
```

Ver as mensagens do módulo:
```bash
sudo dmesg | tail
```

Descarregar o módulo:
```bash
sudo rmmod fila
``

## Programa de teste (`./teste`)
 
Sem argumentos, abre um menu interativo. Com argumentos, executa um comando só:
 
| Comando | O que faz | Mecanismo |
|---|---|---|
| `pegar "Nome"` | emite senha com nome | `write()` |
| `nova` | emite senha anônima | `ioctl` |
| `status` | lista a situação da fila | `read()` |
| `chamar` | chama o próximo cliente | `ioctl` |
| `finalizar` | encerra o atendimento atual | `ioctl` |
| `tamanho` | mostra quantos aguardam | `ioctl` |
| `atual` | mostra a senha em atendimento | `ioctl` |
| `capacidade N` | define a capacidade (1 a 1000) | `ioctl` |
 
```bash
./teste pegar "Ana"
./teste chamar
./teste finalizar
```


## Teste de concorrência
 
`./concorrencia P N` cria `P` processos que pedem `N` senhas cada, todos ao mesmo tempo, e verifica se há senhas repetidas e se o tamanho final da fila está correto.
 
```bash
# com mutex (padrão): resultado esperado OK
sudo insmod fila.ko
./concorrencia 10 50
sudo rmmod fila
 
# sem mutex: a condição de corrida aparece (senhas repetidas)
sudo insmod fila.ko usar_mutex=0
./concorrencia 10 50
sudo rmmod fila
```
 
O parâmetro `usar_mutex` é somente leitura depois do carregamento e pode ser consultado em `/sys/module/fila/parameters/usar_mutex`. Sem o mutex, o número de repetições varia a cada execução.
 
## Demonstração completa
 
Executa tudo em sequência: carga do módulo, fluxo normal, `/proc`, casos de erro, estatísticas, concorrência com e sem mutex e remoção do módulo. Pede a senha do `sudo`.
 
```bash
./demo.sh        # interativo: ENTER avança cada passo
./demo.sh -a     # automático: pausa de 2 s entre os passos
```
 
Requer `make` executado antes.
 
## Códigos de erro
 
| Código | Quando ocorre |
|---|---|
| `-EINVAL` | nome vazio ou com 32 caracteres ou mais; capacidade fora de 1 a 1000 ou menor que a fila atual; finalizar sem atendimento em curso |
| `-ENOSPC` | emitir senha com a fila cheia |
| `-EBUSY` | chamar com um atendimento em andamento |
| `-EAGAIN` | chamar com a fila vazia |
| `-ENOTTY` | comando `ioctl` desconhecido |
| `-EFAULT` | ponteiro de usuário inválido |
| `-ERANGE` | número fora do intervalo de inteiro escrito em `/proc/fila` |