#include "rendering/AssetManager.hpp"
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

void AssetManager::UnloadAll() {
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
