/* ============================================================================
 *  openmp_ia.c  --  LINEA BASE PARALELA DE LA IA
 *  Proyecto Final - Programacion Paralela y Concurrente (D02)
 *
 *  Esta es la version que produjo la IA generativa al pedirle "paraleliza
 *  este codigo secuencial con OpenMP". Es una paralelizacion DIRECTA e
 *  ingenua: se agrega '#pragma omp parallel for' al bucle externo de cada
 *  tarea, con el planificador por defecto (static, sin chunk). No incluye
 *  todavia ninguna optimizacion manual (eso vive en optimizado.c).
 *
 *  Errores / cuellos de botella detectados en esta version (ver reporte):
 *    - Tarea A: el schedule 'static' reparte filas en bloques contiguos. Como
 *      el coste por pixel del Mandelbrot es muy desigual (interior vs exterior)
 *      hay un fuerte DESBALANCE DE CARGA: unos hilos terminan mucho antes que
 *      otros y se quedan ociosos.
 *    - No se controla la afinidad de hilos ni la vectorizacion del bucle
 *      interno de la convolucion.
 *
 *  Compilar:  gcc -O3 -march=native -fopenmp openmp_ia.c -o openmp_ia -lm
 *  Ejecutar:  OMP_NUM_THREADS=8 ./openmp_ia 7680 4320 1000 15
 * ==========================================================================*/
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <omp.h>

#define XMIN -2.5
#define XMAX  1.0
#define YMIN -1.25
#define YMAX  1.25

static inline void colorear(double mu, double maxiter, unsigned char *dst) {
    if (mu >= maxiter) { dst[0] = dst[1] = dst[2] = 0; return; }
    double t = sqrt(mu / maxiter);
    double f = 6.2831853 * t;
    dst[0] = (unsigned char)(127.5 * (1.0 + sin(f + 0.0)));
    dst[1] = (unsigned char)(127.5 * (1.0 + sin(f + 2.094)));
    dst[2] = (unsigned char)(127.5 * (1.0 + sin(f + 4.188)));
}

/* TAREA A paralelizada de forma ingenua: parallel for en el bucle de filas. */
static void generar_mandelbrot(unsigned char *img, int W, int H, int maxiter) {
    #pragma omp parallel for schedule(static)
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            double cr = XMIN + (XMAX - XMIN) * x / (double)W;
            double ci = YMIN + (YMAX - YMIN) * y / (double)H;
            double zr = 0.0, zi = 0.0, zr2 = 0.0, zi2 = 0.0;
            int it = 0;
            while (zr2 + zi2 <= 4.0 && it < maxiter) {
                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr; zi2 = zi * zi; it++;
            }
            double mu = it;
            if (it < maxiter) {
                double log_zn = log(zr2 + zi2) / 2.0;
                double nu = log(log_zn / log(2.0)) / log(2.0);
                mu = it + 1.0 - nu;
            }
            colorear(mu, maxiter, &img[(size_t)(y * W + x) * 3]);
        }
    }
}

static float *kernel_gaussiano(int R) {
    int k = 2 * R + 1;
    float *ker = (float *)malloc((size_t)k * k * sizeof(float));
    double sigma = R / 2.0, s2 = 2.0 * sigma * sigma, suma = 0.0;
    for (int j = -R; j <= R; j++)
        for (int i = -R; i <= R; i++) {
            double v = exp(-(i * i + j * j) / s2);
            ker[(j + R) * k + (i + R)] = (float)v; suma += v;
        }
    for (int i = 0; i < k * k; i++) ker[i] /= (float)suma;
    return ker;
}

/* TAREA B paralelizada de forma ingenua: parallel for en el bucle de filas. */
static void convolucion_gaussiana(const unsigned char *src, unsigned char *dst,
                                  int W, int H, const float *ker, int R) {
    int k = 2 * R + 1;
    #pragma omp parallel for schedule(static)
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            float ar = 0.f, ag = 0.f, ab = 0.f;
            for (int ky = -R; ky <= R; ky++) {
                int sy = y + ky;
                if (sy < 0) sy = 0; else if (sy >= H) sy = H - 1;
                const float *krow = &ker[(ky + R) * k];
                for (int kx = -R; kx <= R; kx++) {
                    int sx = x + kx;
                    if (sx < 0) sx = 0; else if (sx >= W) sx = W - 1;
                    const unsigned char *p = &src[(size_t)(sy * W + sx) * 3];
                    float w = krow[kx + R];
                    ar += w * p[0]; ag += w * p[1]; ab += w * p[2];
                }
            }
            unsigned char *o = &dst[(size_t)(y * W + x) * 3];
            o[0] = (unsigned char)(ar > 255.f ? 255.f : ar);
            o[1] = (unsigned char)(ag > 255.f ? 255.f : ag);
            o[2] = (unsigned char)(ab > 255.f ? 255.f : ab);
        }
    }
}

static void guardar_ppm(const char *ruta, const unsigned char *img, int W, int H) {
    FILE *f = fopen(ruta, "wb");
    if (!f) { perror("fopen"); return; }
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    fwrite(img, 1, (size_t)W * H * 3, f);
    fclose(f);
}

int main(int argc, char **argv) {
    int W = (argc > 1) ? atoi(argv[1]) : 7680;
    int H = (argc > 2) ? atoi(argv[2]) : 4320;
    int maxiter = (argc > 3) ? atoi(argv[3]) : 1000;
    int R = (argc > 4) ? atoi(argv[4]) : 15;

    printf("Hilos=%d  Resolucion=%dx%d  maxiter=%d  radio=%d\n",
           omp_get_max_threads(), W, H, maxiter, R);

    size_t npx = (size_t)W * H * 3;
    unsigned char *img = malloc(npx), *out = malloc(npx);
    if (!img || !out) { fprintf(stderr, "Sin memoria\n"); return 1; }

    double t0 = omp_get_wtime();
    generar_mandelbrot(img, W, H, maxiter);
    double t1 = omp_get_wtime();
    float *ker = kernel_gaussiano(R);
    convolucion_gaussiana(img, out, W, H, ker, R);
    double t2 = omp_get_wtime();

    printf("TAREA_A_mandelbrot_seg %.6f\n", t1 - t0);
    printf("TAREA_B_convolucion_seg %.6f\n", t2 - t1);
    printf("TOTAL_seg %.6f\n", t2 - t0);

    guardar_ppm("resultados/mandelbrot.ppm", img, W, H);
    guardar_ppm("resultados/mandelbrot_blur.ppm", out, W, H);
    free(ker); free(img); free(out);
    return 0;
}
