# Resultados: compilación multi-hilo y ccache

- Fecha: 2026-11-25 15:24
- Máquina: x86_64, 16 núcleos (nproc)
- CPU: desconocida
- GNU Make 4.4.1, g++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0
- ccache: ccache version 4.12.3
- Ficheros .cpp: 27
- Repeticiones por N: 1

## 1. Tiempos con distintos valores de N en -jN (sin ccache)

> Comprobad tiempos de ejecución de la compilación con diversos valores para N en -jN.
> ¿A partir de qué valores de N ya no supone una mejora sustancial el incremento en el número de trabajos en paralelo?

| N | Media (s) | Aceleración vs -j1 | Mejora vs N anterior |
|---|-----------|--------------------|----------------------|
| 1 | 83,21 | 1,0x | — |
| 2 | 52,77 | 1,6x | 36,6 % |
| 4 | 35,78 | 2,3x | 32,2 % |
| 8 | 25,77 | 3,2x | 28,0 % |
| 16 | 23,19 | 3,6x | 10,0 % |
| 32 | 22,53 | 3,7x | 2,8 % |

**Conclusión:** con los N probados, cada incremento mejora al menos un 10 %: no se observa saturación.

Ficheros más lentos de compilar (sin ccache; se compilan 16 a la vez,
así que los tiempos salen algo más altos que compilando de uno en uno):

```
21,48 s  src/ui/UiSprites.cpp
21,39 s  src/Game.cpp
21,09 s  vendor/imgui/imgui.cpp
20,05 s  src/main.cpp
19,70 s  src/system/Logger.cpp
```

## 2. Fallos de compilación en paralelo

> ¿Hay fallos de compilación con ejecuciones en paralelo? Si es así tratad de ver por qué se producen y procurad solucionarlos.

- `make clean && make -j32`: **0 fallos de 5**
- `make -j16 clean all` (clean y compilación en la misma llamada): **4 fallos de 5**

Errores más frecuentes:

```
      3 make: *** [Makefile:63: game] Error 1
      3 collect2: error: ld returned 1 exit status
      1 make: *** [Makefile:131: clean] Error 1
```

**Causa:** `clean` y `all` son objetivos independientes (ninguno depende del otro),
así que con `-j` make los lanza a la vez: `clean` hace `rm -rf build game` mientras
`all` compila y enlaza: el enlazador falla con `cannot find build/.../X.o: No such file or directory`
(o el compilador no encuentra el directorio de salida).

**Solución:** no mezclar `clean` con otros objetivos en una llamada paralela; ejecutarlos en
llamadas separadas (`make clean && make -jN`). Comprobación:

- `make clean && make -j16` (llamadas separadas): **0 fallos de 5**

Alternativa en el Makefile (no aplicada): añadir
```make
ifneq ($(filter clean,$(MAKECMDGOALS)),)
.NOTPARALLEL:
endif
```
para que make serialice los objetivos cuando se pide `clean`.

## 3. Compilación con y sin ccache

> Aplicad ccache en la compilación del proyecto y compara el tiempo de ejecución de la compilación con y sin esta herramienta.

| Escenario | -j1 (s) | -j16 (s) |
|-----------|---------|-------------|
| Sin ccache | 83,21 | 23,19 |
| Con ccache, caché vacía (frío) | — | 22,83 |
| Con ccache, caché llena (caliente) | 1,69 | 1,25 |

## 4. Estadísticas tras limpiar ccache y compilar dos veces

> Borrad las estadísticas de ccache y limpiadla. Después, ejecutad dos veces la compilación con esta herramienta y analizad las estadísticas que proporciona la herramienta.

### Compilación 1 (22,27 s)

```
Cache directory:      /home/danil/.cache/ccache
Config file:          /home/danil/.config/ccache/ccache.conf
System config file:   /etc/ccache.conf
Stats updated:        Wed Nov 25 15:34:37 2026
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

### Compilación 2 (1,32 s)

```
Cache directory:      /home/danil/.cache/ccache
Config file:          /home/danil/.config/ccache/ccache.conf
System config file:   /etc/ccache.conf
Stats updated:        Wed Nov 25 15:34:38 2026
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

