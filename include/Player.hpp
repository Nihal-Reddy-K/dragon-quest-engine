#pragma once

#include "Entity.hpp"
#include "World.hpp"

class Player : public Entity {
public:
  Player(int startX, int startY);

  void Move(int dx, int dy, const World &world);
};