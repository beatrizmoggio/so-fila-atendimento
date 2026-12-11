#ifndef FILA_IOCTL_H
#define FILA_IOCTL_H

#include <linux/ioctl.h>

#define FILA_MAGIC 'F'

#define FILA_NOVA_SENHA     _IOR(FILA_MAGIC, 1, int)
#define FILA_CHAMAR         _IOR(FILA_MAGIC, 2, int)
#define FILA_FINALIZAR      _IO(FILA_MAGIC, 3)
#define FILA_GET_TAMANHO    _IOR(FILA_MAGIC, 4, int)
#define FILA_GET_CAPACIDADE _IOR(FILA_MAGIC, 5, int)
#define FILA_GET_ATUAL    _IOR(FILA_MAGIC, 6, int)

#endif