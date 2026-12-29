#include "ui/UiSprites.hpp"
#include "services/ResourceManager.hpp"
#include "services/Logger.hpp"
#include <filesystem>
#include <raylib.h>
#include <string>

namespace
{
    std::string assetPath(const char* relativePath){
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

        return "/usr/share/conquer.io/" + std::string(relativePath);
    }

    void loadSprite(const char* key, const char* relativePath){
        if (ResourceManager::getTexture(key) != nullptr) {
            return;
        }
        const std::string path = assetPath(relativePath);
        Texture2D texture = LoadTexture(path.c_str());
        if (texture.id == 0) {
            Logger::warn(("UiSprites: no se pudo cargar " + path).c_str());
            return;
        }
        Logger::info(("UiSprites: cargada " + path).c_str());
        SetTextureFilter(texture, TEXTURE_FILTER_POINT);
        ResourceManager::loadTexture(key, texture);
    }
}

void UiSprites::load(){
    loadSprite(Sword,"assets/images/espada_velocidad.png");
    loadSprite(Handshake,"assets/images/apreton_manos.png");
    loadSprite(HandshakeSmall, "assets/images/manos_apreton.png");
    loadSprite(Money,"assets/images/bolsa_dinero.png");
    loadSprite(Crown,"assets/images/corona.png");
    loadSprite(Ship,"assets/images/barco_perfil_8x8.png");
    loadSprite(ZoomIn,  "assets/images/mas.png");
    loadSprite(ZoomOut, "assets/images/menos.png");
    loadSprite(Target,  "assets/images/diana.png");
}

// Dibuja el sprite `key` ajustado a `dest`; false si no está cargado.
bool UiSprites::drawInRect(const char* key, Rectangle dest, Color tint){
    Texture2D* texture = ResourceManager::getTexture(key);
    if (texture == nullptr || texture->id == 0) {
        return false;
    }

    DrawTexturePro(
        *texture,
        Rectangle{0.0f, 0.0f,
                  static_cast<float>(texture->width),
                  static_cast<float>(texture->height)},
        dest,
        Vector2{0.0f, 0.0f},
        0.0f,
        tint);

    return true;
}
