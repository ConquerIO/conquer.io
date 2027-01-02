#include "states/MenuState.hpp"
#include "states/MainGameState.hpp"
#include "app/StateMachine.hpp"
#include <raylib.h>
#include <memory>
#include <algorithm>
#include "services/ResourceManager.hpp"
#include "services/AudioManager.hpp"
#include "services/AppSettings.hpp"
#include "services/Localization.hpp"
#include <filesystem>
#include <vector>
#include <cmath>
#include "ecs/components/ui/Tags.hpp"
#include "ecs/components/ui/Widget.hpp"
#include "ecs/systems/ui/UiCommands.hpp"
#include "ecs/systems/ui/UiInputSystem.hpp"
#include "ecs/systems/ui/UiLayoutSystem.hpp"
#include "ecs/systems/ui/UiRenderSystem.hpp"
#include "ui/UiFonts.hpp"

// para cargar siempre el mismo logo y fuentes
static const char* const LOGO_IMAGE_KEY = "menu.logo";
static const char* const MENU_BACKGROUND_KEY = "menu.background";

static constexpr float MENU_BACKGROUND_DIM = 0.45f;

// colores disponibles para el territorio
static const Color TERRITORY_COLORS[] = {
    RED, BLUE, GREEN, YELLOW, PURPLE, ORANGE
};

//tiempos de espera del cambio de pantalla
#ifndef __EMSCRIPTEN__
constexpr float DISPLAY_MODE_BASE_DELAY = 0.45f;
#endif
constexpr float DISPLAY_MODE_BASE_WAIT_MAX = 1.5f;
constexpr float DISPLAY_MODE_SETTLE_DELAY = 0.30f;
constexpr float DISPLAY_MODE_RETRY_INTERVAL = 0.25f;
constexpr float DISPLAY_MODE_HOLD_DELAY = 0.90f;
constexpr float DISPLAY_MODE_MAX_LOCK = 3.0f;

static bool displayModeIsApplied(DisplayMode mode) {
#ifdef __EMSCRIPTEN__
    (void)mode;
    return true;
#else
    const bool fullscreen = IsWindowFullscreen();
    const bool maximized = IsWindowMaximized();
    const bool borderless = IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
    const bool undecorated = IsWindowState(FLAG_WINDOW_UNDECORATED);

    switch (mode) {
        case DisplayMode::Fullscreen:
            return fullscreen;
        case DisplayMode::Maximized:
            return maximized && !fullscreen;
        case DisplayMode::Windowed:
            return !fullscreen && !maximized && !borderless && !undecorated;
    }

    return true;
#endif
}

// funcion auxiliar que añade robustez si se ejecuta el juego en otro directorio
std::string MenuState::assetPath(const std::string& relativePath) const{
    if (std::filesystem::exists(relativePath)) {
        return relativePath;
    }

    const std::filesystem::path appDir = GetApplicationDirectory();
    if (!appDir.empty()) {
        const std::filesystem::path appPath = appDir / relativePath;
        if (std::filesystem::exists(appPath)) {
            return appPath.string();
        }
    }

    std::string installedPath = "/usr/share/conquer.io/" + relativePath;

    if (std::filesystem::exists(installedPath)) {
        return installedPath;
    }

    return installedPath;
}

void MenuState::scanAvailableMaps(){
    available_maps.clear();

    const std::string mapsDir = assetPath("maps");
    //utilizamos las funciones de la libreria de raylib para ver los mapas creados
    if (!DirectoryExists(mapsDir.c_str())) {
        return;
    }

    FilePathList files = LoadDirectoryFiles(mapsDir.c_str());

    for (unsigned int i=0; i<files.count; i++){
        if (IsFileExtension(files.paths[i], ".png")){
            available_maps.push_back(files.paths[i]);
        }
    }

    UnloadDirectoryFiles(files);
    std::sort(available_maps.begin(), available_maps.end());
}

