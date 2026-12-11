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



static int fila_open(struct inode *inode, struct file *filp){
    atomic_long_inc(&st_opens);
    pr_info("fila: open\n");
    return 0;
}

static int fila_release(struct inode *inode, struct file *filp){
    atomic_long_inc(&st_closes);
    pr_info("fila: release\n");
    return 0;
}


// -------------------------------------------------------------------
// 						REGISTRO DO DISPOSITIVO
// -------------------------------------------------------------------
// faz o /dev/fila nascer com permissao rw para todos
static char *fila_devnode(const struct device *dev, umode_t *mode){
    if (mode) *mode = 0666;
    return NULL;
}


static int __init fila_init(void){
    int codigo_retorno;

    // 1. reserva major/minor
    codigo_retorno = alloc_chrdev_region(&dev_num, 0, 1, DEVICE_NAME);
    if (codigo_retorno < 0) return codigo_retorno;

    // 2. liga as file_operations ao numero reservado (fops entra na etapa da isabela)
	cdev_init(&fila_cdev, NULL);
    fila_cdev.owner = THIS_MODULE;
    codigo_retorno = cdev_add(&fila_cdev, dev_num, 1);
    if (codigo_retorno < 0) goto err_region;

    // 3. cria a classe
    fila_class = class_create(CLASS_NAME);
    if (IS_ERR(fila_class)){
        codigo_retorno = PTR_ERR(fila_class);
        goto err_cdev;
    }
    fila_class->devnode = fila_devnode;

    // 4. cria /dev/fila
    if (IS_ERR(device_create(fila_class, NULL, dev_num, NULL, DEVICE_NAME))){
        codigo_retorno = -ENOMEM;
        goto err_class;
    }

    // 5. /proc (luiza)
    // ----------------

    pr_info("fila: carregado (major=%d, minor=%d)\n", MAJOR(dev_num), MINOR(dev_num));
    return 0;

    // desfaz na ordem inversa se algo falhar (goto)
	err_class:
		class_destroy(fila_class);
	err_cdev:
		cdev_del(&fila_cdev);
	err_region:
		unregister_chrdev_region(dev_num, 1);
		return codigo_retorno;
}


static void __exit fila_exit(void){
    device_destroy(fila_class, dev_num);
    class_destroy(fila_class);
    cdev_del(&fila_cdev);
    unregister_chrdev_region(dev_num, 1);
    pr_info("FILA: removido.\n");
}


module_init(fila_init);
module_exit(fila_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("Equipe SO: Beatriz, Isabela e Luiza");
MODULE_DESCRIPTION("Gerenciador de fila de atendimento (dispositivo virtual)");