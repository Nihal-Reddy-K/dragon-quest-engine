#include "Character.hpp"
#include <algorithm>
#include <utility>

Character::Character(int x, int y, Stats startingStats,
                     std::string characterName)
    : Entity(x, y), name(std::move(characterName)), stats(startingStats) {}

const std::string &Character::GetName() const { return name; }

const Stats &Character::GetStats() const { return stats; }

void Character::SetStats(const Stats &newStats) { stats = newStats; }

int Character::TakeDamage(int damage) {
  if (!IsAlive()) {
    return 0;
  }

  int actualDamage = std::max(1, damage - stats.defense);
  stats.health = std::max(0, stats.health - actualDamage);

  return actualDamage;
}

void Character::Heal(int amount) {
  if (!IsAlive() || amount <= 0) {
    return;
  }

  stats.health = std::min(stats.maxHealth, stats.health + amount);
}

bool Character::IsAlive() const { return stats.health > 0; }

void Character::BoostStats(int health, int attack, int defense) {
  stats.maxHealth += health;
  stats.health += health;
  stats.attack += attack;
  stats.defense += defense;
}
