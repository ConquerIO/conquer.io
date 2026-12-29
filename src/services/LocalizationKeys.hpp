#pragma once

namespace LocKey {

namespace Common {
inline constexpr const char* Back = "common.back";
inline constexpr const char* Cancel = "common.cancel";
}

namespace Keys {
inline constexpr const char* MouseWheel = "key.mouse_wheel";
}

namespace Menu {
inline constexpr const char* NamePlaceholder = "menu.name_placeholder";
inline constexpr const char* ColorHint = "menu.color_hint";
inline constexpr const char* Create = "menu.create";
inline constexpr const char* Settings = "menu.settings";
inline constexpr const char* Exit = "menu.exit";
inline constexpr const char* Credits = "menu.credits";
}

namespace Customize {
inline constexpr const char* Title = "customize.title";
inline constexpr const char* Map = "customize.map";
inline constexpr const char* MapProcedural = "customize.map_procedural";
inline constexpr const char* MapFile = "customize.map_file";
inline constexpr const char* NoMaps = "customize.no_maps";
inline constexpr const char* AvailableFiles = "customize.available_files";
inline constexpr const char* Difficulty = "customize.difficulty";
inline constexpr const char* DifficultyVeryEasy = "customize.difficulty.very_easy";
inline constexpr const char* DifficultyEasy = "customize.difficulty.easy";
inline constexpr const char* DifficultyMedium = "customize.difficulty.medium";
inline constexpr const char* DifficultyHard = "customize.difficulty.hard";
inline constexpr const char* DifficultyExtreme = "customize.difficulty.extreme";
inline constexpr const char* Troops = "customize.troops";
inline constexpr const char* PlayerTroops = "customize.player_troops";
inline constexpr const char* BotTroops = "customize.bot_troops";
inline constexpr const char* BotCount = "customize.bot_count";
inline constexpr const char* Play = "customize.play";
}

namespace Settings {
inline constexpr const char* Title = "settings.title";
inline constexpr const char* Screen = "settings.screen";
inline constexpr const char* Applying = "settings.applying";
inline constexpr const char* DisplayWindowed = "settings.display.windowed";
inline constexpr const char* DisplayWindowedFullscreen = "settings.display.windowed_fullscreen";
inline constexpr const char* DisplayFullscreen = "settings.display.fullscreen";
inline constexpr const char* Audio = "settings.audio";
inline constexpr const char* SoundVolume = "settings.sound_volume";
inline constexpr const char* Language = "settings.language";
}

namespace Pause {
inline constexpr const char* Title = "pause.title";
inline constexpr const char* Subtitle = "pause.subtitle";
inline constexpr const char* Controls = "pause.controls";
inline constexpr const char* ControlPause = "pause.control.pause";
inline constexpr const char* ControlQuit = "pause.control.quit";
inline constexpr const char* ControlZoom = "pause.control.zoom";
inline constexpr const char* ControlCancelAttack = "pause.control.cancel_attack";
inline constexpr const char* ControlDebug = "pause.control.debug";
inline constexpr const char* ControlMute = "pause.control.mute";
inline constexpr const char* Resume = "pause.resume";
inline constexpr const char* Exit = "pause.exit";
}

namespace Quit {
inline constexpr const char* Title = "quit.title";
inline constexpr const char* Subtitle = "quit.subtitle";
inline constexpr const char* Confirm = "quit.confirm";
}

namespace Alliance {
inline constexpr const char* Request = "alliance.request";
inline constexpr const char* Accept = "alliance.accept";
inline constexpr const char* Reject = "alliance.reject";
inline constexpr const char* StateAllied = "alliance.state.allied";
inline constexpr const char* StatePending = "alliance.state.pending";
inline constexpr const char* StateCooldown = "alliance.state.cooldown";
inline constexpr const char* PendingCount = "alliance.pending_count";
inline constexpr const char* ToastSent = "alliance.toast.sent";
inline constexpr const char* ToastAccepted = "alliance.toast.accepted";
inline constexpr const char* ToastRejected = "alliance.toast.rejected";
inline constexpr const char* EventAccepted = "alliance.event.accepted";
inline constexpr const char* EventRejected = "alliance.event.rejected";
inline constexpr const char* EventBroken = "alliance.event.broken";
}

namespace Context {
inline constexpr const char* Attack = "context.attack";
inline constexpr const char* Boat = "context.boat";
inline constexpr const char* Objective = "context.objective";
inline constexpr const char* Donate = "context.donate";
inline constexpr const char* Alliance = "context.alliance";
inline constexpr const char* Land = "context.land";
}

namespace Recommendation {
inline constexpr const char* SelectPrompt = "recommendation.select_prompt";
inline constexpr const char* CancelHint = "recommendation.cancel_hint";
inline constexpr const char* Sent = "recommendation.sent";
inline constexpr const char* Accepted = "recommendation.accepted";
inline constexpr const char* Rejected = "recommendation.rejected";
inline constexpr const char* Invalid = "recommendation.invalid";
}

namespace Hud {
inline constexpr const char* Leaderboard = "hud.leaderboard";
inline constexpr const char* Points = "hud.points";
inline constexpr const char* Stats = "hud.stats";
inline constexpr const char* Humans = "hud.humans";
inline constexpr const char* Bots = "hud.bots";
inline constexpr const char* Territory = "hud.territory";
inline constexpr const char* Interest = "hud.interest";
inline constexpr const char* SpawnTitle = "hud.spawn.title";
inline constexpr const char* SpawnStartsIn = "hud.spawn.starts_in";
inline constexpr const char* PlayingTitle = "hud.playing.title";
inline constexpr const char* GameOver = "hud.game_over";
inline constexpr const char* Survived = "hud.survived";
inline constexpr const char* ReturnHint = "hud.return_hint";
inline constexpr const char* Winner = "hud.winner";
inline constexpr const char* KeyHints = "hud.key_hints";
inline constexpr const char* AttackCap = "hud.attack_cap";
}

namespace Debug {
inline constexpr const char* SectionGame = "debug.section.game";
inline constexpr const char* Entities = "debug.entities";
inline constexpr const char* EntitiesValue = "debug.entities.value";
inline constexpr const char* Map = "debug.map";
inline constexpr const char* Type = "debug.type";
inline constexpr const char* TypeFile = "debug.type.file";
inline constexpr const char* TypeProcedural = "debug.type.procedural";
inline constexpr const char* Cells = "debug.cells";
inline constexpr const char* CellsValue = "debug.cells.value";
inline constexpr const char* Neutrals = "debug.neutrals";
inline constexpr const char* NeutralsValue = "debug.neutrals.value";
inline constexpr const char* InitialTroops = "debug.initial_troops";
inline constexpr const char* InitialTroopsValue = "debug.initial_troops.value";
inline constexpr const char* Interest = "debug.interest";
inline constexpr const char* InterestValue = "debug.interest.value";
inline constexpr const char* Territory = "debug.territory";
inline constexpr const char* TerritoryValue = "debug.territory.value";
inline constexpr const char* BotDifficulty = "debug.bot_difficulty";
inline constexpr const char* SectionPlayer = "debug.section.player";
inline constexpr const char* Name = "debug.name";
inline constexpr const char* Color = "debug.color";
inline constexpr const char* Troops = "debug.troops";
inline constexpr const char* TroopsValue = "debug.troops.value";
inline constexpr const char* Target = "debug.target";
inline constexpr const char* CellsFrontier = "debug.cells_frontier";
inline constexpr const char* SectionAlliances = "debug.section.alliances";
inline constexpr const char* Allies = "debug.allies";
inline constexpr const char* RequestsReceived = "debug.requests_received";
inline constexpr const char* RequestsSent = "debug.requests_sent";
inline constexpr const char* TargetCooldown = "debug.target_cooldown";
inline constexpr const char* SectionBots = "debug.section.bots";
inline constexpr const char* State = "debug.state";
inline constexpr const char* NoBotsAlive = "debug.no_bots";
inline constexpr const char* BotLabel = "debug.bot_label";
inline constexpr const char* BotValue = "debug.bot_value";
inline constexpr const char* MoreBots = "debug.more_bots";
inline constexpr const char* Eliminated = "debug.eliminated";
inline constexpr const char* SectionState = "debug.section.state";
inline constexpr const char* Time = "debug.time";
inline constexpr const char* Seed = "debug.seed";
inline constexpr const char* Phase = "debug.phase";
inline constexpr const char* PhaseSpawn = "debug.phase.spawn";
inline constexpr const char* PhasePlaying = "debug.phase.playing";
inline constexpr const char* SpawnIn = "debug.spawn_in";
inline constexpr const char* NextTick = "debug.next_tick";
inline constexpr const char* Result = "debug.result";
inline constexpr const char* Winner = "debug.winner";
inline constexpr const char* None = "debug.none";
inline constexpr const char* Land = "debug.land";
inline constexpr const char* Enemy = "debug.enemy";
inline constexpr const char* EnemyNamed = "debug.enemy_named";
inline constexpr const char* SectionPerformance = "debug.section.performance";
inline constexpr const char* Window = "debug.window";
inline constexpr const char* Render = "debug.render";
inline constexpr const char* DpiHz = "debug.dpi_hz";
inline constexpr const char* SectionSystem = "debug.section.system";
inline constexpr const char* CpuProcess = "debug.cpu_process";
inline constexpr const char* CpuSystem = "debug.cpu_system";
inline constexpr const char* Cores = "debug.cores";
inline constexpr const char* RamProcess = "debug.ram_process";
inline constexpr const char* RamProcessValue = "debug.ram_process.value";
inline constexpr const char* RamSystem = "debug.ram_system";
inline constexpr const char* RamSystemValue = "debug.ram_system.value";
inline constexpr const char* Threads = "debug.threads";
inline constexpr const char* PageFaults = "debug.page_faults";
inline constexpr const char* Metrics = "debug.metrics";
inline constexpr const char* MetricsUnavailable = "debug.metrics.unavailable";
inline constexpr const char* SectionMapDebug = "debug.section.map_debug";
inline constexpr const char* MemoryCells = "debug.memory_cells";
inline constexpr const char* FrontierTotal = "debug.frontier_total";
inline constexpr const char* FrontierTotalValue = "debug.frontier_total.value";
inline constexpr const char* LiveEntities = "debug.live_entities";
inline constexpr const char* SectionEnvironment = "debug.section.environment";
inline constexpr const char* Compiler = "debug.compiler";
inline constexpr const char* Architecture = "debug.architecture";
inline constexpr const char* ArchOther = "debug.arch_other";
inline constexpr const char* Unknown = "debug.unknown";
}

} // namespace LocKey
