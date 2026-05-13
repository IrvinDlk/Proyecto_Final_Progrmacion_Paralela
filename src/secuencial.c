/* ============================================================================
 *  secuencial.c  --  LINEA BASE PURAMENTE SECUENCIAL
 *  Proyecto Final - Programacion Paralela y Concurrente (D02)
 *
 *  Tarea A: Genera una imagen de ultra-alta resolucion (por defecto 8K,
 *           7680x4320) del Conjunto de Mandelbrot con coloreado suave.
 *  Tarea B: Aplica un filtro de convolucion 2D PESADO (desenfoque Gaussiano
 *           NO separable de radio amplio) sobre la imagen generada.
 *
 *  No usa OpenMP ni ningun tipo de paralelismo. Sirve como referencia de
 *  correctitud y como denominador para calcular el Speedup.
 *
 *  Compilar:  gcc -O3 -march=native secuencial.c -o secuencial -lm
 *  Ejecutar:  ./secuencial [ancho] [alto] [maxiter] [radio_blur]
 *  Ejemplo 8K:./secuencial 7680 4320 1000 15
 * ==========================================================================*/
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include <string.h>

/* ---- Reloj monotonico de alta resolucion (segundos en double) ---- */
static double ahora(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

/* ---- Plano complejo (ventana clasica del conjunto de Mandelbrot) ---- */
#define XMIN -2.5
#define XMAX  1.0
#define YMIN -1.25
#define YMAX  1.25

/* ----------------------------------------------------------------------------
 * Coloreado suave (smooth / continuous coloring).
 * A partir del numero (fraccionario) de iteraciones de escape genera un color
 * RGB usando una paleta sinusoidal. Se escribe directo en dst (3 bytes).
 * --------------------------------------------------------------------------*/
static inline void colorear(double mu, double maxiter,
                            unsigned char *dst) {
    if (mu >= maxiter) {                 /* punto dentro del conjunto -> negro */
        dst[0] = dst[1] = dst[2] = 0;
        return;
    }
    /* Paleta sinusoidal sobre la raiz del conteo suave: realza las bandas
     * exteriores y produce un degradado multicolor clasico. */
    double t = sqrt(mu / maxiter);
    double f = 6.2831853 * t;             /* 2*pi*t */
    dst[0] = (unsigned char)(127.5 * (1.0 + sin(f + 0.0)));
    dst[1] = (unsigned char)(127.5 * (1.0 + sin(f + 2.094)));  /* +120 grados */
    dst[2] = (unsigned char)(127.5 * (1.0 + sin(f + 4.188)));  /* +240 grados */
}

/* ----------------------------------------------------------------------------
 * TAREA A: generacion del fractal de Mandelbrot.
 * Para cada pixel calcula cuantas iteraciones tarda z = z^2 + c en escapar.
 * El coste por pixel es MUY desigual: los pixeles dentro del conjunto agotan
 * 'maxiter' iteraciones, mientras que los del exterior escapan rapido. Este
 * desbalance es la razon por la que el scheduler 'static' rinde mal mas tarde.
 * --------------------------------------------------------------------------*/
static void generar_mandelbrot(unsigned char *img, int W, int H, int maxiter) {
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            double cr = XMIN + (XMAX - XMIN) * x / (double)W;
            double ci = YMIN + (YMAX - YMIN) * y / (double)H;
            double zr = 0.0, zi = 0.0;
            int it = 0;
            double zr2 = 0.0, zi2 = 0.0;
            while (zr2 + zi2 <= 4.0 && it < maxiter) {
                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                it++;
            }
            double mu = it;
            if (it < maxiter) {          /* suavizado logaritmico del escape */
                double log_zn = log(zr2 + zi2) / 2.0;
                double nu = log(log_zn / log(2.0)) / log(2.0);
                mu = it + 1.0 - nu;
            }
            colorear(mu, maxiter, &img[(size_t)(y * W + x) * 3]);
        }
    }
}

/* ----------------------------------------------------------------------------
 * Construye un kernel Gaussiano 2D de radio R (tamano (2R+1)x(2R+1)),
 * normalizado para que la suma de pesos sea 1.0.
 * --------------------------------------------------------------------------*/
