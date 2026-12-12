#pragma once

#include "Character.hpp"
#include "Inventory.hpp"
#include "World.hpp"
#include <string>

struct CharacterDefinition;

class Player : public Character {
public:
  Player(int startX, int startY);

  void Configure(const CharacterDefinition &definition);
  void SetPosition(int newX, int newY);
  void Move(int dx, int dy, const World &world);

  void GainExperience(int amount);
  void SetLevelAndExperience(int newLevel, int newExperience);
  int GetLevel() const;
  int GetExperience() const;
  int GetExperienceToNextLevel() const;

  void EquipWeapon(const std::string &itemId);
  void EquipArmor(const std::string &itemId);
  void EquipAccessory(const std::string &itemId);
  const std::string &GetWeaponId() const;
  const std::string &GetArmorId() const;
  const std::string &GetAccessoryId() const;

  Inventory &GetInventory();
  const Inventory &GetInventory() const;

private:
  int level = 1;
  int experience = 0;
  std::string weaponId;
  std::string armorId;
  std::string accessoryId;
  Inventory inventory;
};