// cargar la imagen del logo, y cargar la textura en el ResourceManager
bool MenuState::loadLogo(){
    if (ResourceManager::getTexture(LOGO_IMAGE_KEY) != nullptr) return true;

    if (ResourceManager::getInstance() == nullptr) { //no se ha inicializado el resource manager
        return false;
    }

    const std::string path = assetPath("assets/images/logotipo-conquer.png"); //ruta del logotipo
    if (!FileExists(path.c_str())) { //si no existe el logo
        return false;
    }

    //cargamos la textura para poder pintarla a partir de la imagen y la guardamos en el resourcemanager
    Image image = LoadImage(path.c_str());
    if (image.data == nullptr) {
        return false;
    }
    Texture2D texture = LoadTextureFromImage(image);
    UnloadImage(image);
    if (texture.id == 0) {
        return false;
    }

    SetTextureFilter(texture, TEXTURE_FILTER_POINT);
    ResourceManager::loadTexture(LOGO_IMAGE_KEY, texture);
    return true;
}

// funcion auxiliar para cargar las fuentes del menu y guardarla en el resource manager si no existe
bool MenuState::loadFontResource(const char* key, const char* relativePath){
    if (ResourceManager::getFont(key) != nullptr) return true;

    const std::string path = assetPath(relativePath);
    if (!FileExists(path.c_str())) return false;

    std::vector<int> codepoints;
    for (int c = 32; c <= 126; ++c) codepoints.push_back(c);
    for (int c : Loc::codepoints()) codepoints.push_back(c);
    for (int c : {0x2191, 0x2193}) codepoints.push_back(c);
    std::sort(codepoints.begin(), codepoints.end());
    codepoints.erase(std::unique(codepoints.begin(), codepoints.end()), codepoints.end());

    Font font = LoadFontEx(path.c_str(), 64, codepoints.data(), static_cast<int>(codepoints.size()));

    if (font.texture.id == 0) return false;

    SetTextureFilter(font.texture, TEXTURE_FILTER_POINT);
    ResourceManager::loadFont(key, font);
    return true;
}
bool MenuState::loadMenuFonts(){
    const bool regular = loadFontResource(UiFonts::Regular, "assets/fonts/Silkscreen/Silkscreen-Regular.ttf");
    const bool bold = loadFontResource(UiFonts::Bold, "assets/fonts/Silkscreen/Silkscreen-Bold.ttf");
    const bool regular_p = loadFontResource(UiFonts::PixelifyRegular, "assets/fonts/Pixelify_Sans/static/PixelifySans-SemiBold.ttf");
    const bool regular_press2p = loadFontResource(UiFonts::PressStartRegular, "assets/fonts/Press_Start_2P/PressStart2P-Regular.ttf");
    return regular && bold && regular_p && regular_press2p;
}

bool MenuState::loadMenuBackground(){
    if (ResourceManager::getTexture(MENU_BACKGROUND_KEY) != nullptr) {
        return true;
    }

    if (ResourceManager::getInstance() == nullptr) {
        return false;
    }

    const std::string path = assetPath("assets/images/menu_background.png");
    if (!FileExists(path.c_str())) {
        return false;
    }

    Image image = LoadImage(path.c_str());
    if (image.data == nullptr) {
        return false;
    }

    Texture2D texture = LoadTextureFromImage(image);
    UnloadImage(image);

    if (texture.id == 0) {
        return false;
    }

    SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
    ResourceManager::loadTexture(MENU_BACKGROUND_KEY, texture);
    return true;
}

// Constructor
MenuState::MenuState(): selected_color(0){
    initial_player_name = "player_" + std::to_string(GetRandomValue(100, 999));
}

