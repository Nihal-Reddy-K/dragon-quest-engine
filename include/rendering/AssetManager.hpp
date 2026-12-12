#pragma once

#include "raylib.h"
#include <string>
#include <unordered_map>
#include <vector>

class AssetManager {
public:
  ~AssetManager();

  void SetProjectRoot(const std::string &rootPath);
  const Texture2D *GetTexture(const std::string &relativePath);
  void PlaySfx(const std::string &relativePath);

  void PlayMusic(const std::string &relativePath);
  void UpdateMusic();
  void StopMusic();

  std::vector<std::string> ListAssetsByExtension(
      const std::vector<std::string> &extensions) const;

  void UnloadAll();

private:
  std::string ResolvePath(const std::string &relativePath) const;

  std::string projectRoot;
  std::unordered_map<std::string, Texture2D> textures;
  std::unordered_map<std::string, Sound> sounds;

  Music activeMusic{};
  bool hasActiveMusic = false;
  std::string activeMusicPath;
};
