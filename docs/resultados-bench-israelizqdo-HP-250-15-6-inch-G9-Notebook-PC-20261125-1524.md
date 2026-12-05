# Resultados: compilación multi-hilo y ccache

- Fecha: 2026-11-25 15:24
- Máquina: x86_64, 12 núcleos (nproc)
- CPU: desconocida
- GNU Make 4.3, g++ (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0
- ccache: ccache version 4.9.1
- Ficheros .cpp: 27
- Repeticiones por N: 1

## 1. Tiempos con distintos valores de N en -jN (sin ccache)

> Comprobad tiempos de ejecución de la compilación con diversos valores para N en -jN.
> ¿A partir de qué valores de N ya no supone una mejora sustancial el incremento en el número de trabajos en paralelo?

| N | Media (s) | Aceleración vs -j1 | Mejora vs N anterior |
|---|-----------|--------------------|----------------------|
| 1 | 53,56 | 1,0x | — |
| 2 | 37,65 | 1,4x | 29,7 % |
| 4 | 28,74 | 1,9x | 23,7 % |
| 6 | 23,52 | 2,3x | 18,2 % |
| 12 | 19,42 | 2,8x | 17,4 % |
| 24 | 19,88 | 2,7x | -2,4 % |

**Conclusión:** pasar de -j12 a -j24 mejora solo un -2,4 % (< 10 %): a partir de N=12 el aumento de trabajos en paralelo ya no compensa.

Ficheros más lentos de compilar (sin ccache; se compilan 12 a la vez,
así que los tiempos salen algo más altos que compilando de uno en uno):

```
23,12 s  src/Game.cpp
21,81 s  src/system/Logger.cpp
21,18 s  src/system/AudioManager.cpp
21,10 s  vendor/imgui/imgui.cpp
20,54 s  src/main.cpp
```

## 2. Fallos de compilación en paralelo

> ¿Hay fallos de compilación con ejecuciones en paralelo? Si es así tratad de ver por qué se producen y procurad solucionarlos.

- `make clean && make -j24`: **0 fallos de 5**
- `make -j12 clean all` (clean y compilación en la misma llamada): **5 fallos de 5**

Errores más frecuentes:

```
      3 make: *** [Makefile:63: game] Error 1
      3 collect2: error: ld returned 1 exit status
      2 make: *** [Makefile:131: clean] Error 1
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
| Sin ccache | 53,56 | 19,42 |
| Con ccache, caché vacía (frío) | — | 19,85 |
| Con ccache, caché llena (caliente) | 0,91 | 0,18 |

## 4. Estadísticas tras limpiar ccache y compilar dos veces

> Borrad las estadísticas de ccache y limpiadla. Después, ejecutad dos veces la compilación con esta herramienta y analizad las estadísticas que proporciona la herramienta.

### Compilación 1 (20,25 s)

```
Cache directory:      /home/israelizqdo/.cache/ccache
Config file:          /home/israelizqdo/.config/ccache/ccache.conf
System config file:   /etc/ccache.conf
Stats updated:        Wed Nov 25 15:33:01 2026
Cacheable calls:       27 /  28 (96.43%)
  Hits:                 0 /  27 ( 0.00%)
    Direct:             0
    Preprocessed:       0
  Misses:              27 /  27 (100.0%)
Uncacheable calls:      1 /  28 ( 3.57%)
  Called for linking:   1 /   1 (100.0%)
Successful lookups:
  Direct:               0 /  27 ( 0.00%)
  Preprocessed:         0 /  27 ( 0.00%)
Local storage:
  Cache size (GiB):   0.0 / 5.0 ( 0.04%)
  Files:               53
  Cleanups:            47
  Hits:                 0 /  27 ( 0.00%)
  Misses:              27 /  27 (100.0%)
  Reads:               53
  Writes:              53
```

**Resumen de esta compilación:** 0 hits, 27 misses, hit rate 0,0 % (1 llamada no cacheable, p. ej. el enlazado; no cuentan en el hit rate)

### Compilación 2 (0,81 s)

```
Cache directory:      /home/israelizqdo/.cache/ccache
Config file:          /home/israelizqdo/.config/ccache/ccache.conf
System config file:   /etc/ccache.conf
Stats updated:        Wed Nov 25 15:33:02 2026
Cacheable calls:       54 /  56 (96.43%)
  Hits:                26 /  54 (48.15%)
    Direct:            26 /  26 (100.0%)
    Preprocessed:       0 /  26 ( 0.00%)
  Misses:              28 /  54 (51.85%)
Uncacheable calls:      2 /  56 ( 3.57%)
  Called for linking:   2 /   2 (100.0%)
Successful lookups:
  Direct:              26 /  54 (48.15%)
  Preprocessed:         0 /  28 ( 0.00%)
Local storage:
  Cache size (GiB):   0.0 / 5.0 ( 0.04%)
  Files:               54
  Cleanups:            47
  Hits:                26 /  54 (48.15%)
  Misses:              28 /  54 (51.85%)
  Reads:              106
  Writes:              54
```

**Resumen de esta compilación:** 26 hits, 1 miss, hit rate 96,3 % (1 llamada no cacheable, p. ej. el enlazado; no cuentan en el hit rate)

Ficheros que usan `__DATE__`/`__TIME__` (ccache no puede reutilizarlos, siempre dan miss):

- `src/DebugOverlay.cpp`

