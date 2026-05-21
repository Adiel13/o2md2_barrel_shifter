#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#include "api.h"
#include "params_additionals.h"
#include "common_defs.h"

#include "params.h"
#include "stm32f4xx.h"
#include <stdint.h>


unsigned long long f_original[dimension];
unsigned long long f_p1[dimension];
unsigned long long f_p2[dimension];

unsigned long long p1;
unsigned long long p2;

int keySeedIndex = 0;



void InitializeFramework()
{
	#ifdef DEBUG_MODE
		keySeedIndex = 0;
	#else
		keySeedIndex = rand() % 4;
	#endif


	if(dimension ==16){
		p1 = p1_seed[keySeedIndex];
		p2 = p2_seed[keySeedIndex];
	}else if(dimension == 32){
		p1 = p1_seed[keySeedIndex + 4];
		p2 = p2_seed[keySeedIndex + 4];
	}else if(dimension == 64){
		p1 = p1_seed[keySeedIndex + 8];
		p2 = p2_seed[keySeedIndex + 8];
	}

	int memoryBlockIndex = keySeedIndex;
	int initialPointerPosition = 0;
	
	if(dimension == 32){
		initialPointerPosition = 64;
	}else if(dimension == 64){
		initialPointerPosition = 192;
	}

	for(int i=0;i<dimension;i++){

		int dataIndex = initialPointerPosition + dimension * memoryBlockIndex + i;
		f_original[i] = f_p_seed[dataIndex];
		f_p1 [i] = f_p1_seed[dataIndex];
		f_p2 [i] = f_p2_seed[dataIndex];
	}

}
enum { T_ALPH = 256 }; // bytes


/* Embed del byte a p2 (q):  m_q = ⌊ (p2/256)*byte + 0.5 ⌋ */
static inline unsigned long long embed_u8_to_p2(uint8_t byte_val,
                                                unsigned long long p2)
{
    return ((unsigned long long)byte_val * p2 + (T_ALPH >> 1)) / T_ALPH;
}

/* Center-lift: lleva x mod mod a (-mod/2, mod/2] como int64 */
static inline int64_t center_lift_u64(unsigned long long x,
                                      unsigned long long mod)
{
    unsigned long long r2 = x % mod;
    if (r2 <= (mod >> 1)) return (int64_t)r2;
    return - (int64_t)(mod - r2);
}

/* Resto "seguro" (si el operando puede ser negativo) en [0, mod) */
static inline unsigned long long mod_u64_s(int64_t x, unsigned long long mod)
{
    int64_t rem = x % (int64_t)mod;
    if (rem < 0) rem += (int64_t)mod;
    return (unsigned long long)rem;
}

/* Decode desde p1 a byte:  b = ⌊ (256/p1)*x + 0.5 ⌋ */
static inline uint8_t decode_from_p1_to_u8(unsigned long long x_mod_p1,
                                           unsigned long long p1)
{
    x_mod_p1 %= p1;
    return (uint8_t)((x_mod_p1 * T_ALPH + (p1 >> 1)) / p1);
}

static inline uint64_t encode_u8_to_mod(uint8_t m2, uint64_t p1) {
    return ((uint64_t)m2 * p1 + (T_ALPH >> 1)) / T_ALPH;
}



static inline uint64_t mod_u64(int64_t x, uint64_t M){
    int64_t rem = x % (int64_t)M;
    if (rem < 0) rem += (int64_t)M;
    return (uint64_t)rem;
}


// ================== PARAM MACROS ==================
#ifndef DECODE_FROM_P2
#define DECODE_FROM_P2 0   // pon 1 para diagnóstico rápido
#endif


// ================== HELPERS ==================
static inline uint8_t decode_from_p2_to_u8(unsigned long long x_mod_p2,
                                           unsigned long long p2)
{
    x_mod_p2 %= p2;
    return (uint8_t)((x_mod_p2 * T_ALPH + (p2 >> 1)) / p2);
}


// Decode genérico: de [0, M) -> [0, 255] con redondeo
static inline uint8_t decode_to_u8_mod(uint64_t x_modM, uint64_t M){
    x_modM %= M; // asegurar rango
    return (uint8_t)((x_modM * T_ALPH + (M >> 1)) / M);
}