static float *kernel_gaussiano(int R) {
    int k = 2 * R + 1;
    float *ker = (float *)malloc((size_t)k * k * sizeof(float));
    double sigma = R / 2.0;
    double s2 = 2.0 * sigma * sigma;
    double suma = 0.0;
    for (int j = -R; j <= R; j++)
        for (int i = -R; i <= R; i++) {
            double v = exp(-(i * i + j * j) / s2);
            ker[(j + R) * k + (i + R)] = (float)v;
            suma += v;
        }
    for (int i = 0; i < k * k; i++) ker[i] /= (float)suma;
    return ker;
}

/* ----------------------------------------------------------------------------
 * TAREA B: convolucion 2D directa (NO separable) -> filtro pesado.
 * Coste por pixel = (2R+1)^2 multiplicaciones por canal. Con R=15 son
 * 961 multiplicaciones * 3 canales por pixel. El bucle interno (sobre kx)
 * recorre memoria contigua y es el candidato natural a vectorizar (SPMD).
 * --------------------------------------------------------------------------*/
static void convolucion_gaussiana(const unsigned char *src, unsigned char *dst,
                                  int W, int H, const float *ker, int R) {
    int k = 2 * R + 1;
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            float ar = 0.f, ag = 0.f, ab = 0.f;
            for (int ky = -R; ky <= R; ky++) {
                int sy = y + ky;
                if (sy < 0) sy = 0; else if (sy >= H) sy = H - 1; /* clamp */
                const float *krow = &ker[(ky + R) * k];
                for (int kx = -R; kx <= R; kx++) {
                    int sx = x + kx;
                    if (sx < 0) sx = 0; else if (sx >= W) sx = W - 1;
                    const unsigned char *p = &src[(size_t)(sy * W + sx) * 3];
                    float w = krow[kx + R];
                    ar += w * p[0];
                    ag += w * p[1];
                    ab += w * p[2];
                }
            }
            unsigned char *o = &dst[(size_t)(y * W + x) * 3];
            o[0] = (unsigned char)(ar > 255.f ? 255.f : ar);
            o[1] = (unsigned char)(ag > 255.f ? 255.f : ag);
            o[2] = (unsigned char)(ab > 255.f ? 255.f : ab);
        }
    }
}

/* ---- Escribe imagen en formato PPM binario (P6), sin dependencias ---- */
static void guardar_ppm(const char *ruta, const unsigned char *img,
                        int W, int H) {
    FILE *f = fopen(ruta, "wb");
    if (!f) { perror("fopen"); return; }
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    fwrite(img, 1, (size_t)W * H * 3, f);
    fclose(f);
}

int main(int argc, char **argv) {
    int   W       = (argc > 1) ? atoi(argv[1]) : 7680;  /* 8K por defecto */
    int   H       = (argc > 2) ? atoi(argv[2]) : 4320;
    int   maxiter = (argc > 3) ? atoi(argv[3]) : 1000;
    int   R       = (argc > 4) ? atoi(argv[4]) : 15;    /* radio del blur  */

    printf("Resolucion: %dx%d  maxiter=%d  radio_blur=%d (kernel %dx%d)\n",
           W, H, maxiter, R, 2 * R + 1, 2 * R + 1);

    size_t npx = (size_t)W * H * 3;
    unsigned char *img = (unsigned char *)malloc(npx);
    unsigned char *out = (unsigned char *)malloc(npx);
    if (!img || !out) { fprintf(stderr, "Sin memoria\n"); return 1; }

    double t0 = ahora();
    generar_mandelbrot(img, W, H, maxiter);
    double t1 = ahora();
    float *ker = kernel_gaussiano(R);
    convolucion_gaussiana(img, out, W, H, ker, R);
    double t2 = ahora();

    /* Salida CSV-friendly para el arnes de benchmarks */
    printf("TAREA_A_mandelbrot_seg %.6f\n", t1 - t0);
    printf("TAREA_B_convolucion_seg %.6f\n", t2 - t1);
    printf("TOTAL_seg %.6f\n", t2 - t0);

    guardar_ppm("resultados/mandelbrot.ppm", img, W, H);
    guardar_ppm("resultados/mandelbrot_blur.ppm", out, W, H);

    free(ker); free(img); free(out);
    return 0;
}
