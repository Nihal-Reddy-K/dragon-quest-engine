
#pragma once

#include "Entity.hpp"
#include "Player.hpp"
#include "World.hpp"


class Renderer {
public:
  void Render(const World &world, const Player &player,
              const Entity &npc) const;
};
