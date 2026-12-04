obj-m += fila.o
KDIR := /lib/modules/$(shell uname -r)/build

all: modulo usuario

modulo:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

usuario: teste concorrencia

teste: teste.c fila_ioctl.h
	gcc -Wall -Wextra -o teste teste.c

concorrencia: concorrencia.c fila_ioctl.h
	gcc -Wall -Wextra -o concorrencia concorrencia.c

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
	rm -f teste concorrencia

.PHONY: all modulo usuario clean