// Inicialización
void MenuState::init()
{
    // (cargar fuentes, texturas, audio, etc.)
    loadLogo();
    loadMenuFonts();
    loadMenuBackground();
    scanAvailableMaps();

    // Nombres de los mapas sin la ruta
    std::vector<std::string> mapNames;
    for (const std::string& path : available_maps) {
        const std::size_t slash = path.find_last_of("/\\");
        mapNames.push_back(slash == std::string::npos ? path : path.substr(slash + 1));
    }

    ui.clear();
    handles = menu_ui::create(ui, ui_theme, initial_player_name, mapNames,
        menu_ui::Limits{MIN_PLAYER_TROOPS, MAX_PLAYER_TROOPS, MIN_BOT_TROOPS, MAX_BOT_TROOPS, MIN_BOTS, MAX_BOTS});
    ui.get<UiSlider>(handles.soundSlider).value = AppSettings::sfxVolume;
    ui::showScreen(ui, menu_ui::Main, true);
}

// Posiciones de los widgets para el tamaño de ventana actual.
void MenuState::layoutUi()
{
    ui_layout.update(GetScreenWidth(), GetScreenHeight());
    ui_layout_system::update(ui, ui_layout, GetScreenWidth(), GetScreenHeight());
}

// Refleja en los widgets el estado actual (configuración elegida, ajustes, foco...).
void MenuState::syncUi()
{
    // Menú principal
    const bool nameFocused = ui.all_of<Focused>(handles.nameField);
    ui.get<ColorSwatch>(handles.colorSwatch).color = TERRITORY_COLORS[selected_color];
    ui::setHidden(ui, handles.colorHint, nameFocused);
    ui::setEnabled(ui, handles.createButton, !ui.get<UiTextField>(handles.nameField).text.empty());

    // Personalización
    ui.get<UiCheckbox>(handles.mapProcedural).checked = config.map_type == MapType::PROCEDURAL;
    ui.get<UiCheckbox>(handles.mapFromFile).checked = config.map_type == MapType::MAP_FILE;
    for (int i = 0; i < static_cast<int>(handles.mapFiles.size()); ++i) {
        ui.get<UiCheckbox>(handles.mapFiles[i]).checked =
            config.map_type == MapType::MAP_FILE && selected_map_index == i;
    }
    for (int i = 0; i < menu_ui::DIFFICULTY_COUNT; ++i) {
        ui.get<UiCheckbox>(handles.difficulties[i]).checked = static_cast<int>(config.difficulty) == i;
    }

    // Ajustes
#ifndef __EMSCRIPTEN__
    const DisplayMode shownMode = display_mode_locked ? pending_display_mode : AppSettings::displayMode;
    for (int i = 0; i < menu_ui::DISPLAY_MODE_COUNT; ++i) {
        ui.get<UiCheckbox>(handles.displayModes[i]).checked = static_cast<int>(shownMode) == i;
        ui::setEnabled(ui, handles.displayModes[i], !display_mode_locked);
    }
    ui::setHidden(ui, handles.applyingLabel, !display_mode_locked);
#endif

    UiSlider& sound = ui.get<UiSlider>(handles.soundSlider);
    if (!sound.dragging) {
        sound.value = AppSettings::sfxVolume;
        AudioManager::setSfxVolume(AppSettings::sfxVolume);
    }
    ui::setText(ui, handles.soundValue, TextFormat("%d%%", static_cast<int>(std::lround(sound.value * 100.0f))));

    // El desplegable de idioma refleja el idioma activo en Loc.
    const std::vector<Loc::Language>& languages = Loc::languages();
    UiDropdown& languageDropdown = ui.get<UiDropdown>(handles.languageDropdown);
    for (int i = 0; i < static_cast<int>(languages.size()); ++i) {
        if (languages[i].code == Loc::language()) {
            languageDropdown.selected = i;
            break;
        }
    }
}

//--- handelinputs de menu, personalizacion y settings ---