/*
	For debug, we use an array of 64 integers. If dimension = 16 or 32, only the first 16 or 32 integers are used.
*/
void randombytesDebugKeyGen(unsigned long long* ephemeralKey)
{
	unsigned int debugEphemeralKey[64] = { 8, 24, 13, 28, 5, 8, 4, 4, 26, 17, 17, 4, 26, 19, 10, 15, 12, 2, 7, 3, 5, 7, 12, 1, 27, 29, 15, 15, 10, 27, 11, 3, 24, 12, 7, 12, 2, 4, 29, 29, 17, 1, 7, 10, 25, 0, 1, 5, 20, 22, 20, 13, 16, 9, 23, 5, 21, 5, 11, 19, 24, 2, 28, 24 };

	for (int i = 0; i < wordSize; i++) {
		ephemeralKey[i] = debugEphemeralKey[i];
	}
}

/*
	For debug, we use an array of 64 integers. If dimension = 16 or 32, only the first 16 or 32 integers are used.
*/
void randombytesDebugEncrypt(unsigned long long* ephemeralKey2) {
	
	unsigned int debugEphemeralKey2[64] = { 19, 17, 18, 12, 20, 20, 33, 32, 26, 15, 33, 21, 14, 38, 35, 22, 25, 24, 8, 12, 19, 9, 34, 7, 9, 6, 9, 17, 12, 37, 17, 7, 37, 40, 17, 4, 10, 16, 24, 10, 24, 29,9, 4, 12, 13, 17, 20, 3, 10, 32, 1, 38, 29, 20, 23, 9, 18, 39, 22, 21, 9, 20, 25 };

	for (int i = 0; i < wordSize; i++) {
		ephemeralKey2[i] = debugEphemeralKey2[i];
	}
}

void debugMessage(unsigned long long* message) {

	unsigned int debugMessage[64] = {84,104,105,115,32,105,115,32,97,32,108,111,110,103,32,115,105,122,101,32,109,101,115,115,97,103,101,32,102,111,114,32,116,101,115,116,105,110,103,32,97,110,100,32,100,101,98,117,103,103,105,110,103,32,112,117,114,112,111,115,101,115,33,33};

	for (int i = 0; i < wordSize; i++) {
		message[i] = debugMessage[i];
	}
}


int GenerateKeys(unsigned long long* publicKey, unsigned long long* privateKey, unsigned long long* ephemeralKey)
{
	unsigned long long pivot[dimension];
	GenerateConvolution(pivot, f_p2, ephemeralKey);
	MultiplyByConstant(pivot, pivot, p1);
	ReduceBigModulo(publicKey, pivot, p2);

	memcpy(privateKey, f_p1, 8 * dimension);
	memcpy(privateKey, f_p1_inv, sizeof(uint64_t)*dimension);

	return 0;
}

int Encrypt(unsigned long long* cipherText, unsigned long long* ss, unsigned long long* pk, unsigned long long* noise) {
	    const int N = dimension;

	    // ¡Precalcula los bloques una sola vez!
	    const int blocks = numBlocks;            // o: wordSize / N

	    // Nota: idealmente evita VLAs y usa scratch estático/global
	    uint64_t randomization[N];
	    uint64_t pivot[N];

	    // pk ∘ noise se hace una sola vez
	    GenerateConvolution(randomization, pk, noise);

	    for (int i = 0; i < blocks; ++i) {
	        const uint64_t* ss_block = ss + i*N;

	        // pivot = ss[i] + randomization  (sin copiar a sspivot)
	        AddArraysUIntLong(pivot, ss_block, randomization);

	        // salida directa (sin cipherTextPivot)
	        ReduceBigModulo(cipherText + i*N, pivot, p2);
	    }
	    return 0;
	}


