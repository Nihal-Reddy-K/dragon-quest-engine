#include "Enemy.hpp"

namespace {
EnemyDefinition DefaultTestEnemy() {
  return {"slime", "Slime", {40, 40, 10, 2}, 100};
}
} // namespace

Enemy::Enemy(int startX, int startY)
    : Enemy(startX, startY, DefaultTestEnemy()) {}

Enemy::Enemy(int startX, int startY, const EnemyDefinition &definition)
    : Character(startX, startY, definition.stats, definition.name),
      id(definition.id),
      experienceReward(definition.experienceReward) {}

const std::string &Enemy::GetId() const { return id; }

int Enemy::GetExperienceReward() const { return experienceReward; }
