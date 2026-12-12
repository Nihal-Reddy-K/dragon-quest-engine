#include "rendering/AssetManager.hpp"
#include <algorithm>
#include <filesystem>

namespace fs = std::filesystem;

AssetManager::~AssetManager() { UnloadAll(); }

void AssetManager::SetProjectRoot(const std::string &rootPath) {
  if (projectRoot != rootPath) {
    UnloadAll();
    projectRoot = rootPath;
  }
}

std::string AssetManager::ResolvePath(const std::string &relativePath) const {
  if (relativePath.empty()) {
    return "";
  }
  const fs::path raw(relativePath);
  if (raw.is_absolute() && fs::exists(raw)) {
    return raw.string();
  }
  if (!projectRoot.empty()) {
    const fs::path inProject = fs::path(projectRoot) / raw;
    if (fs::exists(inProject)) {
      return inProject.string();
    }
  }
  if (fs::exists(raw)) {
    return raw.string();
  }
  return "";
}

const Texture2D *AssetManager::GetTexture(const std::string &relativePath) {
  if (relativePath.empty()) {
    return nullptr;
  }
  auto it = textures.find(relativePath);
  if (it != textures.end()) {
    return it->second.id != 0 ? &it->second : nullptr;
  }

  const std::string fullPath = ResolvePath(relativePath);
  if (fullPath.empty()) {
    textures[relativePath] = Texture2D{};
    return nullptr;
  }

  Texture2D tex = LoadTexture(fullPath.c_str());
  if (tex.id != 0) {
    SetTextureFilter(tex, TEXTURE_FILTER_POINT);
  }
  textures[relativePath] = tex;
  return tex.id != 0 ? &textures[relativePath] : nullptr;
}

void AssetManager::PlaySfx(const std::string &relativePath) {
  if (relativePath.empty() || !IsAudioDeviceReady()) {
    return;
  }

  auto it = sounds.find(relativePath);
  if (it == sounds.end()) {
    const std::string fullPath = ResolvePath(relativePath);
    if (fullPath.empty()) {
      sounds[relativePath] = Sound{};
      return;
    }
    sounds[relativePath] = LoadSound(fullPath.c_str());
    it = sounds.find(relativePath);
  }

  if (it != sounds.end() && it->second.frameCount > 0) {
    PlaySound(it->second);
  }
}

void AssetManager::PlayMusic(const std::string &relativePath) {
  if (!IsAudioDeviceReady() || relativePath == activeMusicPath) {
    return;
  }
  StopMusic();
  if (relativePath.empty()) {
    return;
  }

  const std::string fullPath = ResolvePath(relativePath);
  if (fullPath.empty()) {
    return;
  }
  activeMusic = LoadMusicStream(fullPath.c_str());
  if (activeMusic.frameCount > 0) {
    activeMusic.looping = true;
    SetMusicVolume(activeMusic, 0.35f);
    PlayMusicStream(activeMusic);
    hasActiveMusic = true;
    activeMusicPath = relativePath;
  }
}

void AssetManager::UpdateMusic() {
  if (hasActiveMusic && IsAudioDeviceReady()) {
    UpdateMusicStream(activeMusic);
  }
}

void AssetManager::StopMusic() {
  if (hasActiveMusic && IsAudioDeviceReady()) {
    StopMusicStream(activeMusic);
    UnloadMusicStream(activeMusic);
  }
  hasActiveMusic = false;
  activeMusicPath.clear();
}

std::vector<std::string> AssetManager::ListAssetsByExtension(
    const std::vector<std::string> &extensions) const {
  std::vector<std::string> found;
  auto scanRoot = [&](const fs::path &dir) {
    if (!fs::exists(dir) || !fs::is_directory(dir)) {
      return;
    }
    for (const auto &entry : fs::recursive_directory_iterator(dir)) {
      if (!entry.is_regular_file()) {
        continue;
      }
      std::string ext = entry.path().extension().string();
      std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
      if (std::find(extensions.begin(), extensions.end(), ext) !=
          extensions.end()) {
        std::string rel = entry.path().generic_string();
        if (std::find(found.begin(), found.end(), rel) == found.end()) {
          found.push_back(rel);
        }
      }
    }
  };
  scanRoot("assets");
  if (!projectRoot.empty()) {
    scanRoot(fs::path(projectRoot) / "assets");
  }
  std::sort(found.begin(), found.end());
  return found;
}

void AssetManager::UnloadAll() {
  StopMusic();
  for (auto &kv : textures) {
    if (kv.second.id != 0) {
      UnloadTexture(kv.second);
    }
  }
  textures.clear();

  if (IsAudioDeviceReady()) {
    for (auto &kv : sounds) {
      if (kv.second.frameCount > 0) {
        UnloadSound(kv.second);
      }
    }
  }
  sounds.clear();
}
