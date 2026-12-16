# Guía de migración: de la estructura anterior a ECS (EnTT)

Esta guía compara la rama `feat/ecs-entt` con la versión anterior a ECS (`56d272b`, versión 1.0.1).

## 1. Qué ha cambiado, en resumen

Antes casi toda la partida vivía en dos clases muy grandes:

- **`Game`** (1731 líneas) tenía los datos, la lógica y las consultas de la partida.
- **`MainGameState`** (2037 líneas) tenía la entrada, el render, el HUD y los menús.

Ahora eso se reparte así:

- **Componentes**: los datos.
- **Sistemas**: las reglas.
- **Recursos**: los datos globales.
- **Consultas** y **factorías**.

`Match` es el dueño de todo esto y ejecuta los sistemas en orden.

## 2. Los conceptos ECS en este proyecto

| Concepto | Qué es aquí | Ejemplo |
|---|---|---|
| **Entidad** | Un identificador `entt::entity` sin lógica | Una nación, un barco, un desembarco, un botón |
| **Componente** | Un `struct` de datos que se le pega a una entidad | `Troops`, `Attack`, `BotBrain`, `UiRect` |
| **Sistema** | Una función libre que recorre las entidades con ciertos componentes | `troop_growth_system::update(reg, dt)` |
| **Recurso** | Un dato global de la partida guardado en `registry.ctx()` | `Map`, `MatchState`, `AllianceManager`, `Random` |
| **Evento** | Un aviso encolado en el `entt::dispatcher` | `AllianceEvent`, `NationEliminated`, `MatchEnded` |

Equivalencias básicas:

- `Entity*` pasa a ser `entt::entity`.
- `nullptr` pasa a ser `entt::null`.
- `delete entity` pasa a ser `registry.destroy(e)`.

## 3. Carpetas

Antes todo estaba plano en `src/`, salvo `system/` y `ui/`. Ahora:

```
src/
├── app/        StateMachine, GameState            (antes en src/)
├── states/     MainGameState, MenuState          (antes en src/)
├── config/     GameConfig                         (antes en src/)
├── world/      Map, MapGenerator, WaterPathfinder, TerritoryCell, MapTopology (nuevo)
├── match/      Match                              (sustituye a Game)
├── ecs/
│   ├── components/game/  Nation, Attack, Boat, BotBrain, NavalAssault, Target
│   ├── components/ui/    Widget, Interaction, Tags
│   ├── systems/game/     Spawn, Alliance, Death, Boat, NavalAssault, Victory,
│   │                     TroopGrowth, PlayerAttack, BotAI, Expansion, Ownership, CombatActions
│   ├── systems/ui/       UiLayout, UiInput, UiRender, Toast, UiCommands
│   ├── resources/        MatchState, Events, Random, AllianceManager
│   ├── queries/          NationQueries, TerritoryQueries, WaterQueries
│   └── factories/        NationFactory, BoatFactory, GameUiFactory, MenuUiFactory
├── render/     MapRenderer, Hud, DebugOverlay     (sacados de MainGameState)
├── ui/         UiTheme, UiLayout, UiSprites, UiDraw, UiFonts (UiWidgets desaparece)
└── services/   AppSettings, AudioManager, Logger, ResourceManager, SystemStats (antes system/)
```

## 4. Dónde está ahora cada cosa

### Naciones (antes `Entity` / `Player` / `Bot`)

| Antes | Ahora |
|---|---|
| `Entity::name`, `color` | `NationInfo` |
| `Entity::id` | `NationIndex` (0 es el jugador, 1..n son los bots) |
| `troops` | `Troops` |
| `cell_count`, `addCell()`, `removeCell()` | `Territory` (lo mantiene solo `ownership::transferCell`) |
| `frontier` | `Frontier` |
| `target`, `attack_fuel`, `attack_resistence` | `Attack { target, fuel, resistance, expand_timer }` |
| Los timers de `Bot` | `BotBrain` (la configuración sigue en `BotTuning`, ahora en ctx) |
| Saber que es el jugador (`entities[0]`) | Etiqueta `PlayerControlled` o `MatchState::player` |
| `Game::createEntities` | `nation_factory::createAll` / `createPlayer` / `createBot` |
| — (nuevo) | `Coast`, `RegionPresence`, `TerritoryShape`: cachés incrementales para barcos y etiquetas |

