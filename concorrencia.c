// teste de concorrencia do /dev/fila
//      - cria N processos (fork) que pedem M senhas cada um, todos ao mesmo tempo
//      - no fim confere se TODAS as senhas sao unicas (sem repeticao)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include "fila_ioctl.h"

#define MAX_TOTAL 1000  // mesmo limite de capacidade do modulo

// cada processo filho executa 
static void filho(int pipe_sinal, int pipe_resultado, int qtd_senhas){
	int fd, i, senha;
	char c;

	fd = open("/dev/fila", O_RDWR);
	if (fd < 0){
		perror("filho: open");
		_exit(1);
	}

	// pai fecha a parte de escrita e todos recebem EOF juntos
	read(pipe_sinal, &c, 1);
	close(pipe_sinal);

	for (i = 0; i < qtd_senhas; i++){
		senha = 0;
		if (ioctl(fd, FILA_NOVA_SENHA, &senha) < 0){
			perror("filho: NOVA_SENHA");
			_exit(2);
		}

		// escreve 4 bytes no pipe (atomica)
		if (write(pipe_resultado, &senha, sizeof(senha)) != sizeof(senha)) _exit(3);
	}

	close(fd);
	close(pipe_resultado);
	_exit(0);
}

// le o parametro usar_mutex do modulo: 1 = com mutex, 0 = sem, -1 = nao conseguiu ler
static int ler_usar_mutex(void){
	char c = 0;
	int fd = open("/sys/module/fila/parameters/usar_mutex", O_RDONLY);

	if (fd < 0) return -1;
	if (read(fd, &c, 1) != 1) c = 0;
	close(fd);
	return (c == 'Y' || c == '1') ? 1 : (c == 'N' || c == '0') ? 0 : -1;
}

int main(int argc, char *argv[]){
	int nprocs = 10, por_proc = 50;
	int sinal[2], resultado[2];
	int fd, i, total, tamanho_ini = 0, tamanho_fim = 0, cap;
	int recebidas = 0, distintas = 0, repetidas = 0;
	int minimo = 0, maximo = 0, valor, modo;
	static int senhas[MAX_TOTAL];
	static int vistas[MAX_TOTAL];
	int falhas = 0, status;

	if (argc >= 2) nprocs = atoi(argv[1]);
	if (argc >= 3) por_proc = atoi(argv[2]);
	total = nprocs * por_proc;

	if (nprocs < 1 || por_proc < 1 || total > MAX_TOTAL){
		fprintf(stderr, "Erro no comando");
		return 1;
	}

	fd = open("/dev/fila", O_RDWR);
	if (fd < 0){
		perror("open /dev/fila");
		return 1;
	}

	// a fila precisa estar vazia para a contagem fazer sentido
	if (ioctl(fd, FILA_GET_TAMANHO, &tamanho_ini) < 0){
		perror("GET_TAMANHO");
		return 1;
	}

	if (tamanho_ini != 0){
		fprintf(stderr, "A fila nao esta vazia (%d). Rode: echo zerar | sudo tee /proc/fila\n", tamanho_ini);
		return 1;
	}

	cap = total;
	if (ioctl(fd, FILA_SET_CAPACIDADE, &cap) < 0){
		perror("SET_CAPACIDADE");
		return 1;
	}

	modo = ler_usar_mutex();
	printf("\n=========== Teste de concorrencia ===========\n");
	printf("> modulo com mutex : %s\n", modo == 1 ? "SIM" : modo == 0 ? "NAO (sem protecao)" : "desconhecido");
	printf("> processos        : %d\n", nprocs);
	printf("> senhas/processo  : %d\n", por_proc);
	printf("> total esperado   : %d\n\n", total);

	if (pipe(sinal) < 0 || pipe(resultado) < 0){
		perror("pipe");
		return 1;
	}

	// cria os filhos (todos ficam esperando o inicio)
	for (i = 0; i < nprocs; i++){
		pid_t pid = fork();

		if (pid < 0){
			perror("fork");
			return 1;
		}

		if (pid == 0){
			close(sinal[1]);
			close(resultado[0]);
			close(fd);
			filho(sinal[0], resultado[1], por_proc);
		}
	}

	close(sinal[0]);
	close(resultado[1]);
	close(sinal[1]);  // inicio, aqui todos os filhos recebem EOF e comecam juntos

	// recebe as senhas ate todos os filhos fecharem o pipe
	while (recebidas < MAX_TOTAL && read(resultado[0], &valor, sizeof(valor)) == sizeof(valor)){
		senhas[recebidas++] = valor;
	}

	close(resultado[0]);
	for (i = 0; i < nprocs; i++) if (wait(&status) > 0 && (!WIFEXITED(status) || WEXITSTATUS(status) != 0)) falhas++;

	// analise
	if (recebidas > 0){
		minimo = maximo = senhas[0];
		for (i = 1; i < recebidas; i++){
			if (senhas[i] < minimo) minimo = senhas[i];
			if (senhas[i] > maximo) maximo = senhas[i];
		}
	}

	for (i = 0; i < recebidas; i++){
		int pos = senhas[i] - minimo;
		if (pos >= 0 && pos < MAX_TOTAL) vistas[pos]++;
	}

	for (i = 0; i < MAX_TOTAL; i++) if (vistas[i] > 0) distintas++;
	repetidas = recebidas - distintas;
	ioctl(fd, FILA_GET_TAMANHO, &tamanho_fim);

	printf("> senhas recebidas : %d\n", recebidas);
	printf("> senhas distintas : %d\n", distintas);
	printf("> senhas REPETIDAS : %d\n", repetidas);
	printf("> faixa de senhas  : %d a %d\n", minimo, maximo);
	printf("> tamanho da fila  : %d (esperado %d)\n", tamanho_fim, total);

	if (repetidas > 0){
		int mostradas = 0;

		printf("> exemplos repetidos: ");
		for (i = 0; i < MAX_TOTAL && mostradas < 5; i++){
			if (vistas[i] > 1){
				printf("%d(x%d) ", i + minimo, vistas[i]);
				mostradas++;
			}
		}

		printf("\n");
	}

	printf("\n");
	close(fd);

	if (falhas == 0 && recebidas == total && repetidas == 0 && tamanho_fim == total){
		printf("RESULTADO: OK - nenhuma senha repetida, fila consistente.\n\n");
		return 0;
	}

	printf("RESULTADO: FALHA - condicao de corrida detectada.\n\n");
	return 1;
}