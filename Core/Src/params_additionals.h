#ifndef PARAMS_ADDITIONALS_H
#define PARAMS_ADDITIONALS_H

#include <stdint.h>
#include <stddef.h>

// Solo declaraciones (extern). ¡Sin inicializadores aquí!
extern const uint64_t f_p_seed[];
extern const uint64_t f_p1_seed[];
extern const uint64_t f_p2_seed[];
extern const uint64_t p1_seed[];
extern const uint64_t p2_seed[];

// (Opcional) Exponer longitudes seguras
extern const size_t f_p_seed_len;
extern const size_t f_p1_seed_len;
extern const size_t f_p2_seed_len;
extern const size_t p1_seed_len;
extern const size_t p2_seed_len;

// en params.h (o donde tengas los buffers)
extern const uint64_t f_p1_inv_seed[];

#endif