### Barcos y desembarcos

| Antes | Ahora |
|---|---|
| Clase `Boat` con `update()` y `vector<unique_ptr<Boat>>` | Entidad con `Boat`, `Position` y `Waypoints`, creada con `boat_factory::createBoat` |
| `Game::updateBoats`, `decayBoatTroops`, `spawnBoat*` | `boat_system::update`, `decay`, `spawnBoat`, `spawnBoatToNeutral` |
| `Game::NavalAssault` (vector privado) | Componente `NavalAssault` + `naval_assault_system` |

### Estado global de `Game`, que ahora está en `registry.ctx()`

| Antes (miembros de `Game`) | Ahora (recurso) |
|---|---|
| `current_phase`, `spawn_timer`, `game_time`, `tick_timer`, `game_over`, `winner` | `MatchState` |
| `changed_cells`, `map_version`, `map_generation` | `MapChanges` |
| `map`, `water_pathfinder`, `alliances`, `config`, `tuning` | `Map`, `WaterPathfinder`, `AllianceManager`, `GameConfig`, `BotTuning` |
| `std::rand()` repartido por el código | `Random` (una sola semilla, que se fija con `./game --seed N`) |
| — | `MapTopology` (nuevo): masas de tierra y cuerpos de agua precalculados |

### `Game::update` troceado en sistemas

El orden está en `Match::update` (`src/match/Match.cpp`) y es el mismo que tenía el antiguo `Game::update`:

```
SPAWN    → spawn_system                (antes placePlayerAndStart / placeBots)
PLAYING  → alliance_system             (respuestas a solicitudes de alianza)
         → death_system                (el bucle que borraba entidades sin píxeles)
         → boat_system
         → naval_assault_system
         → victory_system
         → troop_growth_system         (updateTroopGrowth)
         → player_attack_system        (Player::shouldAttack + expansión)
         → bot_ai_system               (chooseBotTarget, tryBotDonation, tryBotAlliance…)
         → events().update()           (entrega los eventos del frame)
```

Funciones compartidas:

- `expansion_system::expand` (antes `expandTerritory`).
- `combat::beginAttack` / `endAttack` (antes `Entity::beginAttack` / `endAttack`).

### Helpers privados de `Game`, que ahora son consultas

| Namespace | Contiene (antes métodos privados de `Game`) |
|---|---|
| `nation::` | `ordered`, `player`, `alive`, `troops`, `cellCount`, `interest`, `troopLimit`, `attackResistance`… |
| `territory::` | `isFrontierCell`, `rebuildFrontier`, `addExposedFrontier`, `randomNeighbor`, `findCoordinatedTarget`… |
| `water::` | `collectWaterNeighbors`, `analyzeNeutralLand`, `boatRoute`, `canTravelByWater`, `canBoatToNeutral`… |

### Cambio de dueño de una celda

Antes, `addCell()` / `removeCell()` y el repintado estaban repartidos por varios sitios. Ahora todo pasa por **`ownership::transferCell(reg, map, x, y, newOwner)`**, que actualiza a la vez:

- `Territory`, `Coast`, `RegionPresence` y `TerritoryShape`.
- Las celdas neutrales de `MapTopology`.
- `MapChanges`.

### Avisos a la interfaz

Antes `Game::takeAllianceEvents(vector&)` hacía de cola manual. Ahora hay un `entt::dispatcher` con tres eventos: `AllianceEvent`, `NationEliminated` y `MatchEnded`.

### Interfaz

| Antes | Ahora |
|---|---|
| `MainGameState` hacía todo | `states/MainGameState` (906 líneas) + `render/MapRenderer` + `render/Hud` + `game_ui` (GameUiFactory) |
| Clase `ContextMenu` | Widgets `MenuItem` dentro de la pantalla `game_ui::ContextMenu` |
| `UiWidgets`: `Button`, `TextField`, `Checkbox`, `Slider` con `update()` / `draw()` | Componentes `ThemedButton`, `UiTextField`, `UiCheckbox`, `UiSlider`, `UiStepper`… |
| Flags `hovered`, `enabled`, `focused` | Etiquetas `Hovered`, `Disabled`, `Focused`, `Visible`, `Hidden`, `Selected` |
| `button.clicked` | Componente `OnClick { action }` y `ui_input_system::processScreen()` devuelve las acciones |
| Posiciones calculadas a mano | `UiPlacement` (ancla) + `ui_layout_system`, que calcula `UiRect` |
| `MenuState` (953 líneas) | `states/MenuState` (543 líneas) + `menu_ui` (MenuUiFactory) |

