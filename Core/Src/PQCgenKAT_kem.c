#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdint.h>

#include "api.h"
#include "stm32f4xx.h"
#include "params_additionals.h"
#include "params.h"

#define KAT_CRYPTO_FAILURE  -4
#define N wordSize

#define USE_RANDOM_SEED 1  // pon 0 para volver al KAT fijo

uint8_t seed_bytes[48];  // o el tamaño que uses hoy


const char req_data[] =
"count = 0\n"
"seed = 8 4 d 1 f 17 13 b 11 15 1a a 6 2 11 11 1d 19 11 18 17 1 a 11 17 15 6 1b 3 12 c 9 14 17 8 3 e 1a e 0 10 8 a 16 a 19 6 6 11 15 1e 7 17 8 18 d 1d 1e 9 1e 12 16 8 5  \n"
"pk =\n"
"sk =\n"
"ct =\n"
"ss =\n"
"ss1 =\n"
"pass? =\n";

#define SAMPLES 100
volatile uint32_t keygen_cycles[SAMPLES], encrypt_cycles[SAMPLES];
volatile uint32_t keygen_us[SAMPLES], encrypt_us[SAMPLES];
volatile uint16_t sample_idx;
volatile uint32_t last_t1_cyc, last_t2_cyc;


static uint64_t sm_state;



static inline void rng_seed_auto(void){
    // mezcla fuentes rápidas del MCU para semilla
    uint32_t s = DWT->CYCCNT ^ SysTick->VAL ^ (uint32_t)(uintptr_t)&sm_state;
    sm_state = ((uint64_t)s << 32) ^ 0x9E3779B97f4A7C15ULL;
}

