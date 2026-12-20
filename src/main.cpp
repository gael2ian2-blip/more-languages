#include <Geode/Geode.hpp>
#include <Geode/modify/CCLabelBMFont.hpp>
#include <unordered_map>
#include <vector>
#include <string>

using namespace geode::prelude;

class LanguageManager {
public:
    static LanguageManager& get() {
        static LanguageManager instance;
        return instance;
    }

    void updateLanguageAndSprites() {
        auto langName = Mod::get()->getSettingValue<std::string>("language");
        bool useTP = Mod::get()->getSettingValue<bool>("use-texture-pack");

        m_currentLang = langName;
        m_translations.clear();
        m_prefixTranslations.clear();

        // Limpiar ruta de texturas anterior si existia
        if (!m_activeSpritePath.empty()) {
            CCFileUtils::get()->removeSearchPath(m_activeSpritePath.c_str());
            m_activeSpritePath.clear();
        }

        // Si es English, dejamos el juego 100% original
        if (langName == "English") {
            log::info("Idioma establecido en English (Original)");
            CCTextureCache::get()->reloadAllTextures();
            return;
        }

        // Cargar diccionario de textos (.json)
        auto jsonPath = Mod::get()->getResourcesDir() / "langs" / fmt::format("{}.json", langName);
        auto res = file::readJson(jsonPath);
        if (res) {
            auto json = res.unwrap();
            for (auto& [key, val] : json) {
                if (key == "_meta") continue;
                if (val.isString()) {
                    std::string translated = val.asString().unwrapOr(key);
                    m_translations[key] = translated;
                    if (!key.empty() && key.back() == ':') {
                        m_prefixTranslations.push_back({key, translated});
                    }
                }
            }
            log::info("Idioma '{}' cargado con {} textos.", langName, m_translations.size());
        } else {
            log::error("No se pudo cargar el archivo de idioma {}: {}", langName, res.unwrapErr());
        }

        // Cargar carpeta de texturas (TP) si la opcion esta activada
        if (useTP) {
            auto spriteDir = Mod::get()->getResourcesDir() / "sprites" / langName;
            if (std::filesystem::exists(spriteDir.string())) {
                m_activeSpritePath = spriteDir.string();
                CCFileUtils::get()->addSearchPath(m_activeSpritePath.c_str(), true);
                log::info("TP activado para idioma: {}", langName);
            }
        }

        CCTextureCache::get()->reloadAllTextures();
    }

    const char* translate(const char* original) {
        if (!original || m_currentLang == "English" || m_translations.empty()) {
            return original;
        }

        std::string origStr(original);

        // 1. Coincidencia exacta
        auto it = m_translations.find(origStr);
        if (it != m_translations.end()) {
            return it->second.c_str();
        }

        // 2. Coincidencia dinamica para textos con tiempo o numeros (ej. "New Daily level in: 7h 25min")
        for (const auto& [prefix, transPrefix] : m_prefixTranslations) {
            if (origStr.starts_with(prefix)) {
                m_tempDynamic = transPrefix + origStr.substr(prefix.size());
                return m_tempDynamic.c_str();
            }
        }

        return original;
    }

private:
    std::string m_currentLang = "English";
    std::string m_activeSpritePath;
    std::string m_tempDynamic;
    std::unordered_map<std::string, std::string> m_translations;
    std::vector<std::pair<std::string, std::string>> m_prefixTranslations;
};

$on_mod(Loaded) {
    LanguageManager::get().updateLanguageAndSprites();

    listenForSettingChanges<std::string>("language", [](std::string) {
        LanguageManager::get().updateLanguageAndSprites();
    });

    listenForSettingChanges<bool>("use-texture-pack", [](bool) {
        LanguageManager::get().updateLanguageAndSprites();
    });
}

class $modify(LangLabelBMFont, CCLabelBMFont) {
    static CCLabelBMFont* create(const char* str, const char* fntFile, float width, CCTextAlignment alignment, CCPoint imageOffset) {
        const char* translated = LanguageManager::get().translate(str);
        return CCLabelBMFont::create(translated, fntFile, width, alignment, imageOffset);
    }

    void setString(const char* newString, bool needUpdateLabel) {
        const char* translated = LanguageManager::get().translate(newString);
        CCLabelBMFont::setString(translated, needUpdateLabel);
    }
};
