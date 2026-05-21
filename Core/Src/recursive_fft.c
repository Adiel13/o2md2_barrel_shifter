#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "common_defs.h"

/* recursive_fft - see common_defs.h for more details */
void recursive_fft(complex* a, complex* y, int n, int inv)
{
   complex w, wn, twiddle;
   complex* a0;
   complex* a1;
   complex* y0;
   complex* y1;
   int i, k;

   /* Base Case */
   if (n == 1)
   {
      y[0] = a[0];
      return;
   }

   /* Calculate principal nth root of unity (i.e. exp(2*PI*i/n)) */
   if (inv)
   {
      wn.r_complex = cos(-2*PI/(double)n);
      wn.i_complex = sin(-2*PI/(double)n);
   }
   else
   {
      wn.r_complex = cos(2*PI/(double)n);
      wn.i_complex = sin(2*PI/(double)n);
   }
   w.r_complex = 1.0;
   w.i_complex = 0.0;
   
   /* allocate memory for even/odd coefficients and corresponding FFTs */
   a0 = (complex*)malloc((n/2) * sizeof(complex));
   a1 = (complex*)malloc((n/2) * sizeof(complex));
   y0 = (complex*)malloc((n/2) * sizeof(complex));
   y1 = (complex*)malloc((n/2) * sizeof(complex));
   
   /* Extract even and odd coefficients */
   for (i = 0; i < (n/2); i++)
   {
      a0[i] = a[2*i];
      a1[i] = a[2*i+1];
   }

   /* Calculate 2 FFTs of size n/2 */
   recursive_fft(a0, y0, n/2, inv);
   recursive_fft(a1, y1, n/2, inv);
   
   /* Combine results from half-size FFTs */
   for (k = 0; k < (n/2); k++)
   {
      twiddle  = complex_mul(w, y1[k]);
      y[k]     = complex_add(y0[k], twiddle);
      y[k+n/2] = complex_sub(y0[k], twiddle);

      w = complex_mul(w, wn);
   }
   
   free(a0);
   free(a1);
   free(y0);
   free(y1);
   
   return;
}


#include <math.h>
#include <stdint.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

// Ajustá según tu máximo: para dimension<=64 => Nfft<=128, esto sobra
#define FFT_MAX 256

typedef struct { float r, i; } fcomplex;

static inline fcomplex fadd(fcomplex a, fcomplex b){ return (fcomplex){a.r+b.r, a.i+b.i}; }
static inline fcomplex fsub(fcomplex a, fcomplex b){ return (fcomplex){a.r-b.r, a.i-b.i}; }
static inline fcomplex fmul(fcomplex a, fcomplex b){
    return (fcomplex){a.r*b.r - a.i*b.i, a.r*b.i + a.i*b.r};
}

// bit-reversal in-place
static void bit_reverse(fcomplex *a, int n){
    int j = 0;
    for (int i = 1; i < n; i++){
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j){
            fcomplex t = a[i]; a[i] = a[j]; a[j] = t;
        }
    }
}

// FFT iterativa radix-2 (inverse=0->FFT, inverse=1->IFFT) — divide por n en IFFT
static void fft_iter(fcomplex *a, int n, int inverse){
    bit_reverse(a, n);

    for (int len = 2; len <= n; len <<= 1){
        float ang = (inverse ? -2.0f : 2.0f) * (float)M_PI / (float)len;
        fcomplex wlen = { cosf(ang), sinf(ang) };

        for (int i = 0; i < n; i += len){
            fcomplex w = {1.0f, 0.0f};
            int half = len >> 1;
            for (int j = 0; j < half; j++){
                fcomplex u = a[i + j];
                fcomplex v = fmul(a[i + j + half], w);
                a[i + j]         = fadd(u, v);
                a[i + j + half]  = fsub(u, v);
                w = fmul(w, wlen);
            }
        }
    }

    if (inverse){
        float invn = 1.0f / (float)n;
        for (int i = 0; i < n; i++){
            a[i].r *= invn;
            a[i].i *= invn;
        }
    }
}

// n = next power of two >= x
static int next_pow2(int x) {
    if (x <= 1) return 1;
    if (x > FFT_MAX) return FFT_MAX;  // 🔴 límite de seguridad
    int n = 1;
    while (n < x) n <<= 1;
    return n;
}



void ConvolutionFFT_M4(uint64_t *result,
                       const uint64_t *f,
                       const uint64_t *g,
                       int dimension)
{
    // 1) FFT lo bastante grande para convolución lineal
    const int need = 2 * dimension;
    const int Nfft = next_pow2(need);

    // 2) fallback si superas el máximo
    if (Nfft > FFT_MAX) {
        for (int i=0;i<dimension;i++) result[i]=0;
        for (int i=0;i<dimension;i++){
            uint64_t fi = f[i];
            for (int j=0;j<dimension;j++){
                int k = i + j;
                if (k >= dimension) k -= dimension;
                result[k] += fi * g[j];
            }
        }
        return;
    }

    // 3) Buffers estáticos (evita stack grande en M4)
    static fcomplex A[FFT_MAX];
    static fcomplex B[FFT_MAX];

    // 4) Carga y zero-padding
    for (int i = 0; i < Nfft; i++){
        A[i].r = (i < dimension) ? (float)f[i] : 0.0f;  A[i].i = 0.0f;
        B[i].r = (i < dimension) ? (float)g[i] : 0.0f;  B[i].i = 0.0f;
    }

    // 5) FFT directa
    fft_iter(A, Nfft, 0);
    fft_iter(B, Nfft, 0);

    // 6) Producto punto a punto en frecuencia
    for (int i = 0; i < Nfft; i++) A[i] = fmul(A[i], B[i]);

    // 7) IFFT (asegúrate que fft_iter inverse==1 divide por Nfft)
    fft_iter(A, Nfft, 1);

    // 8) Salida: limpiar y plegar (solo hasta 2*dimension-1)
    for (int i = 0; i < dimension; i++) result[i] = 0ULL;

    int upto = 2*dimension - 1;
    if (upto > Nfft) upto = Nfft; // por seguridad

    // Si tu IFFT NO normaliza, añade: const float invN = 1.0f / (float)Nfft;
    for (int i = 0; i < upto; i++){
        // float xr = A[i].r * invN; // <- SOLO si tu IFFT no normaliza
        float xr = A[i].r;
        int64_t val = (int64_t)lrintf(xr); // redondeo robusto
        int idx = (i < dimension) ? i : (i - dimension);
        result[idx] += (uint64_t)val;
    }
}
