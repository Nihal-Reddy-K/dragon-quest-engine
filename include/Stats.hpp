#pragma once

struct Stats {
  int maxHealth = 100;
  int health = 100;
  int attack = 15;
  int defense = 8;
  int maxMana = 30;
  int mana = 30;
  int magicAttack = 10;
  int magicDefense = 6;
  int speed = 10;
  int critChance = 10;      // Percentage 0..100
  int critMultiplier = 150; // Percentage (150 = 1.5x)
  int accuracy = 95;        // Percentage 0..100
  int evasion = 5;          // Percentage 0..100
};