void MenuState::handleMainMenuInput(){
    const Vector2 mouse = GetMousePosition();

    // El clic decide si la caja de texto mantiene el foco
    ui_input_system::updateFocus(ui, menu_ui::Main, mouse);
    ui_input_system::updateTextInput(ui, GetFrameTime()); //nombre del jugador
    syncUi();

    const auto result = ui_input_system::processScreen(ui, menu_ui::Main, mouse);
    for (int action : result.actions) {
        if (action == menu_ui::CreateGame) {
            ui::showScreen(ui, menu_ui::Customization, true);
        }
        if (action == menu_ui::OpenSettings) {
            ui::showScreen(ui, menu_ui::Settings, true);
        }
#ifndef __EMSCRIPTEN__
        if (action == menu_ui::ExitGame) {
            state_machine->remove_state(true);
            return;
        }
#endif
    }

    if (!ui.all_of<Focused>(handles.nameField)) { //logica del selector de color
        if (IsKeyPressed(KEY_UP)) {
            selected_color = (selected_color - 1 + NUM_COLORS) % NUM_COLORS;
            AudioManager::play(Sfx::UiChange);
        }
        if (IsKeyPressed(KEY_DOWN)) {
            selected_color = (selected_color + 1) % NUM_COLORS;
            AudioManager::play(Sfx::UiChange);
        }
    }
}

// Rellena los contadores vacíos y los ajusta a sus límites.
void MenuState::normalizeSteppers(){
    for (entt::entity stepper : {handles.playerTroops, handles.botTroops, handles.botCount}) {
        ui::normalizeStepper(ui.get<UiStepper>(stepper));
    }
}

void MenuState::startGame(){
    normalizeSteppers();
    config.initial_troops = ui::stepperValue(ui.get<UiStepper>(handles.playerTroops));
    config.bot_troops = ui::stepperValue(ui.get<UiStepper>(handles.botTroops));
    config.numero_bots = ui::stepperValue(ui.get<UiStepper>(handles.botCount));

    const std::string& name = ui.get<UiTextField>(handles.nameField).text;
    state_machine->add_state(std::make_unique<MainGameState>(name, TERRITORY_COLORS[selected_color], config), true);
}

void MenuState::handleCustomizationInput(){
    //volver al menu de inicio
    if (IsKeyPressed(KEY_ESCAPE)){
        ui::showScreen(ui, menu_ui::Customization, false);
        return;
    }

    const Vector2 mouse = GetMousePosition();

    // seleccion del nº de tropas de jugador, bots y nº de bots
    ui_input_system::updateSteppers(ui, menu_ui::Customization, mouse);
    const bool fieldClicked = ui_input_system::updateFocus(ui, menu_ui::Customization, mouse);
    ui_input_system::updateTextInput(ui, GetFrameTime());
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !fieldClicked) {
        normalizeSteppers();
    }

    const auto result = ui_input_system::processScreen(ui, menu_ui::Customization, mouse);
    for (int action : result.actions) {
        // seleccion de mapa
        if (action == menu_ui::MapProcedural) {
            config.map_type = MapType::PROCEDURAL;
            config.map_filename = "";
        }
        else if (action == menu_ui::MapFromFile && !available_maps.empty()) {
            config.map_type = MapType::MAP_FILE;
            if (selected_map_index < 0) selected_map_index = 0;
            config.map_filename = available_maps[selected_map_index];
        }
        else if (action >= menu_ui::MapFileFirst && action < menu_ui::MapFileFirst + menu_ui::MAX_MAP_FILES) {
            selected_map_index = action - menu_ui::MapFileFirst;
            config.map_type = MapType::MAP_FILE;
            config.map_filename = available_maps[selected_map_index];
        }
        // seleccion de dificultad
        else if (action >= menu_ui::DifficultyFirst && action < menu_ui::DifficultyFirst + menu_ui::DIFFICULTY_COUNT) {
            config.difficulty = static_cast<BotDifficulty>(action - menu_ui::DifficultyFirst);
        }
        else if (action == menu_ui::CustomizationBack) {
            ui::showScreen(ui, menu_ui::Customization, false);
            return;
        }
        else if (action == menu_ui::Play) {
            startGame();
            return;
        }
    }
}

