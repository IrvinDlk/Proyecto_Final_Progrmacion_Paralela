# ============================================================================
#  Makefile - Proyecto Final Programacion Paralela y Concurrente (D02)
#  Compila las tres etapas (secuencial, linea base IA, optimizado) y los
#  experimentos de la Seccion 4 (histograma, false sharing).
# ============================================================================
CC      = gcc
# -march=native habilita AVX/AVX2/AVX-512 del procesador local (necesario para
#  que el compilador vectorice el bucle SPMD). Ajustar si se compila en otra CPU.
CFLAGS  = -O3 -march=native -fopenmp
LDLIBS  = -lm
SRC     = src

# Reporte de vectorizacion: muestra que bucles vectorizo el compilador.
VECFLAGS = -fopt-info-vec

all: secuencial openmp_ia optimizado optimizado_escalar optimizado_novec \
     histograma false_sharing

# (1) Linea base secuencial
secuencial: $(SRC)/secuencial.c
	$(CC) -O3 -march=native $< -o $@ $(LDLIBS)

# (2) Linea base paralela de la IA
openmp_ia: $(SRC)/openmp_ia.c
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

# (3-5) Optimizado con SPMD/SIMD activado. Guarda el reporte de vectorizacion.
optimizado: $(SRC)/optimizado.c
	$(CC) $(CFLAGS) -DUSAR_SIMD $(VECFLAGS) $< -o $@ $(LDLIBS) 2> resultados/vectorizacion.txt

# Variante escalar (autovectorizacion del compilador permitida).
optimizado_escalar: $(SRC)/optimizado.c
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

# Variante SIN vectorizacion alguna, para contrastar el efecto de SPMD.
optimizado_novec: $(SRC)/optimizado.c
	$(CC) $(CFLAGS) -fno-tree-vectorize $< -o $@ $(LDLIBS)

# (4) Experimentos de sincronizacion
histograma: $(SRC)/histograma.c
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

false_sharing: $(SRC)/false_sharing.c
	$(CC) $(CFLAGS) $< -o $@

clean:
	rm -f secuencial openmp_ia optimizado optimizado_escalar optimizado_novec \
	      histograma false_sharing
	rm -f resultados/*.ppm

.PHONY: all clean
