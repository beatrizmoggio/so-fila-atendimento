## Gerenciador de Fila de Atendimento — Módulo do Núcleo Linux

Projeto prático da disciplina **BCC5002 — Sistemas Operacionais** (UTFPR — Campus Campo Mourão), implementando um driver de dispositivo de caracteres virtual (`fila de atendimento`) no kernel Linux para emissão, chamada e finalização de senhas de atendimento.

### Equipe
* Beatriz Caroline Moggio (RA: 2251604)
* Isabela Camille Barotto Janguas (RA: 2251779)
* Luiza Batista Basseto (RA: 2251825)

### Estrutura do Projeto
- `fila.c`: Módulo do kernel: fila circular, `/dev/fila`, `/proc/fila`, estatísticas e mutex
- `fila_ioctl.h`: Comandos `ioctl` compartilhados entre o módulo e os programas de usuário
- `teste.c`: Programa de usuário com menu interativo e modo de um comando
- `concorrencia.c`: Teste de concorrência com vários processos pedindo senhas ao mesmo tempo
- `demo.sh`: Demonstração completa no terminal
- `Makefile`: Compila o módulo e os programas de usuário

### Pré-requisitos

Debian/Ubuntu com os cabeçalhos do kernel em execução:
```bash
sudo apt install build-essential linux-headers-$(uname -r)
make
```

### Compilação e Limpeza
Compila o módulo (`fila.ko`) e os programas `teste` e `concorrencia`:
```bash
make
```

Remove os arquivos gerados pela compilação:
``` bash
make clean
```

### Execução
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