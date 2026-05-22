// gen_reporte.js — genera el reporte técnico del Proyecto Final (D02) en .docx
const fs = require("fs");
const {
  Document, Packer, Paragraph, TextRun, Table, TableRow, TableCell,
  AlignmentType, LevelFormat, HeadingLevel, BorderStyle, WidthType,
  ShadingType, ImageRun, PageBreak, TableOfContents, PageNumber, Footer
} = require("docx");

const RES = __dirname + "/../resultados/";
const ACCENT = "2E5AAC";

// ---- helpers --------------------------------------------------------------
const P = (text, opts = {}) => new Paragraph({
  spacing: { after: 120, line: 276 },
  alignment: opts.justify ? AlignmentType.JUSTIFIED : undefined,
  children: [new TextRun({ text, ...opts })]
});

const H1 = t => new Paragraph({ heading: HeadingLevel.HEADING_1, children: [new TextRun(t)] });
const H2 = t => new Paragraph({ heading: HeadingLevel.HEADING_2, children: [new TextRun(t)] });

function code(str) {
  return str.split("\n").map(line => new Paragraph({
    spacing: { after: 0, line: 240 },
    shading: { type: ShadingType.CLEAR, fill: "F2F2F2" },
    children: [new TextRun({ text: line || " ", font: "Consolas", size: 17 })]
  }));
}

function bullet(text, bold = "") {
  const runs = bold
    ? [new TextRun({ text: bold, bold: true }), new TextRun({ text: text })]
    : [new TextRun({ text })];
  return new Paragraph({ numbering: { reference: "vinetas", level: 0 },
    spacing: { after: 80 }, children: runs });
}

function figura(file, caption, widthIn, ratio, nota) {
  const w = Math.round(widthIn * 914400);
  const h = Math.round(widthIn * ratio * 914400);
  const kids = [
    new Paragraph({ alignment: AlignmentType.CENTER, spacing: { before: 120, after: 40 },
      children: [ new ImageRun({ type: "png",
        data: fs.readFileSync(RES + file),
        transformation: { width: Math.round(w / 9525), height: Math.round(h / 9525) } }) ] }),
    new Paragraph({ alignment: AlignmentType.CENTER, spacing: { after: 60 },
      children: [new TextRun({ text: caption, italics: true, size: 18 })] })
  ];
  if (nota) kids.push(new Paragraph({ alignment: AlignmentType.CENTER, spacing: { after: 160 },
    children: [new TextRun({ text: nota, italics: true, size: 16, color: "B00000" })] }));
  return kids;
}

const cell = (txt, { head = false, w = 3120 } = {}) => new TableCell({
  width: { size: w, type: WidthType.DXA },
  shading: { type: ShadingType.CLEAR, fill: head ? "D5E0F2" : "FFFFFF" },
  margins: { top: 60, bottom: 60, left: 100, right: 100 },
  children: [new Paragraph({ children: [new TextRun({ text: txt, bold: head, size: 19 })] })]
});

function tabla(rows, widths) {
  const border = { style: BorderStyle.SINGLE, size: 1, color: "AAAAAA" };
  const total = widths.reduce((a, b) => a + b, 0);
  return new Table({
    width: { size: total, type: WidthType.DXA }, columnWidths: widths,
    rows: rows.map((r, i) => new TableRow({
      children: r.map((c, j) => cell(c, { head: i === 0, w: widths[j] }))
    })),
    borders: { top: border, bottom: border, left: border, right: border,
      insideHorizontal: border, insideVertical: border }
  });
}

