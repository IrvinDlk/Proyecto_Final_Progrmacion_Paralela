# Proyecto Final — Programación Paralela y Concurrente (D02)

Pipeline en C + OpenMP que (A) genera una imagen de ultra-alta resolución del
**Conjunto de Mandelbrot** y (B) le aplica un **filtro de convolución 2D pesado**
(desenfoque Gaussiano no separable de radio amplio), con un estudio completo de
paralelización: balanceo de carga, sincronización, false sharing, vectorización
SPMD y afinidad de hilos.

## Estructura

```
src/
  secuencial.c     # (1) Línea base puramente secuencial
  openmp_ia.c      # (2) Línea base paralela "de la IA" (OpenMP ingenuo)
  optimizado.c     # (3,5) schedule(runtime) + convolución SPMD/SIMD + afinidad
  histograma.c     # (4) histograma: sin_sync vs critical vs atomic vs reduction
  false_sharing.c  # (4) demostración de false sharing (contiguo vs padding)
scripts/
  bench.sh         # arnés de benchmarks -> genera CSVs en resultados/
  graficar.py      # genera las figuras del reporte a partir de los CSVs
resultados/        # imágenes, CSVs y figuras (.png)
reporte/           # reporte técnico
Makefile
```

## Requisitos
- GCC con soporte OpenMP (`gcc -fopenmp`), Make.
- Python 3 con `matplotlib` y `numpy` para las gráficas.

## Compilar
```bash
make            # compila todas las etapas y variantes
```
`make` genera además `resultados/vectorizacion.txt` con el reporte
`-fopt-info-vec` que **demuestra que el bucle interno de la convolución se
vectorizó** (buscar "loop vectorized").

## Reproducir todas las mediciones (en TU máquina multinúcleo)
```bash
./scripts/bench.sh          # barre hilos, schedulers, chunk, SIMD, afinidad
python3 scripts/graficar.py # produce las .png del reporte
```
Parámetros configurables por variables de entorno (con sus valores por defecto):
`W=7680 H=4320 MAXITER=1000 RADIO=15 REPS=3`. Para una corrida rápida:
```bash
W=3840 H=2160 REPS=2 ./scripts/bench.sh
```

## Ejecutar componentes por separado
```bash
# Tarea A+B secuencial 8K
./secuencial 7680 4320 1000 15

# Optimizado con planificador dynamic y chunk 16, 8 hilos
OMP_NUM_THREADS=8 OMP_SCHEDULE="dynamic,16" ./optimizado 7680 4320 1000 15

# Afinidad: anclar hilos a núcleos físicos (puntos extra)
OMP_NUM_THREADS=8 OMP_PROC_BIND=close OMP_PLACES=cores ./optimizado 7680 4320 1000 15

# Sincronización y false sharing
OMP_NUM_THREADS=8 ./histograma 33177600
OMP_NUM_THREADS=8 ./false_sharing
```

## Salidas
- `resultados/mandelbrot.ppm` — fractal generado (Tarea A).
- `resultados/mandelbrot_blur.ppm` — fractal con el filtro Gaussiano (Tarea B).
- `resultados/*.csv` — datos crudos de cada experimento.
- `resultados/*.png` — figuras del reporte.

> Convertir PPM a PNG si se desea: `convert imagen.ppm imagen.png` (ImageMagick)
> o con Python/Pillow.

## Nota sobre el hardware de medición
Las gráficas de escalamiento (tiempo vs hilos, speedup, false sharing, afinidad)
**deben generarse en una máquina con varios núcleos físicos**. En un sistema de
1 núcleo los fenómenos de paralelismo no se manifiestan.
