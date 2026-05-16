/* ============================================================================
 *  optimizado.c  --  VERSION CON OPTIMIZACIONES MANUALES DE OpenMP
 *  Proyecto Final - Programacion Paralela y Concurrente (D02)
 *
 *  Sobre la linea base de la IA se aplican las siguientes mejoras manuales:
 *
 *  (3) BALANCEO DE CARGA: la Tarea A usa 'schedule(runtime)'. Asi el
 *      planificador (static/dynamic/guided) y el chunk size se eligen SIN
 *      recompilar, mediante la variable de entorno OMP_SCHEDULE. Esto permite
 *      barrer empiricamente todas las combinaciones desde bench.sh.
 *
 *  (5) SPMD / VECTORIZACION: la imagen se procesa en disposicion PLANAR
 *      (tres planos float R, G, B). El bucle MAS INTERNO de la convolucion
 *      recorre memoria contigua de un solo plano, y se fuerza su vectorizacion
 *      con '#pragma omp simd reduction(+:acc)'. Se compila con -DUSAR_SIMD para
 *      activarlo; sin esa bandera el mismo codigo queda escalar, permitiendo
 *      comparar. La vectorizacion real se verifica con -fopt-info-vec.
 *
 *  (5-extra) AFINIDAD: el programa reporta la politica de binding activa
 *      (OMP_PROC_BIND / OMP_PLACES) para correlacionarla con el rendimiento
 *      de cache L1/L2.
 *
 *  El histograma de colores y el experimento de false sharing viven en sus
 *  propios archivos (histograma.c, false_sharing.c) para la Seccion 4.
 *
 *  Compilar (vectorizado):
 *     gcc -O3 -march=native -fopenmp -DUSAR_SIMD optimizado.c -o optimizado -lm
 *  Compilar (escalar, para comparar):
 *     gcc -O3 -march=native -fopenmp optimizado.c -o optimizado_escalar -lm
 *  Ejecutar:
 *     OMP_NUM_THREADS=8 OMP_SCHEDULE="dynamic,16" ./optimizado 7680 4320 1000 15
 * ==========================================================================*/
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <omp.h>

#define XMIN -2.5
#define XMAX  1.0
#define YMIN -1.25
#define YMAX  1.25

static inline void colorear(double mu, double maxiter,
                            float *pr, float *pg, float *pb, size_t idx) {
    if (mu >= maxiter) { pr[idx] = pg[idx] = pb[idx] = 0.f; return; }
    double t = sqrt(mu / maxiter);
    double f = 6.2831853 * t;
    pr[idx] = (float)(127.5 * (1.0 + sin(f + 0.0)));
    pg[idx] = (float)(127.5 * (1.0 + sin(f + 2.094)));
    pb[idx] = (float)(127.5 * (1.0 + sin(f + 4.188)));
}

/* TAREA A con schedule(runtime): el planificador se decide via OMP_SCHEDULE. */
static void generar_mandelbrot(float *pr, float *pg, float *pb,
                               int W, int H, int maxiter) {
    #pragma omp parallel for schedule(runtime)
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
            colorear(mu, maxiter, pr, pg, pb, (size_t)y * W + x);
        }
    }
}

static float *kernel_1d_gauss(int R) {
    /* kernel 2D completo (no separable) almacenado en fila mayor */
    int k = 2 * R + 1;
    float *ker = malloc((size_t)k * k * sizeof(float));
    double sigma = R / 2.0, s2 = 2.0 * sigma * sigma, suma = 0.0;
    for (int j = -R; j <= R; j++)
        for (int i = -R; i <= R; i++) {
            double v = exp(-(i * i + j * j) / s2);
            ker[(j + R) * k + (i + R)] = (float)v; suma += v;
        }
    for (int i = 0; i < k * k; i++) ker[i] /= (float)suma;
    return ker;
}

/* ----------------------------------------------------------------------------
 * Convolucion sobre UN plano (float, contiguo). El bucle interno (kx) recorre
 * memoria contigua => se fuerza la vectorizacion SPMD con '#pragma omp simd'.
 * 'restrict' le promete al compilador que src y dst no se solapan, requisito
 * habitual para que autorice la vectorizacion sin versionado por aliasing.
 * --------------------------------------------------------------------------*/
static void convolucion_plano(const float *restrict src, float *restrict dst,
                              int W, int H, const float *restrict ker, int R) {
    int k = 2 * R + 1;
    #pragma omp parallel for schedule(runtime)
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            float acc = 0.f;
            for (int ky = -R; ky <= R; ky++) {
                int sy = y + ky;
                if (sy < 0) sy = 0; else if (sy >= H) sy = H - 1;
                const float *srow = &src[(size_t)sy * W];
                const float *krow = &ker[(ky + R) * k];
                /* ---- BUCLE MAS INTERNO: vectorizacion SPMD ---- */
#ifdef USAR_SIMD
                #pragma omp simd reduction(+:acc)
#endif
                for (int kx = -R; kx <= R; kx++) {
                    int sx = x + kx;
                    if (sx < 0) sx = 0; else if (sx >= W) sx = W - 1;
                    acc += krow[kx + R] * srow[sx];
                }
            }
            dst[(size_t)y * W + x] = acc > 255.f ? 255.f : acc;
        }
    }
}

