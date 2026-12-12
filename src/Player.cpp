#include "Player.hpp"
#include "data/Definitions.hpp"

Player::Player(int startX, int startY)
    : Character(startX, startY, {100, 100, 15, 8}, "Hero") {}

void Player::Configure(const CharacterDefinition &definition) {
  name = definition.name.empty() ? "Hero" : definition.name;
  stats = definition.stats;
  level = 1;
  experience = 0;
  weaponId.clear();
  armorId.clear();
  accessoryId.clear();
}

void Player::SetLevelAndExperience(int newLevel, int newExperience) {
  level = newLevel > 0 ? newLevel : 1;
  experience = newExperience >= 0 ? newExperience : 0;
}

void Player::SetPosition(int newX, int newY) {
  x = newX;
  y = newY;
}

void Player::Move(int dx, int dy, const World &world) {
  if (!IsAlive()) {
    return;
  }

  int newX = x + dx;
  int newY = y + dy;

  if (world.IsWalkable(newX, newY)) {
    x = newX;
    y = newY;
  }
}

void Player::GainExperience(int amount) {
  if (amount <= 0) {
    return;
  }

  experience += amount;

  while (experience >= GetExperienceToNextLevel()) {
    experience -= GetExperienceToNextLevel();
    level++;

    BoostStats(20, 5, 2);
    stats.maxMana += 5;
    stats.magicAttack += 2;
    stats.speed += 1;
    stats.health = stats.maxHealth;
    stats.mana = stats.maxMana;
  }
}

int Player::GetLevel() const { return level; }

int Player::GetExperience() const { return experience; }

int Player::GetExperienceToNextLevel() const { return level * 100; }

void Player::EquipWeapon(const std::string &itemId) { weaponId = itemId; }

void Player::EquipArmor(const std::string &itemId) { armorId = itemId; }

void Player::EquipAccessory(const std::string &itemId) { accessoryId = itemId; }

const std::string &Player::GetWeaponId() const { return weaponId; }

const std::string &Player::GetArmorId() const { return armorId; }

const std::string &Player::GetAccessoryId() const { return accessoryId; }

Inventory &Player::GetInventory() { return inventory; }

const Inventory &Player::GetInventory() const { return inventory; }
