
#pragma once

#include "Entity.hpp"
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
  World world;
  Player player;
  Entity npc;
  Renderer renderer;
};