int Decrypt(unsigned long long* ss1, unsigned long long* cipherText, unsigned long long* sk) {
	
    unsigned long long c_blk[dimension];

    for (int blk = 0; blk < wordSize/dimension; blk++) {

        for (int j = 0; j < dimension; j++)
            c_blk[j] = cipherText[blk*dimension + j];

        // f * c  en p2
        unsigned long long fconv_p2[dimension];
        GenerateConvolution_v0(fconv_p2, c_blk, f_original);
        ReduceBigModulo_v0(fconv_p2, fconv_p2, p2);

#if DECODE_FROM_P2
        // --- Ruta de diagnóstico: decode directo desde p2 ---
        for (int j = 0; j < dimension; j++) {
            uint8_t b = decode_from_p2_to_u8(fconv_p2[j], p2);
            ss1[blk*dimension + j] = (unsigned long long)b;
        }
#else
        // --- Ruta completa: center-lift p2 -> p1, luego sk* y decode en p1 ---
        unsigned long long down_p1[dimension];
        for (int j = 0; j < dimension; j++) {
            int64_t cl = center_lift_u64(fconv_p2[j], p2); // (-p2/2, p2/2]
            down_p1[j] = mod_u64_s(cl, p1);                // [0, p1)
        }

        unsigned long long prod_p1[dimension], ss1_p1[dimension];
        GenerateConvolution_v0(prod_p1, sk, down_p1);
        ReduceBigModulo_v0(ss1_p1, prod_p1, p1);

        for (int j = 0; j < dimension; j++) {
            uint8_t b = decode_from_p1_to_u8(ss1_p1[j], p1);
            ss1[blk*dimension + j] = (unsigned long long)b;
        }
#endif
    }


	/*unsigned long long pivot[dimension];

	GenerateConvolution(pivot, cipherText, f_original);

	ReduceBigModulo(pivot, pivot, p2);
	ReduceBigModulo(pivot, pivot, p1);

	unsigned long long secondPivotUncipheredMsg[dimension];

	GenerateConvolution(secondPivotUncipheredMsg, sk, pivot);
	ReduceBigModulo(ss1, secondPivotUncipheredMsg, p1);*/

	return 0;
}

void randombytes(unsigned long long* randomNumbers, int modulo) {
	for (int i = 0; i < wordSize; i++) {
		randomNumbers[i] = rand() % modulo;
	}
}



void MultiplyByConstant(unsigned long long* result, unsigned long long* array, unsigned long long coeff) {
	const int N = dimension;

	    // 1) Trivial: todo a cero
	    if (coeff == 0ULL) {
	        for (int i = 0; i < N; ++i) result[i] = 0ULL;
	        return;
	    }

	    // 2) Potencia de 2: x * (1<<sh) == x << sh   (barrel shifter)
	    if ((coeff & (coeff - 1ULL)) == 0ULL) {
	        unsigned sh =
	        #if defined(__GNUC__)
	            __builtin_ctzll(coeff);   // 0..63 (GCC/Clang)
	        #else
	            0; while (((1ULL << sh) & coeff) == 0ULL) ++sh;
	        #endif

	        int i = 0;
	        for (; i + 1 < N; i += 2) {
	            result[i+0] = array[i+0] << sh;
	            result[i+1] = array[i+1] << sh;
	        }
	        for (; i < N; ++i) result[i] = array[i] << sh;
	        return;
	    }

	    // 3) Coeficiente en 32 bits: 64×32 más barato que 64×64
	    if (coeff <= 0xFFFFFFFFULL) {
	        const uint32_t c = (uint32_t)coeff;

	        int i = 0;
	        for (; i + 1 < N; i += 2) {
	            uint64_t x0 = array[i+0], x1 = array[i+1];

	            uint32_t x0lo = (uint32_t)x0, x0hi = (uint32_t)(x0 >> 32);
	            uint32_t x1lo = (uint32_t)x1, x1hi = (uint32_t)(x1 >> 32);

	            uint64_t p0 = (uint64_t)x0lo * c;
	            uint64_t p1 = (uint64_t)x0hi * c;
	            result[i+0] = (p1 << 32) + p0;   // x0*c = (hi*c)<<32 + (lo*c)

	            p0 = (uint64_t)x1lo * c;
	            p1 = (uint64_t)x1hi * c;
	            result[i+1] = (p1 << 32) + p0;   // x1*c
	        }
	        for (; i < N; ++i) {
	            uint64_t x  = array[i];
	            uint32_t lo = (uint32_t)x;
	            uint32_t hi = (uint32_t)(x >> 32);
	            uint64_t plo = (uint64_t)lo * c;
	            uint64_t phi = (uint64_t)hi * c;
	            result[i] = (phi << 32) + plo;
	        }
	        return;
	    }

	    // 4) General: 64×64 (el compilador expande a 32×32 + acumulaciones)
	    int i = 0;
	    for (; i + 1 < N; i += 2) {
	        result[i+0] = array[i+0] * coeff;
	        result[i+1] = array[i+1] * coeff;
	    }
	    for (; i < N; ++i) {
	        result[i] = array[i] * coeff;
	    }
}

