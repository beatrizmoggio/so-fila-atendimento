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
#include <linux/slab.h>     // alocacao de memoria no kernel (kmalloc, kfree)
#include <linux/delay.h>    //  usa o udelay
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include "fila_ioctl.h"

#define DEVICE_NAME 	"fila"
#define CLASS_NAME  	"fila_class"
#define MAX_CAPACIDADE  1000
#define MAX_NOME		32
#define LISTA_MAX		20
#define READ_BUF		2048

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

// variaveis atomicas do uso 
static atomic_long_t st_opens = ATOMIC_LONG_INIT(0);
static atomic_long_t st_releases = ATOMIC_LONG_INIT(0);
static atomic_long_t st_reads = ATOMIC_LONG_INIT(0);
static atomic_long_t st_writes = ATOMIC_LONG_INIT(0);
static atomic_long_t st_ioctls = ATOMIC_LONG_INIT(0);
static atomic_long_t st_emitidas = ATOMIC_LONG_INIT(0);
static atomic_long_t st_chamadas = ATOMIC_LONG_INIT(0);
static atomic_long_t st_finalizadas = ATOMIC_LONG_INIT(0);
static atomic_long_t st_rejeitadas = ATOMIC_LONG_INIT(0);
static atomic_long_t st_erros = ATOMIC_LONG_INIT(0);

// se usa mutex, =1 e se nao =0, se nao, é sem proteção
static bool usar_mutex = true;
module_param(usar_mutex, bool, 0444);
MODULE_PARM_DESC(usar_mutex, "1 = protege a fila com mutex; 0 = sem protecao (demo)");

// trava a fila
static int fila_lock(void){
	if (!usar_mutex) return 0;
	return mutex_lock_interruptible(&fila_mutex);
}

// destrava a fila
static void fila_unlock(void){
	if (usar_mutex) mutex_unlock(&fila_mutex);
}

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
    if (!usar_mutex) udelay(2);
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


// -------------------------------------------------------------------
// 					  open / release / read/ write
// -------------------------------------------------------------------

static int fila_open(struct inode *inode, struct file *filp){
    atomic_long_inc(&st_opens);
    pr_info("fila: open\n");
    return 0;
}

static int fila_release(struct inode *inode, struct file *filp){
    atomic_long_inc(&st_releases);
    pr_info("fila: release\n");
    return 0;
}

//read(): devolve um texto com o status da fila
static ssize_t fila_read(struct file *filp, char __user *ubuf, size_t count, loff_t *ppos){
    char *kbuf;
    int len = 0;
    unsigned int i, n;
    ssize_t ret;

    atomic_long_inc(&st_reads);
    kbuf = kmalloc(READ_BUF, GFP_KERNEL);

    if(!kbuf){
        atomic_long_inc(&st_erros);
        return -ENOMEM;
    }

    if(fila_lock()){
        kfree(kbuf);
        return -ERESTARTSYS;
    }

    if(em_atendimento){
        len += scnprintf(kbuf + len, READ_BUF - len, "em atendimento: %d (%s)\n", em_atendimento, nome_atendimento);
    } else{
        len += scnprintf(kbuf + len, READ_BUF - len, "em atendimento: nenhum\n");
    }

    len += scnprintf(kbuf + len, READ_BUF - len, "ultima senha emitida: %d\n", prox_senha - 1);
    len += scnprintf(kbuf + len, READ_BUF - len, "na fila:  %u de %d\n" , qtd, capacidade);
    n = min_t(unsigned int, qtd, LISTA_MAX);

    for(i = 0; i < n; i++){
        struct entrada *e = &fila[(inicio + i) % MAX_CAPACIDADE];
        len += scnprintf(kbuf + len, READ_BUF - len, " senha %d: %s\n", e->senha, e->nome);
    }

    if(qtd > n) len += scnprintf(kbuf + len, READ_BUF - len, " ... e mais %u\n", qtd - n);
    fila_unlock();

    //simple_read_from_buffer cuida do offset, tamanho e copy_to_user
    ret = simple_read_from_buffer(ubuf, count, ppos, kbuf, len);
    kfree(kbuf);
    return ret;
}

