#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include "fila_ioctl.h"

static void uso (void){
    printf("=============== Comandos ===============\n");
    printf("> pegar <nome>       registra o cliente e emite a senha (write)\n");
    printf("> nova               emite senha anonima (ioctl)\n");
    printf("> status             mostra a situacao da fila (read)\n");
    printf("> chamar             chama a proxima senha\n");
    printf("> finalizar          finaliza o atendimento atual\n");
    printf("> tamanho            mostra o tamanho da fila\n");
    printf("> atual              mostra a senha em atendimento\n");
    printf("> capacidade N       define a capacidade maxima\n");
    printf("> ajuda | sair\n");
}

// executa um comando, retorna 0 normalmente, 1 se for para sair
static int executar(int fd, const char *cmd, const char *arg){
    int valor_resposta = 0;

    if (strcmp(cmd, "pegar") == 0){
        if(!arg || !*arg) printf("informe o nome: pegar <nome> \n");
        else if (write(fd, arg, strlen(arg)) < 0) perror("write");
        else printf("Cliente '%s' registrado\n", arg);

    } else if (strcmp(cmd, "nova") == 0){
        if (ioctl(fd, FILA_NOVA_SENHA, &valor_resposta) < 0) perror("NOVA_SENHA");
        else printf("Senha emitida: %d\n", valor_resposta);

    } else if (strcmp(cmd, "status") == 0){
        char buf[2048];
        ssize_t n;

        lseek(fd, 0, SEEK_SET); //Le sempre desde o início
        while((n = read(fd, buf, sizeof(buf)-1)) > 0){
            buf[n] = '\0';
            printf("%s", buf);
        }
        if (n < 0) perror("read");

    } else if (strcmp(cmd, "chamar") == 0){
        if (ioctl(fd, FILA_CHAMAR, &valor_resposta) < 0) perror("CHAMAR");
        else printf("Chamando senha: %d\n", valor_resposta);

    } else if (strcmp(cmd, "finalizar") == 0){
        if(ioctl(fd, FILA_FINALIZAR) < 0) perror ("FINALIZAR");
        else printf("Atendimento finalizado\n");

    } else if (strcmp(cmd, "tamanho") == 0){
        if (ioctl(fd, FILA_GET_TAMANHO, &valor_resposta) < 0) perror ("GET_TAMANHO");
        else printf("Tamanho da fila: %d\n", valor_resposta);

    } else if (strcmp(cmd, "atual") == 0){
        if(ioctl(fd, FILA_GET_ATUAL, &valor_resposta) < 0) perror("GET_ATUAL");
        else if (valor_resposta) printf ("Em atendimento: %d\n", valor_resposta);
        else printf("Ninguem em atendimento\n");

    } else if (strcmp(cmd, "capacidade") == 0){
        if(!arg || !*arg){
            printf("Informe o valor: capacidade <N>\n");
        } else {
            valor_resposta = atoi(arg);
            if (ioctl(fd, FILA_SET_CAPACIDADE, &valor_resposta) < 0) perror("SET_CAPACIDADE");
            else printf("Capacidade definida: %d\n", valor_resposta);
        }
    } else if (strcmp(cmd, "sair") == 0){
        return 1;
    } else {
        uso();
    }
    return 0;
}

int main(int argc, char *argv[]){
    int fd;
    fd = open("/dev/fila", O_RDWR);

    if(fd < 0){
        perror("open /dev/fila");
        return 1;
    }

    if (argc >= 2){ // modo: um comando e sai
        executar(fd, argv[1], argc >= 3 ? argv[2] : NULL);
    } else{
        char linha[128];

        uso();
        for(;;){
            char *cmd, *arg;

            printf("fila> ");
            fflush(stdout);
            if(!fgets(linha, sizeof(linha), stdin)) break;
            linha[strcspn(linha, "\n")] = '\0';

            cmd = strtok(linha, " ");
            if(!cmd) continue;
            arg = strtok(NULL, ""); // O resto da linha
            if(executar(fd, cmd, arg)) break;
        }
    }

    close(fd);
    return 0;
}