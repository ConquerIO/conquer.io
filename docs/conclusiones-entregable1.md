# Conclusiones conjuntas: compilación multi-hilo y ccache

Resumen de las 4 ejecuciones del benchmark (una por integrante del grupo).

## Máquinas y condiciones

| Integrante | Equipo | Arquitectura | Núcleos (`nproc`) | Ficheros .cpp | g++ | ccache | Fecha |
|------------|--------|--------------|-------------------|---------------|-----|--------|-------|
| Danil | IdeaPad 3 15ALC6 | x86_64 | 16 | 27 | 15.2.0 | 4.12.3 | 25/11/2026 |
| Israel | HP 250 15.6" G9 | x86_64 | 12 | 27 | 13.3.0 | 4.9.1 | 25/11/2026 |
| Jose | Apple (aarch64) | aarch64 | 4 | 29 | 15.2.0 | 4.12.3 | 03/12/2026 |
| Marcos | (x86_64) | x86_64 | 12 | 29 | 13.3.0 | 4.9.1 | 03/12/2026 |


---

## 1. Tiempos con distintos valores de N en `-jN` (sin ccache)

> ¿A partir de qué valores de N ya no supone una mejora sustancial el incremento en el número de trabajos en paralelo?

### Tiempos (s) y aceleración respecto a `-j1`

| N | Danil (16 núc.) | Israel (12 núc.) | Jose (4 núc.) | Marcos (12 núc.) |
|---|-----------------|------------------|---------------|------------------|
| 1 | 83,21 (1,0x) | 53,56 (1,0x) | 31,64 (1,0x) | 62,08 (1,0x) |
| 2 | 52,77 (1,6x) | 37,65 (1,4x) | 17,62 (1,8x) | 41,26 (1,5x) |
| 4 | 35,78 (2,3x) | 28,74 (1,9x) | **10,12 (3,1x)** | 28,20 (2,2x) |
| 6 | — | 23,52 (2,3x) | — | 31,21 (2,0x) |
| 8 | 25,77 (3,2x) | — | 10,45 (3,0x) | — |
| 12 | — | **19,42 (2,8x)** | — | 22,47 (2,8x) |
| 16 | **23,19 (3,6x)** | — | — | — |
| 24 | — | 19,88 (2,7x) | — | **20,92 (3,0x)** |
| 32 | 22,53 (3,7x) | — | — | — |

En negrita, se muestra el valor que para cada uno de nosostros no le interesa seguir subiendo

### Dónde se satura cada máquina

| Integrante | Último salto con mejora clara | Salto siguiente | Punto de saturación |
|------------|-------------------------------|-----------------|---------------------|
| Danil | 4→8: 28,0 % | 8→16: 10,0 %; 16→32: **2,8 %** | N ≈ 16 (= nproc) |
| Israel | 6→12: 17,4 % | 12→24: **-2,4 %** | N = 12 (= nproc) |
| Jose | 2→4: 42,6 % | 4→8: **-3,3 %** | N = 4 (= nproc) |
| Marcos | 6→12: 28,0 % | 12→24: **6,9 %** | N = 12 (= nproc) |

### Conclusión

- **La mejora se estanca cuando N alcanza el número de hilos de la máquina (`nproc`)**: 16, 12, 4 y 12 respectivamente. Pasar de ahí aporta entre un −3 % y un +7 %, es decir, nada que mejore bastente, e incluso a veces empeora ligeramente por el sobrecoste de planificar más procesos que CPUs.
- **Regla según resultados que se han obtenido:** usar `-j$(nproc)`, ya que subir más no ayuda mientras que bajar de eso sí hace perder tiempo.
- **La aceleración que se obtiene nunca es lineal:** Con 4 núcleos Jose logra 3,1x (~78 % de eficiencia), mientras que las máquinas x86 con 12–16 hilos se quedan en 2,8x–3,7x.
- **Cosas a comentar sobre las ejecuciones de cada fichero:**
  - Danil: el script dice "no se observa saturación" porque el salto 8→16 da justo 10,0 %, pero 16→32 solo da 2,8 %, por lo que la saturación real está en 16.
  - Marcos: el script indica N=4 por la bajada de N=6 (−10,7 %), pero solo se ha hecho una repetición, después N=12 mejora un 28 %. La saturación real de Marcos está en 12.