static inline uint64_t splitmix64(void){
    uint64_t z = (sm_state += 0x9E3779B97f4A7C15ULL);
    z ^= z >> 30; z *= 0xBF58476D1CE4E5B9ULL;
    z ^= z >> 27; z *= 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

static inline void DWT_Init(void){
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk; // habilita el bloque de trazas
    DWT->CYCCNT = 0;
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;          // habilita el contador de ciclos
}

static inline uint32_t dwt_now(void){
	   if ((DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk) == 0) {
	        // encender on-demand
	        CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
	#if defined(DWT_LAR)
	        DWT->LAR = 0xC5ACCE55;
	#endif
	        DWT->CYCCNT = 0;
	        DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;
	    }
	    return DWT->CYCCNT;}

static inline void barriers(void){
    __DSB(); __ISB();
}

static inline uint32_t cycles_to_us(uint32_t cyc){
    return (uint32_t)(((uint64_t)cyc * 1000000ULL) / SystemCoreClock);
}


void bench_store_sample(uint32_t t1, uint32_t t2){
  last_t1_cyc = t1; last_t2_cyc = t2;
  if (sample_idx < SAMPLES){
    keygen_cycles[sample_idx]=t1; encrypt_cycles[sample_idx]=t2;
    keygen_us[sample_idx]=cycles_to_us(t1); encrypt_us[sample_idx]=cycles_to_us(t2);
    sample_idx++;
  }
}

static uint64_t xorshift64(uint64_t* state) {
    uint64_t x = *state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    *state = x;
    return x * 0x2545F4914F6CDD1DULL;
}

void expand_seed(uint64_t* out, int len, const uint8_t* seed, int seed_len) {
    uint64_t state = 0x9e3779b97f4a7c15ULL;
    for (int i = 0; i < seed_len; i++) {
        state ^= ((uint64_t)seed[i]) << ((i & 7) * 8);
        state *= 0x2545F4914F6CDD1DULL;
        state ^= state >> 33;
        state ^= state << 17;
        state ^= state >> 13;
    }
    for (int i = 0; i < len; i++) out[i] = xorshift64(&state);
}

const char* find_marker(const char* data, const char* marker) {
    const char* p = strstr(data, marker);
    return p ? p + strlen(marker) : NULL;
}

int read_seed_bytes(const char* data, uint8_t* out, int max_len) {
    int count = 0;
    const char* p = data;
    char* endptr;

    while (count < max_len) {
        while (*p == ' ' || *p == '\n') p++;
        if (*p == '\0') break;
        out[count] = (uint8_t)strtoul(p, &endptr, 16);
        if (endptr == p) break;
        p = endptr;
        count++;
    }
    return count;
}

unsigned long long get_nanos(void) {
    return ((unsigned long long)DWT->CYCCNT * 1000000000ULL) / 168000000ULL;
}

void print_result(const char* label, unsigned long long* data, int len) {
    printf("%s = ", label);
    for (int i = 0; i < len; i++) {
        printf("%llu ", data[i]);
    }
    printf("\n");
}

void init_parameters() {
    int keySeedIndex = 0;  // Podés elegir 0, 1, 2... según los bloques que tenés
    int memoryBlockIndex = keySeedIndex;
    int initialPointerPosition = 0;

    if (dimension == 32) {
        keySeedIndex += 4;
        initialPointerPosition = 64;
    } else if (dimension == 64) {
        keySeedIndex += 8;
        initialPointerPosition = 192;
    }

    p1 = p1_seed[keySeedIndex];
    p2 = p2_seed[keySeedIndex];

    int base = initialPointerPosition + dimension * memoryBlockIndex;

    for (int i = 0; i < dimension; i++) {
        f_original[i] = f_p_seed[base + i];
        f_p1[i]      = f_p1_seed[base + i];
        f_p2[i]      = f_p2_seed[base + i];
        f_p1_inv[i]   = f_p1_inv_seed[base + i];   // ⬅️ ESTO FALTABA

    }
}


unsigned long long seed[wordSize]; //  ephemeral key (used in keyGen, Encrypt)
unsigned long long pk[dimension];   //  public key
unsigned long long sk[dimension];   //  secret key
unsigned long long ss[wordSize];   //  plaintext
unsigned long long ct[wordSize];   //  ciphertext
unsigned long long ss1[wordSize];  //  deciphered plaintext (should be the same as plaintext)

int main2() {
    const char* p;
    int count;
    int ret_val;

    uint8_t seed_bytes[N * 8] = {0};
    uint64_t ephemeralKey[dimension];

    p = find_marker(req_data, "count = ");
    if (p) count = atoi(p);
    else {
        printf("Error: count\n");
        return -1;
    }
    printf("count = %d\n", count);

    init_parameters();

	#if USE_RANDOM_SEED
		// seed aleatoria nueva en cada corrida
		rng_seed_auto();
		for (int i = 0; i < (int)sizeof(seed_bytes); i += 8) {
			uint64_t r2 = splitmix64();
			int c = ((int)sizeof(seed_bytes) - i < 8) ? ((int)sizeof(seed_bytes) - i) : 8;
			memcpy(&seed_bytes[i], &r2, c);
		}
	#else
		// ruta original KAT
		p = find_marker(req_data, "seed = ");
		if (!p || read_seed_bytes(p, seed_bytes, sizeof(seed_bytes)) == 0) {
			printf("Error: seed\n");
			return -1;
		}
	#endif

    expand_seed(ephemeralKey, dimension, seed_bytes, sizeof(seed_bytes));

    barriers();
    uint32_t _s1 = dwt_now();
    if ((ret_val = GenerateKeys_v0(pk, sk, ephemeralKey)) != 0) {
        printf("GenerateKeys fail: %d\n", ret_val);
        return KAT_CRYPTO_FAILURE;
    }

    barriers();
    uint32_t _e1 = dwt_now();
    last_t1_cyc = (_e1 - _s1);

    printf("f_p1: "); for(int i=0;i<dimension;i++) printf("%llx ", f_p1[i]); puts("");
    printf("sk  : "); for(int i=0;i<dimension;i++) printf("%llx ", sk[i]);   puts("");

    for (uint16_t i = 0; i < N; i++) {
        ss[i] = (uint8_t)splitmix64();
    }

    barriers();
    uint32_t _s2 = dwt_now();

    if ((ret_val = Encrypt_v0(ct, ss, pk, ephemeralKey)) != 0) {
        printf("Encrypt fail: %d\n", ret_val);
        return KAT_CRYPTO_FAILURE;
    }

    barriers();
    uint32_t _e2 = dwt_now();
    last_t2_cyc = (_e2 - _s2);

    bench_store_sample(last_t1_cyc, last_t2_cyc);

    if ((ret_val = Decrypt(ss1, ct, sk)) != 0) {
        printf("Decrypt fail: %d\n", ret_val);
        return KAT_CRYPTO_FAILURE;
    }

    bool match = true;
    for (int i = 0; i < N; i++) {
        if (ss[i] != ss1[i]) {
            match = false;
        }
    }

    if (!match) {
        for (int i = 0; i < N; i++) {
            if (ss[i] != ss1[i]) {
                printf("Mismatch i=%d: ss=%llu ss1=%llu\n", i, ss[i], ss1[i]);
                break;
            }
        }
    }
    print_result("pk", pk, dimension);
    print_result("sk", sk, dimension);
    print_result("ct", ct, N);
    print_result("ss", ss, N);
    print_result("ss1", ss1, N);
    printf("pass? = %s\n", match ? "true" : "false");

    return 0;
}