Cada estado (`MenuState`, `MainGameState`) tiene **su propio registry de UI**, separado del registry de la partida.

## 5. Chuleta: antes → ahora

```cpp
// Tropas de una nación
entity->getTroops();                       // antes
reg.get<Troops>(e).value;                  // ahora (dentro de sistemas)
nation::troops(reg, e);  match.troops(e);  // ahora (desde fuera)

// ¿Es el jugador?
entity == game.getPlayer();                         // antes
reg.all_of<PlayerControlled>(e);                    // ahora
e == reg.ctx().get<MatchState>().player;            // o así

// Recorrer los bots
for (Entity* ent : entities) if (auto* bot = dynamic_cast<Bot*>(ent)) {...}   // antes
for (auto [e, brain, troops] : reg.view<BotBrain, Troops>().each()) {...}     // ahora

// Datos globales
game.getMap();  this->alliances;                   // antes
reg.ctx().get<Map>();  reg.ctx().get<AllianceManager>();   // ahora

// Atacar
entity->beginAttack(ratio, resistance);            // antes
combat::beginAttack(reg, e, Target::enemy(victim), ratio);  // ahora
combat::endAttack(reg, e);

// Conquistar una celda
map.setOwner(...); owner->addCell(); old->removeCell(); changed_cells.push_back(...);  // antes
ownership::transferCell(reg, map, x, y, newOwner);  // ahora: todo en una llamada

// Lanzar un evento y suscribirse
alliance_events.push_back({...});                          // antes
enqueueEvent(reg, AllianceEvent{AllianceEvent::Type::Accepted, name});   // ahora
match.events().sink<AllianceEvent>().connect<&MainGameState::onAllianceEvent>(*this);

// Aleatoriedad
std::rand() % n;                           // antes
reg.ctx().get<Random>().index(n);          // ahora (respeta --seed)
```

### Operaciones básicas de EnTT

Las llamadas que más se usan, sin comparar con la versión anterior:

```cpp
// Crear una entidad y darle componentes
entt::entity e = reg.create();
reg.emplace<Troops>(e, 100);               // componente con datos
reg.emplace<PlayerControlled>(e);          // etiqueta (struct vacío)

// Leer y consultar
Troops& troops = reg.get<Troops>(e);       // falla si no lo tiene
if (auto* boat = reg.try_get<Boat>(e)) {}  // nullptr si no lo tiene
bool esJugador = reg.all_of<PlayerControlled>(e);

// Quitar y destruir
reg.remove<Attack>(e);                     // no falla si no lo tiene
reg.destroy(e);                            // borra la entidad y todos sus componentes

// Recorrer entidades que tienen varios componentes
for (auto [e, brain, troops] : reg.view<BotBrain, Troops>().each()) {}
reg.view<Troops, const Territory>().each(grow);   // con una función: grow(Troops&, const Territory&)

// Recursos globales
reg.ctx().emplace<MatchState>();           // registrarlo (en el constructor de Match)
MatchState& state = reg.ctx().get<MatchState>();
```

Convenciones del proyecto:

- **`const` en las vistas** para los componentes que el sistema solo lee (`view<Troops, const Territory>`). Así se ve de un vistazo qué modifica cada sistema.
- **Las etiquetas son `struct` vacíos** (`PlayerControlled`, `Hovered`, `Disabled`, `Visible`…). No tienen datos: se ponen con `emplace`, se quitan con `remove` y se consultan con `all_of<>` o metiéndolas en una vista.

## 6. Cómo añadir una mecánica nueva

