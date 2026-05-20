#!/usr/bin/env bash
# ============================================================================
#  bench.sh - Arnes de benchmarks del Proyecto Final (D02)
#
#  Corre TODAS las mediciones que pide el reporte y genera archivos CSV en
#  resultados/. Ejecutalo en TU maquina multinucleo (no en una de 1 nucleo).
#
#  Uso:   ./scripts/bench.sh
#  Config: edita las variables de abajo (resolucion, nucleos, repeticiones).
#
#  Detecta automaticamente el numero de nucleos logicos. Recuerda compilar
#  primero con:  make
# ============================================================================
set -u
cd "$(dirname "$0")/.."          # raiz del proyecto

# ---------------- Parametros (ajusta a tu hardware/tiempo disponible) -------
W=${W:-7680}                     # ancho  (8K). Usa 3840 si tarda demasiado.
H=${H:-4320}                     # alto
MAXITER=${MAXITER:-1000}
RADIO=${RADIO:-15}
REPS=${REPS:-3}                  # repeticiones por punto (se toma el minimo)

# nucleos logicos del sistema; el barrido va de 1 hasta 2x ese valor
NLOG=$(nproc)
MAXHILOS=$(( NLOG * 2 ))
echo "Nucleos logicos detectados: $NLOG  -> barrido de 1 a $MAXHILOS hilos"
echo "Resolucion: ${W}x${H}  maxiter=$MAXITER  radio=$RADIO  reps=$REPS"

mkdir -p resultados

# Funcion: extrae un campo de tipo "ETIQUETA valor" de la salida del programa
campo() { grep "^$2 " <<<"$1" | awk '{print $2}'; }

# Toma el MINIMO de REPS ejecuciones de un comando, devolviendo TOTAL_seg y
# tambien A y B por separado (se pasan por nameref no; se imprimen).
min_run() {                       # $1 = comando completo
    local best_t="" best_a="" best_b="" out a b t
    for ((r=0;r<REPS;r++)); do
        out=$(eval "$1")
        a=$(campo "$out" TAREA_A_mandelbrot_seg)
        b=$(campo "$out" TAREA_B_convolucion_seg)
        t=$(campo "$out" TOTAL_seg)
        if [[ -z "$best_t" ]] || awk "BEGIN{exit !($t<$best_t)}"; then
            best_t=$t; best_a=$a; best_b=$b
        fi
    done
    echo "$best_a $best_b $best_t"
}

# =====================================================================
# EXPERIMENTO 1: Tiempo y Speedup vs numero de hilos (version optimizada)
#   schedule fijo = dynamic,16 (uno razonable); barrido 1..2N hilos.
#   Tambien mide el secuencial puro para el denominador del speedup.
# =====================================================================
echo "==> Experimento 1: tiempo vs hilos"
SEQ=$(min_run "./secuencial $W $H $MAXITER $RADIO")
SEQ_TOTAL=$(awk '{print $3}' <<<"$SEQ")
echo "Tiempo secuencial (T1 real, 1 nucleo sin OpenMP): $SEQ_TOTAL s"

CSV1=resultados/tiempo_vs_hilos.csv
echo "hilos,tiempo_A,tiempo_B,tiempo_total,speedup,eficiencia" > "$CSV1"
for ((p=1;p<=MAXHILOS;p++)); do
    res=$(min_run "OMP_NUM_THREADS=$p OMP_SCHEDULE='dynamic,16' ./optimizado $W $H $MAXITER $RADIO")
    a=$(awk '{print $1}' <<<"$res"); b=$(awk '{print $2}' <<<"$res"); t=$(awk '{print $3}' <<<"$res")
    sp=$(awk "BEGIN{printf \"%.4f\", $SEQ_TOTAL/$t}")
    ef=$(awk "BEGIN{printf \"%.4f\", $SEQ_TOTAL/$t/$p}")
    echo "$p,$a,$b,$t,$sp,$ef" >> "$CSV1"
    echo "  hilos=$p total=${t}s speedup=${sp}"
done

# =====================================================================
# EXPERIMENTO 2: Comparacion de planificadores y chunk size (Tarea A)
#   Se fija el numero de hilos = NLOG y se barren static/dynamic/guided
#   con varios chunk sizes.
# =====================================================================
echo "==> Experimento 2: planificadores (hilos=$NLOG)"
CSV2=resultados/schedulers.csv
echo "scheduler,chunk,tiempo_total" > "$CSV2"
for sched in static dynamic guided; do
    for chunk in 1 8 16 64 256 1024; do
        res=$(min_run "OMP_NUM_THREADS=$NLOG OMP_SCHEDULE='${sched},${chunk}' ./optimizado $W $H $MAXITER $RADIO")
        t=$(awk '{print $3}' <<<"$res")
        echo "$sched,$chunk,$t" >> "$CSV2"
        echo "  $sched,$chunk -> ${t}s"
    done
done

# =====================================================================
# EXPERIMENTO 3: Histograma - sincronizacion (hilos=NLOG)
# =====================================================================
echo "==> Experimento 3: histograma (sincronizacion)"
OMP_NUM_THREADS=$NLOG ./histograma $((W*H)) | tee resultados/histograma.csv

# =====================================================================
# EXPERIMENTO 4: False sharing (hilos=NLOG)
# =====================================================================
echo "==> Experimento 4: false sharing"
OMP_NUM_THREADS=$NLOG ./false_sharing | tee resultados/false_sharing.csv

# =====================================================================
# EXPERIMENTO 5: SPMD/vectorizacion - SIMD vs escalar vs sin-vectorizar
# =====================================================================
echo "==> Experimento 5: efecto de la vectorizacion SPMD (Tarea B), hilos=$NLOG"
CSV5=resultados/vectorizacion_tiempos.csv
echo "version,tiempo_B" > "$CSV5"
for bin in optimizado optimizado_escalar optimizado_novec; do
    res=$(min_run "OMP_NUM_THREADS=$NLOG OMP_SCHEDULE='dynamic,16' ./$bin $W $H $MAXITER $RADIO")
    b=$(awk '{print $2}' <<<"$res")
    echo "$bin,$b" >> "$CSV5"
    echo "  $bin -> Tarea B = ${b}s"
done

# =====================================================================
# EXPERIMENTO 6 (extra): Afinidad OMP_PROC_BIND / OMP_PLACES
# =====================================================================
echo "==> Experimento 6 (extra): afinidad"
CSV6=resultados/afinidad.csv
echo "config,tiempo_total" > "$CSV6"
res=$(min_run "OMP_NUM_THREADS=$NLOG OMP_SCHEDULE='dynamic,16' ./optimizado $W $H $MAXITER $RADIO")
echo "sin_afinidad,$(awk '{print $3}' <<<"$res")" >> "$CSV6"
res=$(min_run "OMP_NUM_THREADS=$NLOG OMP_PROC_BIND=close OMP_PLACES=cores OMP_SCHEDULE='dynamic,16' ./optimizado $W $H $MAXITER $RADIO")
echo "close_cores,$(awk '{print $3}' <<<"$res")" >> "$CSV6"
res=$(min_run "OMP_NUM_THREADS=$NLOG OMP_PROC_BIND=spread OMP_PLACES=cores OMP_SCHEDULE='dynamic,16' ./optimizado $W $H $MAXITER $RADIO")
echo "spread_cores,$(awk '{print $3}' <<<"$res")" >> "$CSV6"
cat "$CSV6"

echo "==> LISTO. CSVs en resultados/. Ahora corre: python3 scripts/graficar.py"