void ReduceBigModulo(unsigned long long* arrayTo, unsigned long long* arrayFrom, unsigned long long modulo){

    const int N = dimension;

    // Caso 1: modulo potencia de 2
    if (modulo && ((modulo & (modulo - 1ULL)) == 0ULL)) {
        const uint64_t mask = modulo - 1ULL;
        for (int i = 0; i < N; ++i) {
            arrayTo[i] = arrayFrom[i] & mask;
        }
        return;
    }

    // Caso 2: modulo cabe en 32 bits
    if (modulo <= 0xFFFFFFFFULL) {
        const uint32_t mod32 = (uint32_t)modulo;
        const uint32_t k32   = (uint32_t)(0x100000000ULL % mod32); // 2^32 % mod32

        for (int i = 0; i < N; ++i) {
            const uint64_t x  = arrayFrom[i];
            const uint32_t hi = (uint32_t)(x >> 32);
            const uint32_t lo = (uint32_t)(x      );

            // ((hi % mod32) * (2^32 % mod32) + (lo % mod32)) % mod32
            uint32_t rem32 = hi % mod32;
            uint64_t t     = (uint64_t)rem32 * (uint64_t)k32;
            rem32          = (uint32_t)(t % mod32);
            rem32          = (uint32_t)((rem32 + (lo % mod32)) % mod32);

            arrayTo[i] = (uint64_t)rem32;
        }
        return;
    }

    // Caso 3: general (64/64, más lento)
    for (int i = 0; i < N; ++i) {
        arrayTo[i] = arrayFrom[i] % modulo;
    }
}

void AddArraysUIntLong(unsigned long long* result, unsigned long long* f, unsigned long long* g){

    const int N = dimension;

    // Reinterpretamos como 32-bit para hacer suma con carry explícita
    uint32_t*       __restrict r32 = (uint32_t*)result;
    const uint32_t* __restrict f32 = (const uint32_t*)f;
    const uint32_t* __restrict g32 = (const uint32_t*)g;

    int i = 0;

    // Unroll x2 (procesa 2 uint64_t por iteración)
    for (; i + 1 < N; i += 2) {
        // ---- elemento i ----
        uint32_t f0 = *f32++; uint32_t g0 = *g32++;
        uint32_t lo = f0 + g0;
        uint32_t c0 = (lo < f0);          // carry

        uint32_t f1 = *f32++; uint32_t g1 = *g32++;
        uint32_t hi = f1 + g1 + c0;

        *r32++ = lo; *r32++ = hi;

        // ---- elemento i+1 ----
        f0 = *f32++; g0 = *g32++;
        lo = f0 + g0;
        c0 = (lo < f0);

        f1 = *f32++; g1 = *g32++;
        hi = f1 + g1 + c0;

        *r32++ = lo; *r32++ = hi;
    }

    // Resto (si N es impar)
    for (; i < N; ++i) {
        uint32_t f0 = *f32++; uint32_t g0 = *g32++;
        uint32_t lo = f0 + g0;
        uint32_t c0 = (lo < f0);

        uint32_t f1 = *f32++; uint32_t g1 = *g32++;
        uint32_t hi = f1 + g1 + c0;

        *r32++ = lo; *r32++ = hi;
    }
}



void GenerateConvolution(unsigned long long* result, unsigned long long* f, unsigned long long* g)
{

#ifdef FFT
	GenerateConvolutionFFT(result, f, g);
#else
	GenerateConvolutionTraditional(result, f, g);
#endif

}

void GenerateConvolutionFFT(unsigned long long* result, unsigned long long* f, unsigned long long* g)
{
	complex* a;
   	complex* b;

	int next_power_of_2;

	next_power_of_2 = 1;
	while (next_power_of_2 < dimension)
		next_power_of_2 <<= 1;

	a = (complex*)malloc(2 * next_power_of_2 * sizeof(complex));
	b = (complex*)malloc(2 * next_power_of_2 * sizeof(complex));

	for (int i = 0; i < dimension; i++)
	{
		a[i].r_complex = (double)f[i];
        a[i].i_complex = 0.0;

		b[i].r_complex = (double)g[i];
		b[i].i_complex = 0.0;
	}

	for (int i = dimension; i < (2 * next_power_of_2); i++)
	{
		a[i].r_complex = 0.0;
		a[i].i_complex = 0.0;
        b[i].r_complex = 0.0;
		b[i].i_complex = 0.0;
	}

	int n = next_power_of_2;

	poly_mul(a, b, 2*n);

	//clear result
	for(int i=0;i<dimension;i++){
		result[i] = 0;
	}

	for(int i=0;i<(2*n - 1);i++){
		result[i % dimension] += (unsigned long long)round(a[i].r_complex);
	}

	/*free(a);
	free(b);*/

}