void MenuState::handleSettingsInput(){
    UiDropdown& languageDropdown = ui.get<UiDropdown>(handles.languageDropdown);
    if (IsKeyPressed(KEY_ESCAPE)) {
        if (languageDropdown.open) {
            // Primero se cierra el desplegable; el siguiente ESC cierra los ajustes.
            languageDropdown.open = false;
            languageDropdown.highlighted = -1;
        } else {
            ui::showScreen(ui, menu_ui::Settings, false);
        }
        return;
    }

    const Vector2 mouse = GetMousePosition();

    const auto result = ui_input_system::processScreen(ui, menu_ui::Settings, mouse);
    for (int action : result.actions) {
        //idioma
        if (action >= menu_ui::LanguageFirst
            && action < menu_ui::LanguageFirst + static_cast<int>(Loc::languages().size())) {
            const std::vector<Loc::Language>& languages = Loc::languages();
            const int index = action - menu_ui::LanguageFirst;
            if (Loc::setLanguage(languages[index].code)) {
                AppSettings::language = languages[index].code;
            }
            syncUi();
            break;
        }
#ifndef __EMSCRIPTEN__
        //pantalla
        if (action >= menu_ui::DisplayModeFirst && action < menu_ui::DisplayModeFirst + menu_ui::DISPLAY_MODE_COUNT) {
            pending_display_mode = static_cast<DisplayMode>(action - menu_ui::DisplayModeFirst);

            //primero se vuelve a una ventana base; el modo se aplica
            //en update() cuando esa base ya ha tenido tiempo de asentarse
            display_mode_locked = true;
            display_mode_target_applied = false;
            display_mode_lock_timer = DISPLAY_MODE_BASE_DELAY;
            display_mode_lock_elapsed = 0.0f;

            AppSettings::resetToWindowed();
            syncUi();
            break;
        }
#endif
        //boton volver
        if (action == menu_ui::SettingsBack) {
            ui::showScreen(ui, menu_ui::Settings, false);
            return;
        }
    }

    //sonido
    if (ui_input_system::updateSliders(ui, menu_ui::Settings, mouse)) {
        AppSettings::sfxVolume = ui.get<UiSlider>(handles.soundSlider).value;
        AudioManager::setSfxVolume(AppSettings::sfxVolume);
    }
}

// Entrada
void MenuState::handleInput()
{
    layoutUi();
    syncUi();
    // Solo responde la pantalla de arriba
    int activeScreen = menu_ui::Main;
    if (ui::isScreenVisible(ui, menu_ui::Customization)) activeScreen = menu_ui::Customization;
    else if (ui::isScreenVisible(ui, menu_ui::Settings)) activeScreen = menu_ui::Settings;
    ui_input_system::updateHover(ui, GetMousePosition(), activeScreen);

    if (ui::isScreenVisible(ui, menu_ui::Customization)){
        handleCustomizationInput();
    } else if (ui::isScreenVisible(ui, menu_ui::Settings)){
        handleSettingsInput();
    } else{
        handleMainMenuInput();
    }
}

// Actualización
void MenuState::update(float deltaTime){
    if (!display_mode_locked) {
        return;
    }

    display_mode_lock_elapsed += deltaTime;
    display_mode_lock_timer = std::max(0.0f, display_mode_lock_timer - deltaTime);

    if (!display_mode_target_applied) {
        if (display_mode_lock_timer > 0.0f) {
            return;
        }

        const bool baseReady =!IsWindowFullscreen() && !IsWindowMaximized();

        if (baseReady || display_mode_lock_elapsed >= DISPLAY_MODE_BASE_WAIT_MAX) {
            AppSettings::applyTargetDisplayMode(pending_display_mode);
            display_mode_target_applied = true;
            display_mode_lock_timer = DISPLAY_MODE_SETTLE_DELAY;
            display_mode_lock_elapsed = 0.0f;
        }

        return;
    }

    if (display_mode_lock_timer > 0.0f) {
        return;
    }

    if (display_mode_lock_elapsed < DISPLAY_MODE_HOLD_DELAY) {
        AppSettings::applyTargetDisplayMode(pending_display_mode);
        display_mode_lock_timer = DISPLAY_MODE_RETRY_INTERVAL;
        return;
    }

    if (displayModeIsApplied(pending_display_mode)
        || display_mode_lock_elapsed >= DISPLAY_MODE_MAX_LOCK)
    {
        display_mode_locked = false;
        display_mode_target_applied = false;
        return;
    }

    //si el gestor de ventanas ha revertido el cambio, se vuelve a pedir
    AppSettings::applyTargetDisplayMode(pending_display_mode);
    display_mode_lock_timer = DISPLAY_MODE_RETRY_INTERVAL;
}