/* ----------------------------------------------------------------------------
 * Histograma de LUMINANCIA (256 bins) calculado con la clausula reduction.
 * Cada hilo acumula en una copia privada del arreglo y OpenMP las combina al
 * final: sin exclusion mutua y sin false sharing. (La comparacion contra
 * atomic/critical esta en histograma.c.)
 * --------------------------------------------------------------------------*/
static void histograma_reduction(const float *pr, const float *pg,
                                  const float *pb, size_t npx,
                                  long hist[256]) {
    for (int i = 0; i < 256; i++) hist[i] = 0;
    #pragma omp parallel for reduction(+:hist[:256]) schedule(static)
    for (size_t i = 0; i < npx; i++) {
        int lum = (int)(0.299f * pr[i] + 0.587f * pg[i] + 0.114f * pb[i]);
        if (lum < 0) lum = 0; else if (lum > 255) lum = 255;
        hist[lum]++;
    }
}

static void guardar_ppm_planar(const char *ruta, const float *pr,
                               const float *pg, const float *pb,
                               int W, int H) {
    FILE *f = fopen(ruta, "wb");
    if (!f) { perror("fopen"); return; }
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    size_t npx = (size_t)W * H;
    unsigned char *buf = malloc(npx * 3);
    for (size_t i = 0; i < npx; i++) {
        buf[i*3+0] = (unsigned char)pr[i];
        buf[i*3+1] = (unsigned char)pg[i];
        buf[i*3+2] = (unsigned char)pb[i];
    }
    fwrite(buf, 1, npx * 3, f);
    free(buf); fclose(f);
}

static const char *nombre_bind(omp_proc_bind_t b) {
    switch (b) {
        case omp_proc_bind_false:  return "false";
        case omp_proc_bind_true:   return "true";
        case omp_proc_bind_master: return "master";
        case omp_proc_bind_close:  return "close";
        case omp_proc_bind_spread: return "spread";
        default:                   return "desconocido";
    }
}

int main(int argc, char **argv) {
    int W = (argc > 1) ? atoi(argv[1]) : 7680;
    int H = (argc > 2) ? atoi(argv[2]) : 4320;
    int maxiter = (argc > 3) ? atoi(argv[3]) : 1000;
    int R = (argc > 4) ? atoi(argv[4]) : 15;

    omp_sched_t sched; int chunk;
    omp_get_schedule(&sched, &chunk);
    printf("Hilos=%d  Resolucion=%dx%d  maxiter=%d  radio=%d\n",
           omp_get_max_threads(), W, H, maxiter, R);
    printf("AFINIDAD proc_bind=%s  num_places=%d\n",
           nombre_bind(omp_get_proc_bind()), omp_get_num_places());
#ifdef USAR_SIMD
    printf("SIMD=activado\n");
#else
    printf("SIMD=desactivado\n");
#endif

    size_t npx = (size_t)W * H;
    float *pr = malloc(npx*sizeof(float)), *pg = malloc(npx*sizeof(float));
    float *pb = malloc(npx*sizeof(float));
    float *qr = malloc(npx*sizeof(float)), *qg = malloc(npx*sizeof(float));
    float *qb = malloc(npx*sizeof(float));
    if (!pr||!pg||!pb||!qr||!qg||!qb){fprintf(stderr,"Sin memoria\n");return 1;}

    double t0 = omp_get_wtime();
    generar_mandelbrot(pr, pg, pb, W, H, maxiter);
    double t1 = omp_get_wtime();

    float *ker = kernel_1d_gauss(R);
    convolucion_plano(pr, qr, W, H, ker, R);
    convolucion_plano(pg, qg, W, H, ker, R);
    convolucion_plano(pb, qb, W, H, ker, R);
    double t2 = omp_get_wtime();

    long hist[256];
    histograma_reduction(qr, qg, qb, npx, hist);
    double t3 = omp_get_wtime();

    printf("TAREA_A_mandelbrot_seg %.6f\n", t1 - t0);
    printf("TAREA_B_convolucion_seg %.6f\n", t2 - t1);
    printf("HISTOGRAMA_seg %.6f\n", t3 - t2);
    printf("TOTAL_seg %.6f\n", t3 - t0);

    /* verificacion: suma del histograma debe igualar el numero de pixeles */
    long total = 0; for (int i = 0; i < 256; i++) total += hist[i];
    printf("HIST_check_total_pixeles %ld (esperado %zu)\n", total, npx);

    guardar_ppm_planar("resultados/mandelbrot_blur.ppm", qr, qg, qb, W, H);
    guardar_ppm_planar("resultados/mandelbrot.ppm", pr, pg, pb, W, H);

    free(ker);
    free(pr); free(pg); free(pb); free(qr); free(qg); free(qb);
    return 0;
}