1. **Datos**: crea un `struct` en `ecs/components/game/`. Si el dato es global, va en `ecs/resources/` y se registra con `ctx().emplace<>()` en el constructor de `Match`.
2. **Reglas**: crea un sistema `ecs/systems/game/MiSistema.{hpp,cpp}` con `namespace mi_sistema { void update(entt::registry&, float dt); }`.
3. **Orden**: llámalo desde `Match::update()` en el punto que le toque.
4. **Creación**: si hacen falta entidades nuevas, añade una factoría en `ecs/factories/`.
5. **Avisos a la UI**: crea un evento en `Events.hpp`, encólalo con `enqueueEvent` y suscríbete desde el estado.
6. **UI**: crea los widgets en `GameUiFactory`/`MenuUiFactory` con un `OnClick{acción}` nuevo en el enum `Action` y trata esa acción en el estado.

No hay que tocar el build: tanto el Makefile como el CMake detectan los `.cpp` nuevos.

### Plantilla: un sistema real

`src/ecs/systems/game/TroopGrowthSystem.cpp` es corto y tiene la forma típica de un sistema: lee un recurso de `ctx()`, recorre una vista y modifica componentes.

```cpp
namespace troop_growth_system {

namespace {
void grow(Troops& troops, const Territory& territory)
{
    const float pixels = static_cast<float>(territory.cells);
    const float currentTroops = static_cast<float>(troops.value);
    const float interest = nation::calculateInterest(currentTroops, pixels);

    const double newTroops = currentTroops < 1.0f ? 1.0 : currentTroops * (1.0 + interest);
    troops.value = static_cast<std::size_t>(newTroops);
}
}

void update(entt::registry& registry, float deltaTime)
{
    MatchState& state = registry.ctx().get<MatchState>();   // recurso global
    state.tick_timer += deltaTime;

    while (state.tick_timer >= TICK_INTERVAL)
    {
        state.tick_timer -= TICK_INTERVAL;

        registry.view<Troops, const Territory>().each(grow); // todas las naciones
        boat_system::decay(registry);
    }
}

} // namespace troop_growth_system
```

### Ejemplo completo: cómo están hechos los barcos

Los barcos usan todos los pasos anteriores con código que ya está en el juego. Los fragmentos están recortados; el código completo está en los archivos indicados.

**1. Componentes** (`ecs/components/game/Boat.hpp`). Un barco es una entidad con tres componentes:

```cpp
struct Boat {
    entt::entity owner = entt::null;
    Target assault_target;     // nación enemiga o tierra neutral
    unsigned long troops = 0;  // tropas embarcadas (su propio combustible)
};

struct Position { Vector2 value{0.0f, 0.0f}; };

struct Waypoints {
    std::vector<Vector2> path;
    std::size_t next = 0;
    bool arrived() const { return next >= path.size(); }
};
```

`Position` y `Waypoints` son genéricos y podrían reutilizarse para cualquier cosa que se mueva por una ruta.

**2. Factoría** (`ecs/factories/BoatFactory.cpp`). Se crea la entidad y se le ponen sus componentes:

```cpp
entt::entity createBoat(entt::registry& registry, entt::entity owner, std::vector<Vector2> path,
                        const Target& target, unsigned long troops)
{
    const entt::entity boat = registry.create();
    registry.emplace<Boat>(boat, owner, target, troops);
    registry.emplace<Position>(boat, path.empty() ? Vector2{0.0f, 0.0f} : path.front());
    const std::size_t next = path.empty() ? 0 : 1;
    registry.emplace<Waypoints>(boat, std::move(path), next);
    return boat;
}
```

**3. Acción** (`boat_system::spawnBoat` en `ecs/systems/game/BoatSystem.cpp`). Los bots la llaman directamente y el jugador a través de `Match::spawnBoat`. Valida con consultas, modifica componentes de la nación y usa la factoría:

```cpp
bool spawnBoat(entt::registry& registry, entt::entity owner, entt::entity destination, unsigned long troops)
{
    if (!nation::alive(registry, owner) || !nation::alive(registry, destination) || troops < 1) return false;

    const WaterPathfinder::Route route = water::boatRoute(registry, owner, destination);
    if (!route.exists || route.path.empty()) return false;

    if (!embark(registry, owner, troops)) return false;   // resta de registry.get<Troops>(owner)

    combat::breakAllianceOnAttack(registry, owner, destination);
    boat_factory::createBoat(registry, owner, toWaypoints(route), Target::enemy(destination), troops);
    return true;
}
```

**4. Sistema por frame** (`boat_system::update`). Recorre los barcos con una vista (`Boat` es `const` porque aquí solo se lee):

