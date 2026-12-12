# demonstracao completa do modulo "fila" no terminal

cd "$(dirname "$0")" || exit 1

AUTO=0
[ "$1" = "-a" ] && AUTO=1

# cores
AZ=$'\e[1;36m'; VD=$'\e[1;32m'; AM=$'\e[1;33m'; RS=$'\e[0m'

pausa() {
	if [ $AUTO -eq 1 ]; then
		sleep 2
	else
		read -r -p "${AM}[ENTER para continuar]${RS}" _
	fi
}

titulo() {
	echo
	echo "${AZ}=====================================================${RS}"
	echo "${AZ}  $1${RS}"
	echo "${AZ}=====================================================${RS}"
}

nota() { echo "${AM}# $1${RS}"; }

# mostra o comando e executa
cmd() {
	echo "${VD}\$ $1${RS}"
	eval "$1"
	echo
}

# envia um ioctl cru ao dispositivo, mostrando so o erro
ioctl_raw() {
	python3 -c "import fcntl,sys; fcntl.ioctl(open('/dev/fila','rb'), int(sys.argv[1],0), 0)" "$1" 2>&1 | tail -1
}

# confere se esta tudo compilado
for f in fila.ko teste concorrencia; do
	if [ ! -e "$f" ]; then
		echo "Falta '$f'. Rode 'make' primeiro."
		exit 1
	fi
done

clear
echo "${AZ}Gerenciador de Fila de Atendimento - modulo do nucleo Linux${RS}"
echo "BCC5002 - Sistemas Operacionais - UTFPR"
pausa

titulo "1. Carregando o modulo (insmod)"
cmd "sudo rmmod fila 2>/dev/null; sudo insmod fila.ko"
cmd "lsmod | grep fila"
nota "O /dev/fila e o /proc/fila nasceram com o insmod:"
cmd "ls -l /dev/fila /proc/fila"
cmd "sudo dmesg | tail -n 2"
pausa

titulo "2. Fluxo normal: write() emite senha com nome"
cmd "./teste pegar \"Ana Souza\""
cmd "./teste pegar \"Bruno Lima\""
cmd "./teste nova"
nota "As duas primeiras usam write(); a terceira usa ioctl (senha anonima)."
pausa

titulo "3. read(): estado da fila"
cmd "./teste status"
cmd "./teste tamanho"
pausa

titulo "4. Chamar e finalizar atendimento (ioctl)"
cmd "./teste chamar"
cmd "./teste atual"
cmd "./teste finalizar"
cmd "./teste chamar"
cmd "./teste status"
cmd "./teste finalizar"
pausa

titulo "5. Configuracao pelo /proc"
nota "Leitura do estado e das estatisticas:"
cmd "cat /proc/fila"
nota "Escrita: muda a capacidade pelo /proc."
cmd "echo 3 | sudo tee /proc/fila > /dev/null"
cmd "grep capacidade /proc/fila"
pausa

titulo "6. Tratamento de erros e validacao de parametros"

nota "Fila cheia (capacidade 3, ja ha 1 na fila):"
cmd "./teste nova"
cmd "./teste nova"
cmd "./teste nova"

nota "Nome grande demais (maior que 31 caracteres):"
cmd "./teste pegar \"Nome muito mais longo do que o limite de trinta e dois caracteres\""

nota "Nome vazio:"
cmd "printf '    ' > /dev/fila"

nota "Capacidade invalida (0, 1001, -5 e menor que a fila atual):"
cmd "./teste capacidade 0"
cmd "./teste capacidade 1001"
cmd "./teste capacidade -5"
cmd "./teste capacidade 1"

nota "Finalizar sem ninguem em atendimento / chamar com alguem em atendimento:"
cmd "./teste finalizar"
cmd "./teste chamar"
cmd "./teste chamar"

nota "ioctl desconhecido e ponteiro invalido (NULL):"
cmd "ioctl_raw 0x4663"
cmd "ioctl_raw 0x40044605"

nota "Valores invalidos escritos no /proc:"
cmd "echo abc | sudo tee /proc/fila > /dev/null"
cmd "echo 0 | sudo tee /proc/fila > /dev/null"
cmd "echo 99999999999999 | sudo tee /proc/fila > /dev/null"
pausa

titulo "7. Estatisticas de utilizacao"
cmd "cat /proc/fila"
nota "Repare em 'rejeit. (cheia)' e 'operacoes c/ erro'."
pausa

titulo "8. Concorrencia COM mutex (10 processos x 50 senhas)"
cmd "sudo rmmod fila; sudo insmod fila.ko"
cmd "./concorrencia 10 50"
pausa

titulo "9. Concorrencia SEM mutex (usar_mutex=0): condicao de corrida"
cmd "sudo rmmod fila; sudo insmod fila.ko usar_mutex=0"
cmd "./concorrencia 10 50"
nota "Senhas repetidas: dois processos leram o mesmo prox_senha antes de gravar."
pausa

titulo "10. Descarregando o modulo (rmmod): liberacao dos recursos"
cmd "sudo rmmod fila"
cmd "ls /dev/fila /proc/fila 2>&1"
cmd "lsmod | grep fila || echo 'modulo nao esta mais carregado'"
cmd "sudo dmesg | tail -n 2"

echo "${VD}Fim da demonstracao.${RS}"