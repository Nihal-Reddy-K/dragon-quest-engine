#include "Player.hpp"

Player::Player(int startX, int startY) : Entity(startX, startY) {}

void Player::Move(int dx, int dy, const World &world) {
  int newX = x + dx;
  int newY = y + dy;

  if (world.IsWalkable(newX, newY)) {
    x = newX;
    y = newY;
  }
}