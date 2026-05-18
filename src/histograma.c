/* ============================================================================
 *  histograma.c  --  SINCRONIZACION: exclusion mutua vs reduction
 *  Proyecto Final - Programacion Paralela y Concurrente (D02), Seccion 4.
 *
 *  Calcula el histograma de luminancia (256 bins) de una imagen sintetica y
 *  compara CUATRO estrategias de acumulacion sobre el arreglo compartido:
 *
 *    1. SIN_SYNC   : hist[lum]++ sin proteccion. Hay condicion de carrera;
 *                    el total NO coincide con el numero de pixeles -> incorrecto.
 *    2. CRITICAL   : #pragma omp critical alrededor del incremento. Correcto
 *                    pero serializa TODO el bucle -> muy lento.
 *    3. ATOMIC     : #pragma omp atomic. Correcto; mas fino que critical pero
 *                    aun sufre contencion sobre los bins mas frecuentes.
 *    4. REDUCTION  : reduction(+:hist[:256]). Cada hilo acumula en copia
 *                    privada y se combinan al final -> sin contencion.
 *
 *  Compilar: gcc -O3 -march=native -fopenmp histograma.c -o histograma -lm
 *  Ejecutar: OMP_NUM_THREADS=8 ./histograma 40000000
 * ==========================================================================*/
#include <stdio.h>
#include <stdlib.h>
#include <omp.h>

static double medir(void) { return omp_get_wtime(); }

int main(int argc, char **argv) {
    size_t N = (argc > 1) ? strtoull(argv[1], NULL, 10) : 40000000ULL;
    printf("Hilos=%d  Pixeles=%zu\n", omp_get_max_threads(), N);

    /* Imagen sintetica: luminancia pseudoaleatoria en [0,255] */
    unsigned char *lum = malloc(N);
    unsigned int seed = 12345;
    for (size_t i = 0; i < N; i++) { seed = seed*1103515245u+12345u; lum[i]=(seed>>16)&0xFF; }

    long hist[256];
    double t;

    /* 1. SIN sincronizacion (carrera de datos -> resultado incorrecto) */
    for (int i=0;i<256;i++) hist[i]=0;
    t = medir();
    #pragma omp parallel for
    for (size_t i = 0; i < N; i++) hist[lum[i]]++;   /* RACE */
    double t_race = medir()-t;
    long total_race=0; for(int i=0;i<256;i++) total_race+=hist[i];

    /* 2. CRITICAL */
    for (int i=0;i<256;i++) hist[i]=0;
    t = medir();
    #pragma omp parallel for
    for (size_t i = 0; i < N; i++) {
        #pragma omp critical
        hist[lum[i]]++;
    }
    double t_crit = medir()-t;
    long total_crit=0; for(int i=0;i<256;i++) total_crit+=hist[i];

    /* 3. ATOMIC */
    for (int i=0;i<256;i++) hist[i]=0;
    t = medir();
    #pragma omp parallel for
    for (size_t i = 0; i < N; i++) {
        #pragma omp atomic
        hist[lum[i]]++;
    }
    double t_atom = medir()-t;
    long total_atom=0; for(int i=0;i<256;i++) total_atom+=hist[i];

    /* 4. REDUCTION */
    for (int i=0;i<256;i++) hist[i]=0;
    t = medir();
    #pragma omp parallel for reduction(+:hist[:256])
    for (size_t i = 0; i < N; i++) hist[lum[i]]++;
    double t_red = medir()-t;
    long total_red=0; for(int i=0;i<256;i++) total_red+=hist[i];

    printf("metodo,tiempo_seg,total_contado,correcto(esperado=%zu)\n", N);
    printf("sin_sync,%.6f,%ld,%s\n", t_race, total_race, total_race==(long)N?"si":"NO");
    printf("critical,%.6f,%ld,%s\n", t_crit, total_crit, total_crit==(long)N?"si":"NO");
    printf("atomic,%.6f,%ld,%s\n",   t_atom, total_atom, total_atom==(long)N?"si":"NO");
    printf("reduction,%.6f,%ld,%s\n",t_red,  total_red,  total_red==(long)N?"si":"NO");

    free(lum);
    return 0;
}
