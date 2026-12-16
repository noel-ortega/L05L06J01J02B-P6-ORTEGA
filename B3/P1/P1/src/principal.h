#ifndef PRINCIPAL_H
#define PRINCIPAL_H

int Init_Thread_Principal(void);

typedef enum {
    MODO_NORMAL = 0,
    MODO_CONFIG = 1,
    MODO_REPOSO = 2
} Modo_Sistema_t;

extern volatile Modo_Sistema_t modo_sistema;

#endif