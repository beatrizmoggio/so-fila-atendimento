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

#define MAX_CAPACIDADE	1000
#define NOME_MAX		32		// tamanho max do nome, com o '\0'

struct entrada {
	int senha;
	char nome[NOME_MAX];
};

static dev_t dev_num;              	// major + minor
static struct cdev fila_cdev;      	// objeto do dispositivo de caracteres
static struct class *fila_class;	// classe do dispositivo

// estado da fila circular
static struct entrada fila[MAX_CAPACIDADE];	// fila circular
static unsigned int inicio;					// indice do primeiro
static unsigned int qtd;					// quantos estao na fila
static int capacidade = 10;					// senhas esperando, no maximo
static int prox_senha = 1;					// proxima senha a emitir
static int em_atendimento = 0;				// 0 = ninguem sendo atendido
static char nome_atendimento[NOME_MAX];