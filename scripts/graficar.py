#!/usr/bin/env python3
# ============================================================================
#  graficar.py - Genera las figuras del reporte a partir de los CSV de bench.sh
#  Proyecto Final - Programacion Paralela y Concurrente (D02)
#
#  Uso:  python3 scripts/graficar.py
#  Requiere: matplotlib, numpy   (pip install matplotlib numpy)
#  Lee de resultados/*.csv y escribe resultados/*.png
# ============================================================================
import csv, os, sys
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

RES = os.path.join(os.path.dirname(__file__), "..", "resultados")

def leer_csv(nombre):
    ruta = os.path.join(RES, nombre)
    if not os.path.exists(ruta):
        print(f"  (aviso) no existe {nombre}, se omite")
        return None
    with open(ruta) as f:
        return list(csv.DictReader(f))

# ---------------------------------------------------------------------------
# 1) Tiempo de ejecucion vs numero de hilos
# ---------------------------------------------------------------------------
def grafica_tiempo():
    filas = leer_csv("tiempo_vs_hilos.csv")
    if not filas: return None
    p  = [int(r["hilos"]) for r in filas]
    tt = [float(r["tiempo_total"]) for r in filas]
    ta = [float(r["tiempo_A"]) for r in filas]
    tb = [float(r["tiempo_B"]) for r in filas]
    plt.figure(figsize=(8,5))
    plt.plot(p, tt, "o-", label="Total")
    plt.plot(p, ta, "s--", label="Tarea A (Mandelbrot)")
    plt.plot(p, tb, "^--", label="Tarea B (Convolucion)")
    plt.xlabel("Numero de hilos"); plt.ylabel("Tiempo de ejecucion (s)")
    plt.title("Tiempo de ejecucion vs Numero de hilos")
    plt.grid(True, alpha=.3); plt.legend()
    out = os.path.join(RES, "tiempo_vs_hilos.png")
    plt.tight_layout(); plt.savefig(out, dpi=130); plt.close()
    print("  ->", out); return filas

# ---------------------------------------------------------------------------
# 2) Speedup vs numero de hilos + Ley de Amdahl + punto de degradacion
# ---------------------------------------------------------------------------
def grafica_speedup(filas):
    if not filas: return
    p  = np.array([int(r["hilos"]) for r in filas], float)
    sp = np.array([float(r["speedup"]) for r in filas])

    # Estimacion de la fraccion serial f con la Ley de Amdahl:
    #   S(p) = 1 / ( f + (1-f)/p )  =>  f = (p/S - 1)/(p - 1)
    mask = p > 1
    f_est = np.median(((p[mask]/sp[mask]) - 1.0) / (p[mask] - 1.0))
    f_est = float(np.clip(f_est, 1e-4, 0.99))
    pp = np.linspace(1, p.max(), 200)
    amdahl = 1.0 / (f_est + (1.0 - f_est)/pp)
    s_max = 1.0/f_est                       # techo teorico de Amdahl

    # Punto de degradacion = donde el speedup deja de crecer (empieza a bajar)
    idx_pico = int(np.argmax(sp))
    p_pico, s_pico = p[idx_pico], sp[idx_pico]

    plt.figure(figsize=(8,5))
    plt.plot(p, sp, "o-", label="Speedup medido")
    plt.plot(pp, pp, ":", color="gray", label="Speedup ideal (lineal)")
    plt.plot(pp, amdahl, "--", color="red",
             label=f"Ley de Amdahl (f={f_est:.3f}, techo={s_max:.1f}x)")
    plt.axhline(s_max, color="red", alpha=.3, ls=":")
    plt.scatter([p_pico],[s_pico], color="black", zorder=5)
    plt.annotate(f"degradacion por overhead\n(p={int(p_pico)}, S={s_pico:.2f}x)",
                 (p_pico, s_pico), textcoords="offset points", xytext=(10,-30),
                 arrowprops=dict(arrowstyle="->"))
    plt.xlabel("Numero de hilos"); plt.ylabel("Speedup (T1/Tp)")
    plt.title("Speedup vs Numero de hilos")
    plt.grid(True, alpha=.3); plt.legend()
    out = os.path.join(RES, "speedup_vs_hilos.png")
    plt.tight_layout(); plt.savefig(out, dpi=130); plt.close()
    print("  ->", out)
    print(f"     fraccion serial estimada f={f_est:.4f}  techo Amdahl={s_max:.2f}x")
    print(f"     pico de speedup en p={int(p_pico)} (S={s_pico:.2f}x)")