```cpp
void update(entt::registry& registry, float deltaTime)
{
    std::vector<entt::entity> lost;
    std::vector<entt::entity> arrived;

    for (auto [entity, boat, position, route] : registry.view<const Boat, Position, Waypoints>().each()) {
        const bool ownerAlive = nation::alive(registry, boat.owner);
        const bool targetAlive = !boat.assault_target.isEnemy()
            || nation::alive(registry, boat.assault_target.getEntity());

        if (!ownerAlive || !targetAlive) {
            lost.push_back(entity);
            continue;
        }

        move(position, route, deltaTime);
        if (route.arrived()) arrived.push_back(entity);
    }

    registry.destroy(lost.begin(), lost.end());
    // ... (paso 5)
}
```

El patrón importante: **dentro del bucle solo se apuntan las entidades** en `lost` y `arrived`. Se destruyen después, porque destruir mientras se recorre una vista la invalida.

**5. Una entidad que cambia de forma.** Cuando un barco llega, sus tropas siguen luchando como desembarco. No se le cambian los componentes al barco: se crea otra entidad con `NavalAssault` y el barco se destruye.

```cpp
    for (entt::entity entity : arrived) {
        const Boat boat = registry.get<Boat>(entity);   // copia, no referencia
        const Vector2 landing = registry.get<Waypoints>(entity).destination();
        naval_assault_system::start(registry, boat, landing);   // crea la entidad NavalAssault
        registry.destroy(entity);
    }
```

`Boat` se copia por valor porque `start` crea una entidad nueva y, como dice la sección 7, una referencia a un componente puede quedar inválida.

**6. Orden** (`Match::update` en `src/match/Match.cpp`):

```cpp
    death_system::update(reg);                       // primero se quitan las naciones muertas
    boat_system::update(reg, deltaTime);             // los barcos se mueven y desembarcan
    naval_assault_system::update(reg, deltaTime);    // los desembarcos conquistan celdas
    victory_system::update(reg);
    troop_growth_system::update(reg, deltaTime);     // en cada tick llama a boat_system::decay
```

Un sistema puede llamar a funciones de otro. `troop_growth_system` llama a `boat_system::decay` una vez por tick para que el desgaste de los barcos vaya al mismo ritmo que el crecimiento de tropas.

**7. Limpieza y evento al morir una nación** (`ecs/systems/game/DeathSystem.cpp`):

```cpp
        boat_system::forgetNation(registry, dead);   // borra sus barcos y desembarcos, y los que iban contra ella
        enqueueEvent(registry, NationEliminated{dead, registry.get<NationInfo>(dead).name});
        registry.destroy(dead);
```

Y la suscripción, en el constructor de `MainGameState`:

```cpp
    entt::dispatcher& events = game.events();
    events.sink<NationEliminated>().connect<&DebugOverlay::onNationEliminated>(debug_overlay);
```

El evento se entrega al final de `Match::update`, con `events().update()`. Para entonces la nación ya está destruida, así que el receptor solo debe usar los datos que lleva el evento (`name`), no la entidad.

## 7. Errores comunes

- **Las entidades mueren.** Antes de usar una entidad guardada (por ejemplo, el objetivo de un `Target`), comprueba `nation::alive(reg, e)`. `death_system` las destruye, y `boat_system::forgetNation` limpia los barcos y desembarcos que dependían de ellas.
- **No guardes referencias a componentes** (`Troops&`…) si en medio se crean o destruyen entidades, porque los almacenes de EnTT pueden reubicarse.
- **No cambies el dueño de una celda tocando `Map` directamente.** Usa siempre `ownership::transferCell`, o los contadores y cachés dejarán de cuadrar.
- **Toda la aleatoriedad de la partida debe salir de `Random`.** Si no, `--seed` deja de reproducir la partida.
- **Hay dos registries:** `Match::registry()` para la partida y el registry de UI de cada estado. No mezcles entidades de uno y otro.
- **El orden de los sistemas importa.** Por ejemplo, `death_system` va antes que barcos y victoria.
- **Para depurar contadores** usa `make VERIFY=1` (requiere `make clean`). En cada frame comprueba que `Territory` cuadra con el mapa.

Para más contexto, la sección «Arquitectura» del `README.md` resume lo mismo de forma más breve.
