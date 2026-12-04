// ENOSPC = fila cheia (sem espaço no dispositivo)
// EBUSY = ja tem alguem sendo atendido (dispositivo ou recurso ocupado)
// EAGAIN = fila vazia (tente novamente)
// EINVAL = nenhum em atendimento (argumento invalido)
// EFAULT = ponteiro invalido (endereco de memoria invalido)
// ENOTTY = comando ioctl invalido (invalido para este dispositivo)
// ENOMEM = sem memoria (falha de alocacao de memoria)
// ERESTARTSYS = interrupcao de sistema (sinal recebido durante a espera do mutex)
// ERANGE = valor fora do intervalo permitido (ex.: capacidade < 1 ou > MAX_CAPACIDADE)

#include <linux/init.h>     // macros de inicializacao e saida do kernel (__init, __exit)
#include <linux/module.h>   // suporte a modulos carregaveis (module_init, module_exit, MODULE_LICENSE)
#include <linux/kernel.h>   // funcoes e macros basicas do kernel (ex.: pr_info, tipos e limites)
#include <linux/fs.h>       // alocacao de major/minor e estrutura file_operations
#include <linux/cdev.h>     // registro e manipulacao de dispositivos de caracteres (struct cdev)
#include <linux/device.h>   // criacao de classes e nos de dispositivo em /dev (class_create, device_create)
#include <linux/uaccess.h>  // transferencia segura de dados entre espaco do kernel e espaco do usuario
#include <linux/string.h>   // funcoes de manipulacao de strings no kernel (ex.: strscpy, strim)

#define DEVICE_NAME 	"fila"
#define CLASS_NAME  	"fila_class"
#define MAX_CAPACIDADE  1000
#define MAX_NOME		32

struct entrada {
	int senha;
	char nome[MAX_NOME];
};

static dev_t dev_num;
static struct cdev fila_cdev;
static struct class *fila_class;

// estado da fila circular
static struct entrada fila[MAX_CAPACIDADE];	// fila circular
static unsigned int inicio;					// indice do primeiro
static unsigned int qtd;					// quantos estao na fila
static int capacidade = 10;					// senhas esperando, no maximo
static int prox_senha = 1;					// proxima senha a emitir
static int em_atendimento = 0;				// 0 = ninguem sendo atendido
static char nome_atendimento[MAX_NOME];


// ------------------------------------------------------------------
//                      OPERAÇÕES SOBRE A FILA
// ------------------------------------------------------------------
// emite uma senha para "nome" -> retorna a senha ou -ENOSPC
static int emitir (const char *nome){
    unsigned int idx;
    int senha;
    if (qtd >= (unsigned int)capacidade) return -ENOSPC;

    idx = (inicio + qtd) % MAX_CAPACIDADE;
    senha = prox_senha;
    prox_senha = senha + 1;
    fila[idx].senha = senha;
    strscpy(fila[idx].nome, nome, MAX_NOME);
    qtd++;
    return senha;
}

// chama o primeiro da fila -> retorna a senha ou -EBUSY/-EAGAIN
static int chamar(void){
    if (em_atendimento) return -EBUSY;
    if (qtd == 0) return -EAGAIN;

    em_atendimento = fila[inicio].senha;
    strscpy(nome_atendimento, fila[inicio].nome, MAX_NOME);
    inicio = (inicio + 1) % MAX_CAPACIDADE;
    qtd--;
    return em_atendimento;
}

// finaliza o atendimento atual -> retorna 0 ou -EINVAL
static int finalizar(void){
    if (!em_atendimento) return -EINVAL;
    em_atendimento = 0;
    nome_atendimento[0] = '\0';
    return 0;
}