# Conquer.io

**Conquer.io** es un juego 2D de estrategia en tiempo real (RTS) en el que cada píxel de tierra puede convertirse en parte de tu territorio. Expándete, administra tus tropas y compite contra rivales controlados por inteligencia artificial hasta dominar el mapa.

---

## Sobre el juego

Conquer.io es un juego de estrategia en tiempo real inspirado en [Territorial.io](https://territorial.io). La partida se desarrolla sobre un mapa formado por píxeles: el agua no se puede conquistar, la tierra libre ofrece una expansión sencilla y los territorios enemigos requieren tropas para ser capturados.

El objetivo es conquistar el **100 % de la tierra ocupable** o ser el último jugador que permanezca en pie.

## Características

- **Mapas territoriales:** mapas representados mediante una cuadrícula de píxeles, con tierra, agua y territorios controlados por jugadores.
- **Conquista y combate:** expande tu territorio en las cuatro direcciones cardinales y ataca zonas rivales.
- **Gestión de tropas:** administra tus tropas y decide cuánto invertir en cada ataque.
- **Crecimiento de tropas:** sistema de crecimiento mediante interés decreciente y un límite relacionado con el territorio conquistado.
- **Rivales con IA:** bots con distintos niveles de dificultad y comportamientos estratégicos.
- **Alianzas y recomendaciones:** forma alianzas con bots y sugiéreles el siguiente objetivo que deben atacar.
- **Barcos y desembarcos:** transporta tropas por mar para atacar enemigos o colonizar islas neutrales.
- **Interfaz minimalista:** el mapa y la información esencial son el centro de la experiencia.
- **Overlay de depuración:** panel de información técnica y de partida activable con `F1`.
- **Versión web:** el juego se compila a WebAssembly con Emscripten y se puede jugar desde el navegador.
- **6 idiomas:** español, inglés, alemán, francés, portugués e italiano, seleccionables desde ajustes.

## Cómo jugar

1. Inicia una partida y selecciona las opciones disponibles.
2. Elige dónde establecer tu territorio inicial durante la fase de colocación.
3. Cuando comience la partida, amplía tu dominio y acumula tropas.
4. Selecciona una zona y ataca cuando la acción esté disponible.
5. Equilibra la expansión con la reserva de tropas necesaria para enfrentarte a tus rivales.
6. Conquista toda la tierra ocupable para ganar.

### Territorio y ataques

- **Agua:** no se puede conquistar y no cuenta para el porcentaje total de territorio ocupable.
- **Tierra libre:** no ofrece resistencia, por lo que resulta más sencilla de capturar.
- **Territorio enemigo:** puede oponer resistencia y consumir tropas durante el ataque.
- **Fronteras:** la expansión se realiza arriba, abajo, a izquierda y derecha; las diagonales no cuentan como adyacencia.

### Tropas y crecimiento

Las tropas aumentan con el paso del tiempo mediante un sistema de interés que disminuye a medida que el jugador se aproxima a su límite de tropas. Ese límite depende de la cantidad de territorio conquistado. Atacar consume tropas, así que elegir cuándo expandirse forma parte de la estrategia.

## Inteligencia artificial

Los bots tienen varios niveles de dificultad que modifican su agresividad, tiempos de ataque, gestión de tropas, alianzas y coordinación. Pueden:

- Expandirse por tierra y atacar territorios enemigos.
- Usar barcos para atacar por mar o colonizar islas neutrales.
- Proponer y aceptar alianzas, donar tropas y traicionar aliados.
- Coordinar ataques en los niveles más altos.
- Recibir recomendaciones de ataque del jugador cuando existe una alianza.

## Overlay de depuración

Con `F1` se puede mostrar u ocultar una capa de depuración sobre la partida. Está pensada para consultar información de la simulación y del rendimiento sin abandonar el juego.

Entre los datos contemplados se encuentran:

- Entidades y dimensiones del mapa.
- Tropas, interés y porcentaje de territorio.
- Información de los bots.
- FPS y tiempo por frame.
- Datos técnicos del entorno gráfico y de ejecución.

## Tecnologías

| Tecnología | Uso |
|---|---|
| **C++** | Lógica y sistemas del juego |
| **raylib** | Ventana, gráficos, entrada y renderizado |
| **EnTT** | Entity Component System: entidades, componentes, sistemas y eventos |
| **ImGui** | Interfaz del overlay de depuración |
| **rlImGui** | Integración de ImGui con raylib |
| **Emscripten** | Compilación a WebAssembly para la versión web |
| **spdlog** | Logging estructurado |
| **GNU gettext / libintl** | Localización en varios idiomas |
| **Boost.Test y CTest** | Pruebas automáticas |
| **CPack** | Empaquetado para Linux y Windows |
| **Git y GitHub** | Control de versiones y colaboración |
| **GitHub Issues y Pull Requests** | Seguimiento de tareas, incidencias y revisión de cambios |

## Instalación y ejecución

### Requisitos

Para compilar el proyecto desde el código fuente, necesitarás:

- Git.
- Un compilador compatible con C++.
- raylib y las dependencias necesarias para tu sistema operativo.
- Las dependencias adicionales incluidas o configuradas en el proyecto, como ImGui, rlImGui y spdlog.
- `gettext` para compilar las traducciones.
- CMake y `libboost-test-dev` para compilar y ejecutar las pruebas con CTest.
- Emscripten solo si vas a compilar la versión web.

### Descargar el repositorio

```bash
git clone https://github.com/ConquerIO/conquer.io.git
cd conquer.io
```

### Compilar con scripts

Para arquitecturas x86 utilizar:
```bash
./build.sh
```

Para arquitecturas ARM utilizar:
```bash
./buildArm64.sh
```

Y para ejecutar lanza el ejecutable:
```bash
./game
```

### Compilar con Makefile

Alternativa a los scripts, con compilación incremental:

```bash
make
make run
make -j$(nproc)
make clean
```

| Comando | Qué hace |
|---|---|
| `make` / `make all` | Compila el juego en `./game`. |
| `make run` | Compila y ejecuta `./game`. |
| `make clean` | Borra `build/`, `build-web/` y el binario. |
| `make ARCH=arm64` | Fuerza la arquitectura (`x86` o `arm64`). Por defecto se detecta con `uname -m`. |
| `make VERIFY=1` | Activa `CONQUER_VERIFY_COUNTS`: comprueba en cada frame que los contadores de celdas cuadran con el mapa (lento, solo para pruebas; requiere `make clean` al cambiarlo). Con CMake: `-DCONQUER_VERIFY_COUNTS=ON`. |
| `make web`, `make web-serve`, `make web-chrome` | Versión web (ver [más abajo](#versión-web-emscripten)). |
| `make ccache-stats` | Muestra las estadísticas de ccache. |
| `make clean-ccache-stats` | Pone a cero las estadísticas de ccache (conserva la caché). |
| `make clean-ccache` | Vacía la caché de ccache (conserva las estadísticas). |

Notas:

- Todos los `.cpp` bajo `src/` se detectan automáticamente; no hay que registrar archivos nuevos.
- Para compilar es necesario tener `gettext` instalado para generar las traducciones.
- Si [ccache](https://ccache.dev/) está instalado se usa solo, y las recompilaciones son mucho más rápidas.
- Los objetos se guardan en `build/<arquitectura>/`, así que x86 y ARM64 no se pisan.
- Para añadir una librería, amplía la variable `LIBS` del `Makefile`.

### Compilar con CMake

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build -j"$(nproc)"
```

### Ejecutar los tests

```bash
cmake -S . -B build/tests -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build/tests -j"$(nproc)"
ctest --test-dir build/tests --output-on-failure
```

### Empaquetado

```bash
cmake --build build --target package
```

### Versión web (Emscripten)

El juego también se puede compilar a WebAssembly y ejecutar en el navegador.

```bash
# 1. Instalar emsdk
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk && ./emsdk install latest && ./emsdk activate latest

# 2. Activarlo en esta terminal (hay que repetirlo en cada terminal nueva)
source ./emsdk_env.sh

# 3. Clonar, compilar y servir el juego
cd ..
git clone https://github.com/ConquerIO/conquer.io.git
cd conquer.io
make web-serve
```

Abre http://localhost:8080: debería cargar el menú del juego. Si no carga, abre la consola del navegador (F12) y comprueba que tiene WebGL. Si estás en una máquina virtual y no hay WebGL, usa `make web-chrome` (ver tabla de comandos).

#### Requisitos y detalles

Requisitos adicionales:

- [emsdk](https://emscripten.org/docs/getting_started/downloads.html) instalado y activo (pasos en la prueba rápida de arriba). No viene en el repositorio.
- `gettext` para generar los catálogos `.mo` antes de empaquetar los assets.
- Python 3, solo para servir los archivos en local.
- `vendor/lib/web/libraylib.a`: raylib compilada para web, que ya viene en el repositorio. Para regenerarla, desde el código fuente de raylib (`src/`): `make PLATFORM=PLATFORM_WEB`.

Comandos:

| Comando | Qué hace |
|---|---|
| `make web` | Compila y genera `build-web/index.html` |
| `make web-serve` | Compila y sirve el juego en http://localhost:8080. |
| `make web-chrome` | Igual que `web-serve`, pero abre Chrome con `--ignore-gpu-blocklist` (útil en máquinas virtuales donde Chrome bloquea WebGL) y para el servidor al cerrarlo. |

Opciones: `WEB_PORT=8081` cambia el puerto y `CHROME=/ruta/al/navegador` elige el navegador.

`index.html` no funciona abriéndolo con doble clic: hay que servirlo por HTTP (por ejemplo con `make web-serve`).

Limitaciones de la versión web:

- Requiere un navegador con WebGL.
- El botón SALIR del menú está oculto.
- Los ajustes de ventana y pantalla completa no están disponibles en la versión web.
- El overlay `F1` no muestra estadísticas del sistema.
- Solo hay controles de ratón y teclado.

## Arquitectura

El juego sigue el patrón **ECS (Entity Component System)** con [EnTT](https://github.com/skypjack/entt):

- **Entidades**: identificadores (`entt::entity`) sin lógica. Cada nación (jugador y bots), barco y desembarco es una entidad, igual que cada widget de la interfaz.
- **Componentes**: estructuras de datos simples que se asocian a las entidades (`Troops`, `Territory`, `Attack`, `BotBrain`, `Boat`, `UiRect`...).
- **Sistemas**: funciones libres que recorren las entidades con ciertos componentes y aplican las reglas (expansión, crecimiento, IA, barcos, layout y dibujo de la UI...).
- **Recursos**: datos globales de la partida guardados en `registry.ctx()` (mapa, alianzas, estado de la partida, pathfinder, el generador aleatorio con semilla, `Random`, del que sale toda la aleatoriedad de la partida, y `MapTopology`, con las masas de tierra y los cuerpos de agua del mapa para responder sin recorrerlo si hay ruta en barco o qué islas siguen libres).
- **Eventos**: los sistemas encolan eventos (`AllianceEvent`, `NationEliminated`, `MatchEnded`) en un `entt::dispatcher` y la interfaz se suscribe a ellos.

`match/Match` es la dueña del registry de la partida y ejecuta los sistemas en orden en cada `update()`. Cada estado (`MenuState`, `MainGameState`) tiene además su propio registry para la interfaz.

```
po/                 catálogos fuente de traducción gettext
tests/              pruebas con Boost.Test y CTest
src/
├── main.cpp
├── app/            máquina de estados (StateMachine, GameState)
├── states/         pantallas: MenuState y MainGameState
├── config/         configuración de la partida y dificultad de los bots
├── world/          mapa, generación procedural y pathfinding por agua
├── match/          Match: registry de la partida y orden de los sistemas
├── ecs/
│   ├── components/ game/ (naciones, ataques, barcos...)  ui/ (widgets e interacción)
│   ├── systems/    game/ (spawn, IA, expansión, barcos...)  ui/ (layout, input, render, avisos)
│   ├── resources/  estado de la partida, alianzas y eventos
│   ├── queries/    consultas de solo lectura (naciones, territorio, agua)
│   └── factories/  creación de naciones, barcos y pantallas de la interfaz
├── render/         dibujo del mapa, HUD y overlay de depuración
├── ui/             tema, escalado, sprites, fuentes y dibujo de widgets
└── services/       ajustes, audio, logs, recursos y estadísticas del sistema
```

Para añadir una mecánica nueva, lo habitual es crear sus componentes en `ecs/components/`, un sistema en `ecs/systems/` y llamarlo desde `Match::update()` en el punto adecuado del orden.

## Desarrollo y contribuciones

El proyecto organiza el trabajo mediante ramas y Pull Requests para revisar los cambios antes de integrarlos en las ramas principales. Los mensajes de commit siguen la convención **Conventional Commits**.

Prefijos habituales:

- `feat:` nueva funcionalidad.
- `fix:` corrección de errores.
- `refactor:` mejora interna sin cambiar el comportamiento esperado.
- `docs:` cambios en documentación.

---