//write(): o texto recebido e o NOME do cliente. Emite uma senha
static ssize_t fila_write(struct file *filp, const char __user *ubuf, size_t count, loff_t *ppos){
    char kbuf[MAX_NOME];
    char *nome;
    int senha;

    atomic_long_inc(&st_writes);
    if(count == 0) return 0;

    //Nome grande demais
    if(count >= MAX_NOME){
        atomic_long_inc(&st_erros);
        return -EINVAL; //validação do parâmetro
    }

    //ponteiro inválido
    if(copy_from_user(kbuf, ubuf, count)){
        atomic_long_inc(&st_erros);
        return -EFAULT;
    }

    kbuf[count] = '\0';
    nome = strim(kbuf); //tira espaços e '\n'

    //nome vazio
    if(*nome == '\0'){
        atomic_long_inc(&st_erros);
        return -EINVAL;
    }

    if(fila_lock()){
        return -ERESTARTSYS;
    }

    senha = emitir(nome);
    fila_unlock();

    if(senha < 0){
        atomic_long_inc(&st_erros);
        return senha;   
    }

    pr_info("fila: senha %d emitida para %s\n", senha, nome);
    return count;
}

// -------------------------------------------------------------------
// 					        	ioctl
// -------------------------------------------------------------------
static long fila_ioctl(struct file *filp, unsigned int cmd, unsigned long arg){
    int __user *uarg = (int __user *)arg;
    int valor_resposta = 0, nova_capacidade = 0, resultado;
    bool responde = false;
    long codigo_retorno = 0;

    atomic_long_inc(&st_ioctls);


    if(_IOC_TYPE(cmd) != FILA_MAGIC){
        atomic_long_inc(&st_erros);
        return -ENOTTY;
    }

    if(cmd == FILA_SET_CAPACIDADE && get_user(nova_capacidade, uarg)){
        atomic_long_inc(&st_erros);
        return -EFAULT;
    }

    if(fila_lock()){
        return -ERESTARTSYS;
    }

    switch (cmd){
    case FILA_NOVA_SENHA:
        resultado = emitir("anonimo");

        if (resultado < 0){
            codigo_retorno = resultado;
        } else {
            valor_resposta = resultado;
            responde = true;
        }

        break;

    case FILA_CHAMAR:
        resultado = chamar();
        if(resultado < 0){
            codigo_retorno = resultado;
        } else{
            valor_resposta = resultado;
            responde = true;
        }
        break;

    case FILA_FINALIZAR:
        codigo_retorno = finalizar();
        break;

    case FILA_GET_TAMANHO:
        valor_resposta = qtd;
        responde = true;
        break;

    case FILA_GET_ATUAL:
        valor_resposta = em_atendimento;
        responde = true;
        break;

    case FILA_SET_CAPACIDADE:
        if(nova_capacidade < 1 || nova_capacidade > MAX_CAPACIDADE || nova_capacidade < (int)qtd){
            codigo_retorno = -EINVAL;
        } else{
            capacidade = nova_capacidade;
        }
        break;

    default:
        codigo_retorno = -ENOTTY;
        break;
    }

    fila_unlock();

    //devolve o resultado ao usuário fora da seção crítica
    if(codigo_retorno == 0 && responde && put_user(valor_resposta, uarg)) codigo_retorno = -EFAULT;

    if(codigo_retorno < 0) atomic_long_inc(&st_erros);
    return codigo_retorno;
}


