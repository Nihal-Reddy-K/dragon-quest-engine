#pragma once

#include "Entity.hpp"
#include "Stats.hpp"
#include <string>

class Character : public Entity {
public:
  Character(int x, int y, Stats startingStats,
            std::string characterName = "Character");

  const std::string &GetName() const;
  const Stats &GetStats() const;

  int TakeDamage(int damage);
  void Heal(int amount);
  bool IsAlive() const;

protected:
  std::string name;
  Stats stats;
  void BoostStats(int health, int attack, int defense);
};
