#pragma once

#include "Enemy.hpp"
#include "Player.hpp"
#include "World.hpp"


class Renderer {
public:
  void Render(const World &world, const Player &player,
              const Enemy &enemy) const;
};