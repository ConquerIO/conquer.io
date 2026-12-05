# Resultados: compilación multi-hilo y ccache

- Fecha: 2026-12-03 11:08
- Máquina: x86_64, 12 núcleos (nproc)
- CPU: desconocida
- GNU Make 4.3, g++ (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0
- ccache: ccache version 4.9.1
- Ficheros .cpp: 29
- Repeticiones por N: 1

## 1. Tiempos con distintos valores de N en -jN (sin ccache)

> Comprobad tiempos de ejecución de la compilación con diversos valores para N en -jN.
> ¿A partir de qué valores de N ya no supone una mejora sustancial el incremento en el número de trabajos en paralelo?

| N | Media (s) | Aceleración vs -j1 | Mejora vs N anterior |
|---|-----------|--------------------|----------------------|
| 1 | 62.08 | 1.0x | — |
| 2 | 41.26 | 1.5x | 33.5 % |
| 4 | 28.20 | 2.2x | 31.7 % |
| 6 | 31.21 | 2.0x | -10.7 % |
| 12 | 22.47 | 2.8x | 28.0 % |
| 24 | 20.92 | 3.0x | 6.9 % |

**Conclusión:** pasar de -j4 a -j6 mejora solo un -10.7 % (< 10 %): a partir de N=4 el aumento de trabajos en paralelo ya no compensa.

Ficheros más lentos de compilar (sin ccache; se compilan 12 a la vez,
así que los tiempos salen algo más altos que compilando de uno en uno):

```
20.46 s  src/Game.cpp
20.03 s  src/system/Logger.cpp
19.28 s  src/main.cpp
18.93 s  vendor/imgui/imgui.cpp
17.79 s  src/MapGenerator.cpp
```

## 2. Fallos de compilación en paralelo

> ¿Hay fallos de compilación con ejecuciones en paralelo? Si es así tratad de ver por qué se producen y procurad solucionarlos.

- `make clean && make -j24`: **0 fallos de 5**
- `make -j12 clean all` (clean y compilación en la misma llamada): **5 fallos de 5**

Errores más frecuentes:

```
      5 make: *** [Makefile:75: game] Error 1
      5 collect2: error: ld returned 1 exit status
```

**Causa:** `clean` y `all` son objetivos independientes (ninguno depende del otro),
así que con `-j` make los lanza a la vez: `clean` hace `rm -rf build game` mientras
`all` compila y enlaza: el enlazador falla con `cannot find build/.../X.o: No such file or directory`
(o el compilador no encuentra el directorio de salida).

**Solución:** no mezclar `clean` con otros objetivos en una llamada paralela; ejecutarlos en
llamadas separadas (`make clean && make -jN`). Comprobación:

- `make clean && make -j12` (llamadas separadas): **0 fallos de 5**

Alternativa en el Makefile (no aplicada): añadir
```make
ifneq ($(filter clean,$(MAKECMDGOALS)),)
.NOTPARALLEL:
endif
```
para que make serialice los objetivos cuando se pide `clean`.

## 3. Compilación con y sin ccache

> Aplicad ccache en la compilación del proyecto y compara el tiempo de ejecución de la compilación con y sin esta herramienta.

| Escenario | -j1 (s) | -j12 (s) |
|-----------|---------|-------------|
| Sin ccache | 62.08 | 22.47 |
| Con ccache, caché vacía (frío) | — | 26.20 |
| Con ccache, caché llena (caliente) | 1.10 | 1.03 |

## 4. Estadísticas tras limpiar ccache y compilar dos veces

> Borrad las estadísticas de ccache y limpiadla. Después, ejecutad dos veces la compilación con esta herramienta y analizad las estadísticas que proporciona la herramienta.

### Compilación 1 (30.27 s)

```
Cache directory:      /home/lecus/.cache/ccache
Config file:          /home/lecus/.config/ccache/ccache.conf
System config file:   /etc/ccache.conf
Stats updated:        Thu Dec  3 11:18:36 2026
Cacheable calls:       29 /  30 (96.67%)
  Hits:                 0 /  29 ( 0.00%)
    Direct:             0
    Preprocessed:       0
  Misses:              29 /  29 (100.0%)
Uncacheable calls:      1 /  30 ( 3.33%)
  Called for linking:   1 /   1 (100.0%)
Successful lookups:
  Direct:               0 /  29 ( 0.00%)
  Preprocessed:         0 /  29 ( 0.00%)
Local storage:
  Cache size (GiB):   0.0 / 5.0 ( 0.04%)
  Files:               57
  Cleanups:            53
  Hits:                 0 /  29 ( 0.00%)
  Misses:              29 /  29 (100.0%)
  Reads:               57
  Writes:              57
```

**Resumen de esta compilación:** 0 hits, 29 misses, hit rate 0.0 % (1 llamada no cacheable, p. ej. el enlazado; no cuentan en el hit rate)

### Compilación 2 (1.24 s)

```
Cache directory:      /home/lecus/.cache/ccache
Config file:          /home/lecus/.config/ccache/ccache.conf
System config file:   /etc/ccache.conf
Stats updated:        Thu Dec  3 11:18:37 2026
Cacheable calls:       58 /  60 (96.67%)
  Hits:                28 /  58 (48.28%)
    Direct:            28 /  28 (100.0%)
    Preprocessed:       0 /  28 ( 0.00%)
  Misses:              30 /  58 (51.72%)
Uncacheable calls:      2 /  60 ( 3.33%)
  Called for linking:   2 /   2 (100.0%)
Successful lookups:
  Direct:              28 /  58 (48.28%)
  Preprocessed:         0 /  30 ( 0.00%)
Local storage:
  Cache size (GiB):   0.0 / 5.0 ( 0.04%)
  Files:               58
  Cleanups:            53
  Hits:                28 /  58 (48.28%)
  Misses:              30 /  58 (51.72%)
  Reads:              114
  Writes:              58
```

**Resumen de esta compilación:** 28 hits, 1 miss, hit rate 96.6 % (1 llamada no cacheable, p. ej. el enlazado; no cuentan en el hit rate)

Ficheros que usan `__DATE__`/`__TIME__` (ccache no puede reutilizarlos, siempre dan miss):

- `src/DebugOverlay.cpp`

