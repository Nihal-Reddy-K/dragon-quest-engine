#include "Entity.hpp"

Entity::Entity(int startX, int startY) : x(startX), y(startY) {}

int Entity::GetX() const { return x; }

int Entity::GetY() const { return y; }