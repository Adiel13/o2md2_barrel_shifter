#include <stdint.h>   // ⬅️ NECESARIO para uint64_t

#ifndef PARAMS_H
#define PARAMS_H

#define m 16
#define dimension 16
#define wordSize 64

#define a_tilde 31
#define b_tilde 41
#define r 149

#define numBlocks (wordSize / dimension)


extern unsigned long long f_original[dimension];
extern unsigned long long f_p1[dimension];
extern unsigned long long f_p2[dimension];

extern unsigned long long p1;
extern unsigned long long p2;
// en params.h (o donde tengas los buffers)
extern uint64_t f_p1_inv[dimension];

#endif