// ---------------------------------------------------------------------------
const doc = new Document({
  styles: {
    default: { document: { run: { font: "Calibri", size: 22 } } },
    paragraphStyles: [
      { id: "Heading1", name: "Heading 1", basedOn: "Normal", next: "Normal", quickFormat: true,
        run: { size: 30, bold: true, font: "Calibri", color: ACCENT },
        paragraph: { spacing: { before: 280, after: 140 }, outlineLevel: 0 } },
      { id: "Heading2", name: "Heading 2", basedOn: "Normal", next: "Normal", quickFormat: true,
        run: { size: 25, bold: true, font: "Calibri", color: "1F3D7A" },
        paragraph: { spacing: { before: 180, after: 100 }, outlineLevel: 1 } },
    ]
  },
  numbering: { config: [
    { reference: "vinetas", levels: [{ level: 0, format: LevelFormat.BULLET, text: "•",
      alignment: AlignmentType.LEFT, style: { paragraph: { indent: { left: 560, hanging: 280 } } } }] }
  ] },
  sections: [{
    properties: { page: { size: { width: 12240, height: 15840 },
      margin: { top: 1440, right: 1440, bottom: 1440, left: 1440 } } },
    footers: { default: new Footer({ children: [ new Paragraph({
      alignment: AlignmentType.CENTER,
      children: [ new TextRun("Página "), new TextRun({ children: [PageNumber.CURRENT] }) ] }) ] }) },
    children: [
      // ---------------- PORTADA ----------------
      new Paragraph({ spacing: { before: 2400, after: 120 }, alignment: AlignmentType.CENTER,
        children: [new TextRun({ text: "Proyecto Final", bold: true, size: 56, color: ACCENT })] }),
      new Paragraph({ alignment: AlignmentType.CENTER, spacing: { after: 80 },
        children: [new TextRun({ text: "Paralelización de un Generador de Fractales y un",
          size: 28 })] }),
      new Paragraph({ alignment: AlignmentType.CENTER, spacing: { after: 600 },
        children: [new TextRun({ text: "Filtro de Convolución 2D con OpenMP", size: 28 })] }),
      new Paragraph({ alignment: AlignmentType.CENTER, spacing: { after: 60 },
        children: [new TextRun({ text: "Programación Paralela y Concurrente — D02", size: 24, bold: true })] }),
      new Paragraph({ alignment: AlignmentType.CENTER, spacing: { after: 60 },
        children: [new TextRun({ text: "Centro Universitario de Ciencias Exactas e Ingenierías", size: 22 })] }),
      new Paragraph({ alignment: AlignmentType.CENTER, spacing: { after: 1200 },
        children: [new TextRun({ text: "Alumno(a): ________________________     Fecha: __________", size: 22 })] }),
      new Paragraph({ children: [new PageBreak()] }),

      // ---------------- ÍNDICE ----------------
      new Paragraph({ heading: HeadingLevel.HEADING_1, children: [new TextRun("Índice")] }),
      new TableOfContents("Tabla de contenido", { hyperlink: true, headingStyleRange: "1-2" }),
      new Paragraph({ children: [new PageBreak()] }),

      // ---------------- 1. INTRODUCCIÓN ----------------
      H1("1. Introducción"),
      P("Este proyecto parte de un programa secuencial en C que realiza dos tareas de alto " +
        "costo computacional: (A) la generación de una imagen de ultra-alta resolución del " +
        "Conjunto de Mandelbrot mediante coloreado suave, y (B) la aplicación de un filtro de " +
        "convolución 2D pesado (desenfoque Gaussiano no separable de radio amplio). A partir de " +
        "ese código se construye una versión paralela con OpenMP y se optimiza manualmente " +
        "atacando el balanceo de carga, la sincronización, el false sharing, la vectorización " +
        "SPMD y la afinidad de hilos. El objetivo es medir empíricamente el speedup, contrastarlo " +
        "con el límite teórico de la Ley de Amdahl e identificar el punto donde el sobrecosto del " +
        "sistema degrada el rendimiento.", { justify: true }),

      // ---------------- 2. HARDWARE ----------------
      H1("2. Especificaciones del Hardware de Prueba"),
      P("Rellena la siguiente tabla con los datos de la máquina donde ejecutes los benchmarks. " +
        "Puedes obtenerlos con los comandos indicados (Linux). En Windows usa el Administrador de " +
        "tareas / CPU-Z; en macOS, «Acerca de este Mac» y el comando sysctl.", { justify: true }),
      tabla([
        ["Característica", "Valor (rellenar)", "Cómo obtenerlo"],
        ["Modelo de CPU", "[ej. Intel Core i7-12700H]", "lscpu | grep 'Model name'"],
        ["Núcleos físicos", "[ej. 6P + 8E]", "lscpu | grep 'Core(s) per socket'"],
        ["Núcleos lógicos (hilos)", "[ej. 20]", "nproc"],
        ["Caché L1 (d/i)", "[ej. 48 KiB / 32 KiB]", "lscpu | grep 'L1'"],
        ["Caché L2", "[ej. 1.25 MiB]", "lscpu | grep 'L2'"],
        ["Caché L3", "[ej. 24 MiB]", "lscpu | grep 'L3'"],
        ["Memoria RAM", "[ej. 16 GiB]", "free -h"],
        ["Compilador", "[ej. gcc 13.3.0]", "gcc --version"],
        ["S.O.", "[ej. Ubuntu 24.04]", "uname -a"],
      ], [2600, 3760, 3000]),
      P(""),
      P("Nota: el número de núcleos lógicos define el barrido de hilos del estudio, que va desde " +
        "1 hilo hasta el doble de los núcleos lógicos para observar la zona de sobre-suscripción.",
        { italics: true, size: 19 }),

      // ---------------- 3. METODOLOGÍA ----------------
      H1("3. Metodología"),
      H2("3.1 Prompts utilizados para generar el código base"),
      P("El código base se generó con una IA generativa. Se emplearon dos prompts encadenados: " +
        "el primero para el programa secuencial y el segundo para su paralelización con OpenMP.",
        { justify: true }),
      P("Prompt 1 — generación del código secuencial (Tareas A y B):", { bold: true }),
      ...code(
        "Escribe un programa en C puramente secuencial (sin hilos ni OpenMP) que:\n" +
        "1) Genere una imagen RGB de resolución configurable del Conjunto de\n" +
        "   Mandelbrot usando coloreado suave (smooth coloring) por conteo de escape,\n" +
        "   con la ventana clásica del plano complejo.\n" +
        "2) Aplique sobre esa imagen un filtro de convolución 2D NO separable de\n" +
        "   desenfoque Gaussiano con radio configurable (filtro pesado).\n" +
        "3) Guarde ambas imágenes en formato PPM binario (P6).\n" +
        "Mide por separado el tiempo de la Tarea A y de la Tarea B con\n" +
        "clock_gettime(CLOCK_MONOTONIC). Recibe ancho, alto, maxiter y radio como\n" +
        "argumentos de línea de comandos."),
      P("Prompt 2 — paralelización con OpenMP (Línea Base Paralela de la IA):", { bold: true }),
      ...code(
        "Toma el siguiente código secuencial y paralelízalo con OpenMP de la forma\n" +
        "más directa posible, sin cambiar la lógica ni la estructura de datos.\n" +
        "<<se pega el contenido de secuencial.c>>"),
      P(""),
      H2("3.2 Análisis del código inicial de la IA: errores lógicos y cuellos de botella"),
      P("La paralelización propuesta por la IA (archivo openmp_ia.c) es funcionalmente correcta " +
        "pero presenta varios cuellos de botella de rendimiento que motivan las optimizaciones " +
        "manuales posteriores:", { justify: true }),
      bullet("La Tarea A se paraleliza con schedule(static), que reparte las filas en bloques " +
        "contiguos iguales. Como el costo por píxel del Mandelbrot es muy desigual (los píxeles " +
        "del interior agotan maxiter iteraciones mientras los del exterior escapan en pocas), " +
        "aparece un fuerte DESBALANCE DE CARGA: los hilos que reciben las franjas centrales " +
        "tardan mucho más y el resto queda ocioso.", "Balanceo de carga (Tarea A): "),
      bullet("la imagen se mantiene en formato RGB intercalado (uchar) y el bucle interno de la " +
        "convolución accede con paso 3, lo que obliga al compilador a usar gathers/mezclas y " +
        "dificulta una vectorización limpia.", "Disposición de memoria (Tarea B): "),
      bullet("los punteros de origen y destino no se marcan con restrict, así que el compilador " +
        "inserta comprobaciones de aliasing en tiempo de ejecución o no vectoriza.", "Aliasing: "),
      bullet("no se fija la afinidad de los hilos; el planificador del S.O. puede migrarlos entre " +
        "núcleos, invalidando las cachés L1/L2 y reduciendo su reutilización.", "Afinidad: "),
      bullet("al añadir el histograma de forma ingenua sobre un arreglo compartido con atomic o " +
        "critical se introduce contención; y si se usan acumuladores parciales por hilo en " +
        "posiciones contiguas de memoria aparece false sharing.", "Sincronización: "),
      P("Las optimizaciones manuales (archivo optimizado.c) responden punto por punto: " +
        "schedule(runtime) para elegir el planificador; disposición PLANAR en float (un plano por " +
        "canal) con punteros restrict para habilitar SIMD; #pragma omp simd en el bucle más " +
        "interno; reduction para el histograma; padding a línea de caché para evitar false sharing; " +
        "y variables de entorno OMP_PROC_BIND/OMP_PLACES para la afinidad.", { justify: true }),

      // ---------------- 4. SCHEDULERS ----------------
      H1("4. Balanceo de Carga: comparación de planificadores"),
      P("Se fijó el número de hilos al de núcleos lógicos y se barrieron los planificadores " +
        "static, dynamic y guided con tamaños de bloque (chunk) de 1, 8, 16, 64, 256 y 1024, " +
        "midiendo el tiempo total. La versión optimizada usa schedule(runtime), por lo que el " +
        "planificador se selecciona con la variable OMP_SCHEDULE sin recompilar.", { justify: true }),
      ...figura("schedulers.png", "Figura 1. Tiempo total según planificador y chunk size.",
        5.8, 0.625, "Figura de ejemplo (1 núcleo). Regenérala con ./scripts/bench.sh en tu equipo."),
      P("Resultado esperado: por el desbalance de carga del Mandelbrot, static suele ser el peor; " +
        "dynamic y guided reparten el trabajo conforme los hilos quedan libres y rinden mejor. " +
        "Un chunk muy pequeño (1) añade sobrecosto de planificación; uno muy grande recupera el " +
        "desbalance de static. El óptimo en mi procesador fue [PLANIFICADOR, CHUNK = ____] con un " +
        "tiempo de [____] s. Justifícalo con la Figura 1.", { justify: true }),

      // ---------------- 5. SINCRONIZACIÓN Y FALSE SHARING ----------------
      H1("5. Sincronización y Falsos Compartimientos"),
      H2("5.1 Histograma de colores: exclusión mutua vs. reduction"),
      P("Se calcula el histograma de luminancia (256 bins) de la imagen final con cuatro " +
        "estrategias sobre el arreglo compartido: sin sincronización (incorrecto, con condición de " +
        "carrera), critical, atomic y reduction.", { justify: true }),
      ...figura("histograma.png", "Figura 2. Tiempo de cada estrategia de acumulación del histograma.",
        5.2, 0.643, null),
      P("Análisis: critical es la más lenta porque serializa todo el incremento (un solo hilo a la " +
        "vez). atomic mejora al ser una operación atómica de grano fino, pero aún sufre contención " +
        "sobre los bins más frecuentes. reduction es la más rápida: cada hilo acumula en una copia " +
        "privada y OpenMP las combina al final, sin contención ni false sharing. La versión sin " +
        "sincronización es la más rápida pero INCORRECTA: en una máquina multinúcleo su conteo " +
        "total no coincide con el número de píxeles (la columna «correcto» de histograma.csv lo " +
        "evidencia), demostrando la necesidad de sincronización.", { justify: true }),
      H2("5.2 False Sharing"),
      P("El experimento false_sharing.c hace que cada hilo incremente intensamente su propio " +
        "contador. En la versión CONTIGUA varios contadores (long de 8 bytes) caben en la misma " +
        "línea de caché de 64 bytes: aunque cada hilo escribe solo su posición, el protocolo de " +
        "coherencia invalida la línea completa en los demás núcleos a cada escritura. En la versión " +
        "con PADDING cada contador ocupa su propia línea de caché.", { justify: true }),
      ...figura("false_sharing.png", "Figura 3. Contadores contiguos (con false sharing) vs. con padding.",
        5.2, 0.643, "Figura de ejemplo (1 núcleo): el efecto sólo aparece con 2+ núcleos físicos."),
      P("¿Se presentó el fenómeno? Sí: en una máquina con varios núcleos físicos la versión " +
        "contigua es notablemente más lenta que la versión con padding (en mi equipo, un factor de " +
        "[____]x), pese a hacer exactamente el mismo trabajo. La única diferencia es la disposición " +
        "en memoria, lo que confirma el false sharing. El padding a 64 bytes (tamaño de línea de " +
        "caché) lo elimina.", { justify: true }),

      // ---------------- 6. SPMD Y AFINIDAD ----------------
      H1("6. SPMD y Afinidad"),
      H2("6.1 Vectorización SPMD del bucle interno de la convolución"),
      P("Gracias a la disposición planar, el bucle más interno de la convolución recorre memoria " +
        "contigua de un solo canal y se fuerza su vectorización con la directiva SPMD de OpenMP:",
        { justify: true }),
      ...code(
        "#pragma omp simd reduction(+:acc)\n" +
        "for (int kx = -R; kx <= R; kx++) {\n" +
        "    int sx = x + kx;  if (sx<0) sx=0; else if (sx>=W) sx=W-1;\n" +
        "    acc += krow[kx + R] * srow[sx];\n" +
        "}"),
      P("La vectorización se verifica compilando con -fopt-info-vec (ver resultados/" +
        "vectorizacion.txt). El compilador confirma para ese bucle: «loop vectorized using 32 byte " +
        "vectors», es decir vectores AVX de 256 bits (8 floats por instrucción).", { justify: true }),
      P("Para cuantificar el efecto se compilan tres variantes: optimizado (con #pragma omp simd y " +
        "-march=native), optimizado_escalar (autovectorización del compilador) y optimizado_novec " +
        "(-fno-tree-vectorize, sin vectorización). El tiempo de la Tarea B en cada caso:",
        { justify: true }),
      ...figura("vectorizacion.png", "Figura 4. Tiempo de la Tarea B según la vectorización.",
        5.2, 0.643, "Figura de ejemplo (1 núcleo). El SPMD destaca más en CPUs con AVX2/AVX-512."),
      H2("6.2 Afinidad de hilos (OMP_PROC_BIND / OMP_PLACES) — puntos extra"),
      P("Se ancla cada hilo a un núcleo físico con OMP_PLACES=cores y se comparan las políticas " +
        "close (hilos en núcleos vecinos) y spread (hilos repartidos) frente a la ejecución sin " +
        "afinidad. Anclar los hilos evita migraciones del S.O. y mejora la reutilización de las " +
        "cachés L1/L2.", { justify: true }),
      ...figura("afinidad.png", "Figura 5. Efecto de la afinidad de hilos en el tiempo total.",
        5.2, 0.643, "Figura de ejemplo (1 núcleo). Regenérala en tu equipo multinúcleo."),
      P("Conclusión esperada: con afinidad close el tiempo baja respecto a no fijar afinidad, " +
        "porque los hilos no migran y conservan sus datos en caché. Reporta tu mejora en [____]%.",
        { justify: true }),

      // ---------------- 7. TIEMPO VS HILOS ----------------
      H1("7. Gráfica de Tiempo de Ejecución vs. Número de Hilos"),
      P("Barrido de 1 hilo hasta el doble de los núcleos lógicos, con el mejor planificador hallado " +
        "en la Sección 4. Se reporta el tiempo total y el de cada tarea (mínimo de varias " +
        "repeticiones).", { justify: true }),
      ...figura("tiempo_vs_hilos.png", "Figura 6. Tiempo de ejecución vs. número de hilos.",
        5.8, 0.625, "Figura de ejemplo (1 núcleo): el tiempo no baja porque sólo hay un núcleo."),
      P("Se observa cómo el tiempo disminuye al añadir hilos hasta saturar los núcleos físicos; a " +
        "partir de ahí la mejora se aplana.", { justify: true }),

      // ---------------- 8. SPEEDUP ----------------
      H1("8. Gráfica de Aceleración (Speedup) vs. Número de Hilos"),
      P("El speedup se define como S(p) = T(1) / T(p), tomando como T(1) el tiempo del programa " +
        "secuencial puro. Se compara contra el speedup ideal (lineal) y contra la curva teórica de " +
        "la Ley de Amdahl ajustada a los datos.", { justify: true }),
      ...figura("speedup_vs_hilos.png", "Figura 7. Speedup medido vs. ideal vs. Ley de Amdahl.",
        5.8, 0.625, "Figura de ejemplo (1 núcleo). El script estima f y marca el pico automáticamente."),

      // ---------------- 9. ANÁLISIS DE RENDIMIENTO ----------------
      H1("9. Análisis de Rendimiento"),
      H2("9.1 Límite de la Ley de Amdahl"),
      P("La Ley de Amdahl establece que si una fracción f del trabajo es estrictamente serial, el " +
        "speedup máximo con p procesadores es S(p) = 1 / ( f + (1 − f)/p ), con un techo de 1/f " +
        "cuando p → ∞. El script graficar.py estima f a partir de los speedups medidos mediante " +
        "f = (p/S − 1)/(p − 1) y dibuja la curva de Amdahl (línea roja punteada) junto al techo " +
        "1/f. En este proyecto, las porciones seriales son la asignación de memoria, la " +
        "construcción del kernel, la escritura del PPM y la combinación final del histograma; el " +
        "resto (Mandelbrot y convolución) es altamente paralelizable. La separación creciente entre " +
        "la recta ideal y la curva de Amdahl explica por qué el speedup real nunca alcanza el " +
        "lineal. Reporta tu fracción serial estimada f = [____] y el techo 1/f = [____]x.",
        { justify: true }),
      H2("9.2 Punto de degradación por sobrecosto del sistema operativo"),
      P("Más allá de los núcleos físicos, añadir hilos deja de ayudar e incluso perjudica. Las " +
        "causas son el sobrecosto de gestión de hilos del S.O., la sobre-suscripción (más hilos que " +
        "núcleos obligan a cambios de contexto), la competencia por las unidades de ejecución en el " +
        "Hyper-Threading/SMT y la saturación del ancho de banda de memoria y de la caché " +
        "compartida. En la Figura 7 este punto es el máximo de la curva de speedup, marcado " +
        "automáticamente: típicamente ocurre alrededor del número de núcleos FÍSICOS, y la región " +
        "entre los núcleos físicos y el doble de núcleos lógicos muestra el speedup estancado o en " +
        "descenso. Indica el número de hilos exacto del pico en tu máquina: p = [____].",
        { justify: true }),

      // ---------------- 10. CONCLUSIONES ----------------
      H1("10. Conclusiones"),
      bullet("La paralelización ingenua de la IA con schedule(static) sufre desbalance de carga en " +
        "el Mandelbrot; cambiar a dynamic/guided con un chunk adecuado lo corrige."),
      bullet("Para el histograma, reduction supera ampliamente a critical y atomic al eliminar la " +
        "contención sobre el arreglo compartido; la versión sin sincronización es rápida pero da " +
        "resultados incorrectos."),
      bullet("El false sharing es real y costoso: separar los acumuladores a líneas de caché " +
        "distintas (padding) recupera el rendimiento sin cambiar el cálculo."),
      bullet("La disposición planar con punteros restrict permitió vectorizar el bucle interno de " +
        "la convolución con #pragma omp simd, verificado con -fopt-info-vec (vectores AVX de 32 B)."),
      bullet("El speedup real está acotado por la Ley de Amdahl y se degrada al sobre-suscribir el " +
        "procesador; el mejor punto de operación está cerca del número de núcleos físicos."),
      bullet("Anclar los hilos con OMP_PROC_BIND/OMP_PLACES mejora el aprovechamiento de caché y " +
        "estabiliza los tiempos."),
      P(""),
      P("Apéndice — Reproducibilidad: el repositorio incluye el Makefile, el arnés bench.sh y el " +
        "script graficar.py. Basta ejecutar «make && ./scripts/bench.sh && python3 " +
        "scripts/graficar.py» en la máquina de prueba para regenerar todos los CSV y todas las " +
        "figuras de este reporte con datos reales.", { italics: true, size: 19, justify: true }),
    ]
  }]
});

Packer.toBuffer(doc).then(buf => {
  fs.writeFileSync(__dirname + "/Reporte_Tecnico.docx", buf);
  console.log("Reporte_Tecnico.docx generado (" + buf.length + " bytes)");
});
