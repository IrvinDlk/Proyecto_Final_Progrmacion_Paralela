/* ============================================================================
 *  false_sharing.c  --  DEMOSTRACION DEL FALSE SHARING
 *  Proyecto Final - Programacion Paralela y Concurrente (D02), Seccion 4.
 *
 *  Cada hilo incrementa MUCHAS veces su propio contador dentro de un arreglo
 *  compartido. Se comparan dos disposiciones de memoria:
 *
 *    A) CONTIGUO: long contador[T]. Varios contadores caben en la MISMA linea
 *       de cache (64 bytes / 8 longs). Aunque cada hilo escribe SOLO su
 *       posicion, el protocolo de coherencia invalida la linea completa en los
 *       demas nucleos en cada escritura => FALSE SHARING => mucho mas lento.
 *
 *    B) CON PADDING: cada contador se alinea a su propia linea de cache (64 B)
 *       con una estructura rellena. Cada hilo escribe en una linea distinta,
 *       no hay invalidaciones cruzadas => sin false sharing => rapido.
 *
 *  NOTA: el fenomeno solo se manifiesta con 2 o mas NUCLEOS FISICOS. En una
 *  maquina de 1 nucleo ambos tiempos seran practicamente iguales.
 *
 *  Compilar: gcc -O3 -march=native -fopenmp false_sharing.c -o false_sharing
 *  Ejecutar: OMP_NUM_THREADS=8 ./false_sharing
 * ==========================================================================*/
#include <stdio.h>
#include <stdlib.h>
#include <omp.h>

#define ITERS 200000000L   /* incrementos por hilo */

/* Estructura rellenada para ocupar una linea de cache completa (64 bytes) */
typedef struct { long valor; char pad[64 - sizeof(long)]; } ContadorPad;

int main(void) {
    int T = omp_get_max_threads();
    printf("Hilos=%d  iteraciones_por_hilo=%ld\n", T, ITERS);

    /* El acceso 'volatile' obliga a leer/escribir en memoria en CADA iteracion
     * (impide que el compilador colapse el bucle a 'contador += ITERS'). Asi se
     * genera trafico real de coherencia de cache y el false sharing se mide. */

    /* ---------- A) Contadores contiguos (con false sharing) ---------- */
    long *cont = calloc(T, sizeof(long));
    double t0 = omp_get_wtime();
    #pragma omp parallel
    {
        int id = omp_get_thread_num();
        volatile long *c = &cont[id];
        for (long i = 0; i < ITERS; i++) (*c)++;   /* false sharing */
    }
    double t_fs = omp_get_wtime() - t0;

    /* ---------- B) Contadores con padding (sin false sharing) ---------- */
    ContadorPad *contp = calloc(T, sizeof(ContadorPad));
    double t1 = omp_get_wtime();
    #pragma omp parallel
    {
        int id = omp_get_thread_num();
        volatile long *c = &contp[id].valor;
        for (long i = 0; i < ITERS; i++) (*c)++;
    }
    double t_pad = omp_get_wtime() - t1;

    /* (uso de los resultados para que el optimizador no elimine los bucles) */
    long s1=0,s2=0; for(int i=0;i<T;i++){s1+=cont[i];s2+=contp[i].valor;}

    printf("sizeof(ContadorPad)=%zu bytes (debe ser multiplo de 64)\n",
           sizeof(ContadorPad));
    printf("caso,tiempo_seg\n");
    printf("contiguo_false_sharing,%.6f\n", t_fs);
    printf("padding_sin_false_sharing,%.6f\n", t_pad);
    printf("speedup_padding,%.2fx\n", t_fs / t_pad);
    printf("(checksum %ld %ld)\n", s1, s2);

    free(cont); free(contp);
    return 0;
}