// --- renderizado de menu, personalizacion y settings ---
void MenuState::renderMenuBackground(){
    Texture2D* background = ResourceManager::getTexture(MENU_BACKGROUND_KEY);
    if (background == nullptr) {
        return;
    }

    const float screenWidth = static_cast<float>(GetScreenWidth());
    const float screenHeight = static_cast<float>(GetScreenHeight());
    const float textureWidth = static_cast<float>(background->width);
    const float textureHeight = static_cast<float>(background->height);

    Rectangle source{0.0f, 0.0f, textureWidth, textureHeight};

    const float screenAspect = screenWidth / screenHeight;
    const float textureAspect = textureWidth / textureHeight;

    if (screenAspect > textureAspect) {
        // La pantalla es más ancha: recortar arriba y abajo.
        source.height = textureWidth / screenAspect;
        source.y = (textureHeight - source.height) * 0.5f;
    } else {
        // La pantalla es más alta: recortar izquierda y derecha.
        source.width = textureHeight * screenAspect;
        source.x = (textureWidth - source.width) * 0.5f;
    }

    Rectangle dest{0.0f, 0.0f, screenWidth, screenHeight};
    DrawTexturePro(*background, source, dest, Vector2{0.0f, 0.0f}, 0.0f, WHITE);

    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, MENU_BACKGROUND_DIM));
}

void MenuState::renderLogo(){
    Texture2D* logo = ResourceManager::getTexture(LOGO_IMAGE_KEY);
    if (logo == nullptr) return;

    const Rectangle area = ui_layout.rect(612.0f, 160.0f, 696.0f, 220.0f); //logo *2
    const int logoScale = std::max(1, static_cast<int>(std::lround(ui_layout.scale * 2.0f)));

    const float logoWidth = logo->width * logoScale;
    const float logoHeight = logo->height * logoScale;

    Rectangle source{0.0f, 0.0f, static_cast<float>(logo->width), static_cast<float>(logo->height)}; //la textura del logo

    const float nudgeLeft = 72.0f * ui_layout.scale; //para tirar el logo un poco a la izq
    Rectangle dest{ //donde y a que tamaño se dibuja
        std::round(area.x + (area.width  - logoWidth)  * 0.5f - nudgeLeft),
        std::round(area.y + (area.height - logoHeight) * 0.5f), logoWidth, logoHeight};

    DrawTexturePro(*logo, source, dest, Vector2{0.0f, 0.0f}, 0.0f, WHITE);
}

// Renderizado
void MenuState::render()
{
    layoutUi();
    syncUi();

    BeginDrawing();
    ClearBackground(ui_theme.background);

    renderMenuBackground();
    renderLogo();
    ui_render_system::drawScreen(ui, menu_ui::Main, ui_theme, ui_layout.scale);

    // Las pantallas superpuestas solo se dibujan si están activas
    ui_render_system::drawScreen(ui, menu_ui::Customization, ui_theme, ui_layout.scale);
    ui_render_system::drawScreen(ui, menu_ui::Settings, ui_theme, ui_layout.scale);

    EndDrawing();
}