# ---------------------------------------------------------------------------
# 3) Planificadores y chunk size
# ---------------------------------------------------------------------------
def grafica_schedulers():
    filas = leer_csv("schedulers.csv")
    if not filas: return
    datos = {}
    for r in filas:
        datos.setdefault(r["scheduler"], ([],[]))
        datos[r["scheduler"]][0].append(int(r["chunk"]))
        datos[r["scheduler"]][1].append(float(r["tiempo_total"]))
    plt.figure(figsize=(8,5))
    for sched,(c,t) in datos.items():
        ci = np.argsort(c); c=np.array(c)[ci]; t=np.array(t)[ci]
        plt.plot(c, t, "o-", label=sched)
    plt.xscale("log", base=2)
    plt.xlabel("Chunk size"); plt.ylabel("Tiempo total (s)")
    plt.title("Tiempo vs Planificador y Chunk size")
    plt.grid(True, alpha=.3); plt.legend()
    out = os.path.join(RES, "schedulers.png")
    plt.tight_layout(); plt.savefig(out, dpi=130); plt.close()
    print("  ->", out)
    mejor = min(filas, key=lambda r: float(r["tiempo_total"]))
    print(f"     mejor: {mejor['scheduler']},{mejor['chunk']} = {mejor['tiempo_total']}s")

# ---------------------------------------------------------------------------
# 4) Histograma (sincronizacion) y false sharing en barras
# ---------------------------------------------------------------------------
def grafica_barras(nombre_csv, col_label, col_val, titulo, ylabel, salida,
                   skip_header_lines=0):
    ruta = os.path.join(RES, nombre_csv)
    if not os.path.exists(ruta):
        print(f"  (aviso) no existe {nombre_csv}"); return
    labels, vals = [], []
    with open(ruta) as f:
        lineas = [l.strip() for l in f if "," in l]
    # busca la cabecera con col_label
    start = 0
    for i,l in enumerate(lineas):
        if col_label in l and col_val in l: start = i+1; break
    for l in lineas[start:]:
        partes = l.split(",")
        try:
            v = float(partes[1])
        except (ValueError, IndexError):
            continue
        labels.append(partes[0]); vals.append(v)
    if not vals: print(f"  (aviso) sin datos en {nombre_csv}"); return
    plt.figure(figsize=(7,4.5))
    barras = plt.bar(labels, vals, color="steelblue")
    plt.ylabel(ylabel); plt.title(titulo); plt.grid(True, axis="y", alpha=.3)
    for b,v in zip(barras, vals):
        plt.text(b.get_x()+b.get_width()/2, v, f"{v:.4g}", ha="center", va="bottom")
    plt.xticks(rotation=15)
    out = os.path.join(RES, salida)
    plt.tight_layout(); plt.savefig(out, dpi=130); plt.close()
    print("  ->", out)

if __name__ == "__main__":
    print("Generando figuras...")
    filas = grafica_tiempo()
    grafica_speedup(filas)
    grafica_schedulers()
    grafica_barras("histograma.csv", "metodo", "tiempo_seg",
                   "Sincronizacion del histograma", "Tiempo (s)", "histograma.png")
    grafica_barras("false_sharing.csv", "caso", "tiempo_seg",
                   "Efecto del False Sharing", "Tiempo (s)", "false_sharing.png")
    grafica_barras("vectorizacion_tiempos.csv", "version", "tiempo_B",
                   "Efecto de la vectorizacion SPMD (Tarea B)", "Tiempo (s)",
                   "vectorizacion.png")
    grafica_barras("afinidad.csv", "config", "tiempo_total",
                   "Afinidad de hilos (OMP_PROC_BIND/OMP_PLACES)", "Tiempo (s)",
                   "afinidad.png")
    print("Listo.")
