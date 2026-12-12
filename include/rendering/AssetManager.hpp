#pragma once

#include "raylib.h"
#include <string>
#include <unordered_map>

class AssetManager {
public:
  ~AssetManager();

  void SetProjectRoot(const std::string &rootPath);
  const Texture2D *GetTexture(const std::string &relativePath);
  void PlaySfx(const std::string &relativePath);
  void UnloadAll();

private:
  std::string ResolvePath(const std::string &relativePath) const;

  std::string projectRoot;
  std::unordered_map<std::string, Texture2D> textures;
  std::unordered_map<std::string, Sound> sounds;
};