// -------------------------------------------------------------------
// 							PROCESSAMENTO DA FILA
// -------------------------------------------------------------------
static int fila_proc_show(struct seq_file *m, void *v){
	if (fila_lock()) return -ERESTARTSYS;
	seq_puts(m, "\n=========== Estado ===========\n");
	seq_printf(m, "> capacidade:       %d\n", capacidade);
	seq_printf(m, "> tamanho da fila:  %u\n", qtd);

	if (em_atendimento) seq_printf(m, "	> em atendimento:   %d (%s)\n", em_atendimento, nome_atendimento);
	else seq_puts(m, "> em atendimento:   ninguem\n");
	seq_printf(m, "> proxima senha:    %d\n", prox_senha);
	fila_unlock();

	seq_puts(m, "\n=========== Estatisticas ===========\n");
	seq_printf(m, "> open():            %ld\n", atomic_long_read(&st_opens));
	seq_printf(m, "> release():         %ld\n", atomic_long_read(&st_releases));
	seq_printf(m, "> read():            %ld\n", atomic_long_read(&st_reads));
	seq_printf(m, "> write():           %ld\n", atomic_long_read(&st_writes));
	seq_printf(m, "> ioctl():           %ld\n\n", atomic_long_read(&st_ioctls));
	seq_printf(m, "> senhas emitidas:   %ld\n", atomic_long_read(&st_emitidas));
	seq_printf(m, "> senhas chamadas:   %ld\n", atomic_long_read(&st_chamadas));
	seq_printf(m, "> atend. finaliz.:   %ld\n", atomic_long_read(&st_finalizadas));
	seq_printf(m, "> rejeit. (cheia):   %ld\n", atomic_long_read(&st_rejeitadas));
	seq_printf(m, "> operacoes c/ erro: %ld\n\n", atomic_long_read(&st_erros));
	return 0;
}


static int fila_proc_open(struct inode *inode, struct file *file){
	return single_open(file, fila_proc_show, NULL);
}


static ssize_t fila_proc_write(struct file *file, const char __user *ubuf, size_t count, loff_t *ppos){
	char kbuf[32];
	int nova_capacidade, codigo_retorno;

	if (count == 0 || count >= sizeof(kbuf)) return -EINVAL;
	if (copy_from_user(kbuf, ubuf, count)) return -EFAULT;
	kbuf[count] = '\0';

	// zera as estatisticas
	if (sysfs_streq(kbuf, "reset")) {
		atomic_long_set(&st_opens, 0);
		atomic_long_set(&st_releases, 0);
		atomic_long_set(&st_reads, 0);
		atomic_long_set(&st_writes, 0);
		atomic_long_set(&st_ioctls, 0);
		atomic_long_set(&st_emitidas, 0);
		atomic_long_set(&st_chamadas, 0);
		atomic_long_set(&st_finalizadas, 0);
		atomic_long_set(&st_rejeitadas, 0);
		atomic_long_set(&st_erros, 0);
		return count;
	}

	// reinicia a fila
	if (sysfs_streq(kbuf, "zerar")) {
		if (fila_lock()) return -ERESTARTSYS;
		inicio = 0;
		qtd = 0;
		prox_senha = 1;
		em_atendimento = 0;
		nome_atendimento[0] = '\0';
		fila_unlock();
		return count;
	}

	codigo_retorno = kstrtoint(kbuf, 10, &nova_capacidade);
	if (codigo_retorno) return codigo_retorno; 				 // -EINVAL ou -ERANGE

	if (fila_lock())
		return -ERESTARTSYS;
	if (nova_capacidade < 1 || nova_capacidade > MAX_CAPACIDADE || nova_capacidade < (int)qtd) {
		fila_unlock();
		return -EINVAL;
	}

	capacidade = nova_capacidade;
	fila_unlock();
	return count;
}


static const struct proc_ops fila_proc_ops = {
	.proc_open    = fila_proc_open,
	.proc_read    = seq_read,
	.proc_lseek   = seq_lseek,
	.proc_release = single_release,
	.proc_write   = fila_proc_write,
};


// -------------------------------------------------------------------
// 						REGISTRO DO DISPOSITIVO
// -------------------------------------------------------------------

static const struct file_operations fila_fops = {
    .owner          = THIS_MODULE,
    .open           = fila_open,
    .release        = fila_release,
    .read           = fila_read,
    .write          = fila_write,
    .unlocked_ioctl = fila_ioctl,
};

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
	cdev_init(&fila_cdev, &fila_fops);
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

    // cria /proc/fila
    if (!proc_create("fila", 0644, NULL, &fila_proc_ops)){
		codigo_retorno = -ENOMEM;
		goto err_device;
	}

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
    remove_proc_entry("fila", NULL);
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