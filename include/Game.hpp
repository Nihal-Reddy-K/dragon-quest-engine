#pragma once

#include "Enemy.hpp"
#include "Player.hpp"
#include "Renderer.hpp"
#include "World.hpp"

class Game {
public:
  Game();

  void Initialize();
  void Run();
  void Update();
  void Render();
  void Shutdown();

private:
  void HandleMovement();
  void HandleCombat();

  World world;
  Player player;
  Enemy enemy;
  Renderer renderer;
};
