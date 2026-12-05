# Resultados: compilación multi-hilo y ccache

- Fecha: 2026-12-03 11:45
- Máquina: aarch64, 4 núcleos (nproc)
- CPU: Apple
- GNU Make 4.4.1, g++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0
- ccache: ccache version 4.12.3
- Ficheros .cpp: 29
- Repeticiones por N: 1

## 1. Tiempos con distintos valores de N en -jN (sin ccache)

> Comprobad tiempos de ejecución de la compilación con diversos valores para N en -jN.
> ¿A partir de qué valores de N ya no supone una mejora sustancial el incremento en el número de trabajos en paralelo?

| N | Media (s) | Aceleración vs -j1 | Mejora vs N anterior |
|---|-----------|--------------------|----------------------|
| 1 | 31.64 | 1.0x | — |
| 2 | 17.62 | 1.8x | 44.3 % |
| 4 | 10.12 | 3.1x | 42.6 % |
| 8 | 10.45 | 3.0x | -3.3 % |

**Conclusión:** pasar de -j4 a -j8 mejora solo un -3.3 % (< 10 %): a partir de N=4 el aumento de trabajos en paralelo ya no compensa.

Ficheros más lentos de compilar (sin ccache; se compilan 4 a la vez,
así que los tiempos salen algo más altos que compilando de uno en uno):

```
4.27 s  src/Game.cpp
4.15 s  vendor/imgui/imgui.cpp
3.79 s  src/system/Logger.cpp
3.79 s  src/system/AudioManager.cpp
3.76 s  src/main.cpp
```

## 2. Fallos de compilación en paralelo

> ¿Hay fallos de compilación con ejecuciones en paralelo? Si es así tratad de ver por qué se producen y procurad solucionarlos.

- `make clean && make -j8`: **0 fallos de 5**
- `make -j4 clean all` (clean y compilación en la misma llamada): **5 fallos de 5**

Errores más frecuentes:

```
      5 make: *** [Makefile:75: game] Error 1
      5 collect2: error: ld returned 1 exit status
      3 /usr/bin/aarch64-linux-gnu-ld.bfd: cannot find build/arm64/src/GameState.o: No such file or directory
      3 /usr/bin/aarch64-linux-gnu-ld.bfd: cannot find build/arm64/src/Game.o: No such file or directory
      2 /usr/bin/aarch64-linux-gnu-ld.bfd: cannot find build/arm64/src/main.o: No such file or directory
```

**Causa:** `clean` y `all` son objetivos independientes (ninguno depende del otro),
así que con `-j` make los lanza a la vez: `clean` hace `rm -rf build game` mientras
`all` compila y enlaza: el enlazador falla con `cannot find build/.../X.o: No such file or directory`
(o el compilador no encuentra el directorio de salida).

**Solución:** no mezclar `clean` con otros objetivos en una llamada paralela; ejecutarlos en
llamadas separadas (`make clean && make -jN`). Comprobación:

- `make clean && make -j4` (llamadas separadas): **0 fallos de 5**

Alternativa en el Makefile (no aplicada): añadir
```make
ifneq ($(filter clean,$(MAKECMDGOALS)),)
.NOTPARALLEL:
endif
```
para que make serialice los objetivos cuando se pide `clean`.

## 3. Compilación con y sin ccache

> Aplicad ccache en la compilación del proyecto y compara el tiempo de ejecución de la compilación con y sin esta herramienta.

| Escenario | -j1 (s) | -j4 (s) |
|-----------|---------|-------------|
| Sin ccache | 31.64 | 10.12 |
| Con ccache, caché vacía (frío) | — | 10.50 |
| Con ccache, caché llena (caliente) | 0.53 | 0.12 |

## 4. Estadísticas tras limpiar ccache y compilar dos veces

> Borrad las estadísticas de ccache y limpiadla. Después, ejecutad dos veces la compilación con esta herramienta y analizad las estadísticas que proporciona la herramienta.

### Compilación 1 (10.50 s)

```
Cache directory:      /home/jose/.cache/ccache
Config file:          /home/jose/.config/ccache/ccache.conf
System config file:   /etc/ccache.conf
Stats updated:        Thu Dec  3 11:50:19 2026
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
  Cleanups:            51
  Hits:                 0 /  29 ( 0.00%)
  Misses:              29 /  29 (100.0%)
  Reads:               57
  Writes:              57
```

**Resumen de esta compilación:** 0 hits, 29 misses, hit rate 0.0 % (1 llamada no cacheable, p. ej. el enlazado; no cuentan en el hit rate)

### Compilación 2 (0.48 s)

```
Cache directory:      /home/jose/.cache/ccache
Config file:          /home/jose/.config/ccache/ccache.conf
System config file:   /etc/ccache.conf
Stats updated:        Thu Dec  3 11:50:19 2026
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
  Cleanups:            51
  Hits:                28 /  58 (48.28%)
  Misses:              30 /  58 (51.72%)
  Reads:              114
  Writes:              58
```

**Resumen de esta compilación:** 28 hits, 1 miss, hit rate 96.6 % (1 llamada no cacheable, p. ej. el enlazado; no cuentan en el hit rate)

Ficheros que usan `__DATE__`/`__TIME__` (ccache no puede reutilizarlos, siempre dan miss):

- `src/DebugOverlay.cpp`

