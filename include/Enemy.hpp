#pragma once

#include "Character.hpp"
#include <string>

// Data-driven enemy template (designed to be populated from JSON/data files).
struct EnemyDefinition {
  std::string id;
  std::string name;
  Stats stats;
  int experienceReward;
};

class Enemy : public Character {
public:
  Enemy(int startX, int startY);
  Enemy(int startX, int startY, const EnemyDefinition &definition);

  const std::string &GetId() const;
  int GetExperienceReward() const;

private:
  std::string id;
  int experienceReward;
};