- **Ficheros más lentos:** `src/Game.cpp`, `src/system/Logger.cpp`, `vendor/imgui/imgui.cpp` y `src/main.cpp` aparecen en el top 5 de **las cuatro** ejecuciones. Sus tiempos salen inflados porque se compilan en paralelo con N trabajos a la vez. Estos ficheros serian los que mirar si queremos reducir el tiempo,

---

## 2. Fallos de compilación en paralelo

> ¿Hay fallos de compilación con ejecuciones en paralelo? Si es así, ¿por qué y cómo se solucionan?

| Caso | Danil | Israel | Jose | Marcos |
|------|-------|--------|------|--------|
| `make clean && make -jN` (llamadas separadas) | 0/5 fallos | 0/5 | 0/5 | 0/5 |
| `make -jN clean all` (misma llamada) | **4/5** fallos | **5/5** | **5/5** | **5/5** |

**Total:** 19 fallos de 20 intentos con `clean` y `all` en la misma llamada paralela, y 0 de 20 cuando se separan.

**Errores observados** (comunes para todos):

- `ld returned 1 exit status` / `make: *** [Makefile:63|75: game] Error 1` → falla el enlazado, ya que el número de línea cambia entre versiones del Makefile.
- En Jose se ve el mensaje exacto: `cannot find build/arm64/src/Game.o: No such file or directory`.
- En Danil e Israel además aparece `make: *** [Makefile:131: clean] Error 1`: el propio `clean` falla al borrar `build/` mientras el compilador sigue creando ficheros dentro.

**Causa:** `clean` y `all` son objetivos independientes. Con `-j`, make los lanza a la vez: `clean` ejecuta `rm -rf build game` mientras `all` compila y enlaza, de modo que los `.o` desaparecen justo antes, o durante, la fase de enlazado. Es una condición de carrera de los hilos, no un fallo del compilador.

**Solución:**

1. **Aplicada y verificada:** no mezclar `clean` con otros objetivos en una llamada paralela, por ejemplo:
   ```bash
   make clean && make -jN
   ```
2. **Alternativa en el Makefile:** serializar los objetivos cuando se pide `clean`:
   ```make
   ifneq ($(filter clean,$(MAKECMDGOALS)),)
   .NOTPARALLEL:
   endif
   ```

El resto de compilaciones paralelas no dieron ningún fallo.

---

## 3. Compilación con y sin ccache

> Aplicad ccache en la compilación del proyecto y comparad el tiempo con y sin esta herramienta.

### Tiempos (s)

| Escenario | Danil -j1 | Danil -j16 | Israel -j1 | Israel -j12 | Jose -j1 | Jose -j4 | Marcos -j1 | Marcos -j12 |
|-----------|-----------|------------|------------|-------------|----------|----------|------------|-------------|
| Sin ccache | 83,21 | 23,19 | 53,56 | 19,42 | 31,64 | 10,12 | 62,08 | 22,47 |
| ccache, caché vacía (frío) | — | 22,83 | — | 19,85 | — | 10,50 | — | 26,20 |
| ccache, caché llena (caliente) | 1,69 | 1,25 | 0,91 | 0,18 | 0,53 | 0,12 | 1,10 | 1,03 |

### Factores de mejora y sobrecoste

| Integrante | Caliente vs sin ccache (-j1) | Caliente vs sin ccache (-jN) | Sobrecoste en frío (-jN) |
|------------|------------------------------|------------------------------|--------------------------|
| Danil | ~49x | ~19x | −1,6 % |
| Israel | ~59x | ~108x | +2,2 % |
| Jose | ~60x | ~84x | +3,8 % |
| Marcos | ~56x | ~22x | +16,6 % |