void GenerateConvolutionTraditional(unsigned long long* result, unsigned long long* f, unsigned long long* g)
{
	const int N = dimension;

	    // clear result
	    for (int i = 0; i < N; ++i) result[i] = 0ULL;

	    // Si N es potencia de 2 usamos máscara (más rápido); si no, usamos wrap branchless
	    const int is_pow2 = (N & (N - 1)) == 0;

	    if (is_pow2) {
	        // ----- Ruta A: N = 2^p  -> k = (i - j) & (N-1) (sin ramas)
	        const int mask = N - 1;
	        for (int i = 0; i < N; ++i) {
	            uint64_t acc = 0ULL;
	            int j = 0;

	            // Unroll x4 para reducir dependencias y mejorar el pipeline
	            for (; j + 3 < N; j += 4) {
	                acc += f[j + 0] * g[(i - (j + 0)) & mask];
	                acc += f[j + 1] * g[(i - (j + 1)) & mask];
	                acc += f[j + 2] * g[(i - (j + 2)) & mask];
	                acc += f[j + 3] * g[(i - (j + 3)) & mask];
	            }
	            for (; j < N; ++j) {
	                acc += f[j] * g[(i - j) & mask];
	            }

	            result[i] = acc;
	        }
	    } else {
	        // ----- Ruta B: N arbitrario -> k decrece y hace wrap con shift (sin if)
	        // Idea: arrancar k=i y cada paso k--, y si k<0 entonces k += N.
	        // El wrap sin rama: k += (k >> 31) & N;  (>>31 preserva el signo, lo resuelve el barrel shifter)
	        for (int i = 0; i < N; ++i) {
	            uint64_t acc = 0ULL;
	            int k = i;

	            int j = 0;
	            for (; j + 3 < N; j += 4) {
	                acc += f[j + 0] * g[k];  k = k - 1; k += (k >> 31) & N;
	                acc += f[j + 1] * g[k];  k = k - 1; k += (k >> 31) & N;
	                acc += f[j + 2] * g[k];  k = k - 1; k += (k >> 31) & N;
	                acc += f[j + 3] * g[k];  k = k - 1; k += (k >> 31) & N;
	            }
	            for (; j < N; ++j) {
	                acc += f[j] * g[k];
	                k = k - 1;               // k--
	                k += (k >> 31) & N;      // wrap sin rama si k<0
	            }

	            result[i] = acc;
	        }
	    }
}

static inline void cmul_q15_pack(uint32_t a, uint32_t b, int16_t *or_, int16_t *oi){
    // Extrae reales/imag
    int32_t ar = (int16_t)(a & 0xFFFF);
    int32_t ai = (int16_t)(a >> 16);
    int32_t br = (int16_t)(b & 0xFFFF);
    int32_t bi = (int16_t)(b >> 16);

    // Re = ar*br - ai*bi  (usa SMUAD: suma de 2 productos 16x16)
    // Pack para SMUAD: [ai | ar], [(-bi) | br]
    uint32_t p1 = __PKHBT((uint16_t)ar, (uint16_t)ai, 16);
    uint32_t p2 = __PKHBT((uint16_t)br, (uint16_t)(-bi), 16);
    int32_t re = __SMUAD(p1, p2); // Q30

    // Im = ar*bi + ai*br
    // Pack: [ar | ai], [bi | br]
    uint32_t p3 = __PKHBT((uint16_t)ai, (uint16_t)ar, 16);
    uint32_t p4 = __PKHBT((uint16_t)br, (uint16_t)bi, 16);
    int32_t im = __SMUAD(p3, p4); // Q30

    // Normaliza a Q15 (>>15) con saturación
    *or_ = (int16_t)__SSAT(re >> 15, 16);
    *oi = (int16_t)__SSAT(im >> 15, 16);
}

// y0 = x0 + W*x1; y1 = x0 - W*x1   (todo en Q15)
static inline void butterfly_q15(int16_t *xr, int16_t *xi,
                                 int16_t *yr, int16_t *yi,
                                 int16_t Wr, int16_t Wi){
    // t = W * y   (mul complejo)
    int32_t tRe = (Wr*(*yr) - Wi*(*yi)); // Q30
    int32_t tIm = (Wr*(*yi) + Wi*(*yr)); // Q30
    tRe >>= 15; tIm >>= 15;              // barrel shift

    int32_t out0r = *xr + tRe;
    int32_t out0i = *xi + tIm;
    int32_t out1r = *xr - tRe;
    int32_t out1i = *xi - tIm;

    *xr = (int16_t)__SSAT(out0r, 16);
    *xi = (int16_t)__SSAT(out0i, 16);
    *yr = (int16_t)__SSAT(out1r, 16);
    *yi = (int16_t)__SSAT(out1i, 16);
}