### Conclusión

- **Con la caché caliente, la compilación pasa de decenas de segundos a ~1 s o menos** (entre ~19x y ~108x más rápido en `-jN`, y ~50–60x en `-j1`). Es una mejora muy superior a la que da el paralelismo (≈3x).
- **Con la caché fría, ccache casi no penaliza:** el sobrecoste es del orden de un 0–4 %. El +16,6 % de Marcos es un valor atípico, por lo que puede considerarse ruido.
- **Con la caché caliente el paralelismo apenas aporta** (p. ej. Marcos 1,10 → 1,03 s; Danil 1,69 → 1,25 s): ya no hay compilaciones que repartir, solo queda el enlazado y las consultas a la caché.
- Las diferencias entre máquinas en caliente dependen sobre todo del disco/sistema de ficheros y del tiempo de enlazado, no de ccache.
- **Resumen:** ccache y `-j` se complementan: `-jN` acelera cuando hay que compilar de verdad y ccache evita recompilar lo que no ha cambiado.

---

## 4. Estadísticas tras limpiar ccache y compilar dos veces

> Borrad las estadísticas y limpiad la caché. Ejecutad dos veces la compilación y analizad las estadísticas.

### Resultados por compilación

| | Danil | Israel | Jose | Marcos |
|---|-------|--------|------|--------|
| Compilación 1: tiempo | 22,27 s | 20,25 s | 10,50 s | 30,27 s |
| Compilación 1: hits / misses | 0 / 27 | 0 / 27 | 0 / 29 | 0 / 29 |
| Compilación 1: hit rate | 0,0 % | 0,0 % | 0,0 % | 0,0 % |
| Compilación 2: tiempo | 1,32 s | 0,81 s | 0,48 s | 1,24 s |
| Compilación 2: hits / misses | 26 / 1 | 26 / 1 | 28 / 1 | 28 / 1 |
| Compilación 2: hit rate | 96,3 % | 96,3 % | 96,6 % | 96,6 % |
| Compilación 2: hit rate acumulado en `ccache -s` | 48,15 % | 48,15 % | 48,28 % | 48,28 % |

### Análisis

- **Compilación 1 (caché vacía):** todo son *misses* y hit rate 0 %. Se escriben ~53–57 ficheros en la caché, ocupando 0,04 % de los 5 GiB disponibles.
- **Compilación 2:** todos los `.cpp` salvo uno dan *hit* directo. El tiempo cae un 93–98 % respecto a la primera compilación.
- **Por qué `ccache -s` marca ~48 % en la segunda:** las estadísticas son acumuladas, 26 hits sobre 54 llamadas (27 de la primera + 27 de la segunda) = 48 %. El hit rate real de la segunda ejecución sale de restar las dos lecturas: 26 hits / 27 = **96,3 %**.
- **Llamadas no cacheables:** 1 por compilación: el enlazado nunca se cachea, por eso aparece "96,4–96,7 % cacheable" y no 100 %.
- **El único *miss* de la segunda ejecución es siempre `src/DebugOverlay.cpp`**, que usa `__DATE__`/`__TIME__`. Como su contenido cambia en cada compilación, ccache no puede reutilizarlo.

---

## Conclusiones finales

1. **Paralelismo:** usar `-j` igual al número de hilos de la máquina, más allá no hay mejora. La aceleración real está entre 2,8x y 3,7x, no lineal.
2. **Fallos:** el único fallo reproducible es mezclar `clean` y `all` en una misma llamada `make -jN`; se resuelve ejecutándolos por separado o con `.NOTPARALLEL` condicional.
3. **ccache:** con caché caliente la compilación completa baja a ~0,1–1,3 s y con caché fría el coste extra es despreciable.
4. **Estadísticas:** el hit rate de la segunda ejecución es ~96 % donde el único *miss* es `DebugOverlay.cpp` por `__DATE__`/`__TIME__`.