// Reduce x mod p, k ~ bits de p
static inline uint32_t barrett(uint32_t x, uint32_t p, uint32_t mu, uint32_t k) {
    uint32_t q   = ((uint64_t)x * mu) >> (2*k);
    uint32_t rem = x - q * p;
    if (rem >= p) rem -= p;
    return rem;
}

static inline void conv_circular_q31(int32_t* out,
                                     const int32_t* a,
                                     const int32_t* b,
                                     int N)
{
    for (int i=0;i<N;i++) out[i]=0;
    for (int i=0;i<N;i++){
        int32_t ai = a[i];
        for (int j=0;j<N;j++){
            // out[(i+j)&(N-1)] += (ai*b[j]) >> 15; // si Q15
            out[(i+j)&(N-1)] += (int32_t)(((int64_t)ai * b[j]) >> 31); // si Q31
        }
    }
    // luego reduce mod p con Barrett, todo con shifts.
}


int GenerateKeys_v0(unsigned long long* publicKey, unsigned long long* privateKey, unsigned long long* ephemeralKey)
{
	unsigned long long pivot[dimension];
	GenerateConvolution_v0(pivot, f_p2, ephemeralKey);
	MultiplyByConstant_v0(pivot, pivot, p1);
	ReduceBigModulo_v0(publicKey, pivot, p2);

	memcpy(privateKey, f_p1, 8 * dimension);

	return 0;
}

void ReduceBigModulo_v0(unsigned long long* arrayTo, unsigned long long* arrayFrom, unsigned long long modulo){
	for(int i=0;i<dimension;i++){
		arrayTo[i] = arrayFrom[i] % modulo;
	}
}

void MultiplyByConstant_v0(unsigned long long* result, unsigned long long* array, unsigned long long coeff) {
	for(int i=0;i<dimension;i++){
		result[i] = array[i] * coeff;
	}
}

void GenerateConvolution_v0(unsigned long long* result, unsigned long long* f, unsigned long long* g)
{

	GenerateConvolutionTraditional_v0(result, f, g);

/*#ifdef FFT
	GenerateConvolutionFFT(result, f, g);
#else
    GenerateConvolutionTraditional(result, f, g);
#endif*/

}

void GenerateConvolutionTraditional_v0(unsigned long long* result, unsigned long long* f, unsigned long long* g)
{
    //clear result
    for(int i=0;i<dimension;i++){
		result[i] = 0;
	}

	//Convolution
	for(int i=0;i<dimension;i++){

		int counter = 1;

		for(int j=0;j<dimension;j++){

			 int k=0;

			 if((0<=j) && (j<=i)){
				 k=i-j;
			 }else{
				 k=dimension - counter;
				 counter++;
			 }

			 result[i] += f[j]*g[k];

		}
	}
}

int Encrypt_v0(unsigned long long* cipherText, unsigned long long* ss, unsigned long long* pk, unsigned long long* noise) {
    unsigned long long rpk_p2[dimension];
    unsigned long long msg_p2[dimension];
    unsigned long long pivot_p2[dimension];

    // r*pk en p2
    GenerateConvolution_v0(rpk_p2, pk, noise);
    ReduceBigModulo_v0(rpk_p2, rpk_p2, p2);

    for (int blk = 0; blk < numBlocks; blk++) {

        // Embed del bloque a p2
        for (int j = 0; j < dimension; j++) {
            uint8_t byte_val = (uint8_t) ss[blk*dimension + j];
            msg_p2[j] = embed_u8_to_p2(byte_val, p2);
        }

        // c = (rpk_p2 + msg_p2) mod p2
        AddArraysUIntLong_v0(pivot_p2, rpk_p2, msg_p2);
        ReduceBigModulo_v0(pivot_p2, pivot_p2, p2);

        // Escribir
        for (int j = 0; j < dimension; j++) {
            cipherText[blk*dimension + j] = pivot_p2[j];
        }
    }
    return 0;
}


void AddArraysUIntLong_v0(unsigned long long* result, unsigned long long* f, unsigned long long* g){
	for(int i=0;i<dimension;i++){
		result[i] = f[i] + g[i];
	}
}
