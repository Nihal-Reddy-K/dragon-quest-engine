#include "Character.hpp"
#include "Enemy.hpp"
#include "Inventory.hpp"
#include "Player.hpp"
#include "World.hpp"
#include "data/ProjectLoader.hpp"
#include "gameplay/EventSystem.hpp"
#include "gameplay/QuestSystem.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;

namespace {

void TestWorldAndPlayerMovement() {
  World world;
  Player player(2, 2);

  assert(player.GetX() == 2 && player.GetY() == 2);
  assert(world.IsWalkable(2, 2));
  assert(!world.IsWalkable(0, 0));
  assert(!world.IsWalkable(6, 3)); // Interior wall
  assert(!world.IsWalkable(-1, 2));
  assert(!world.IsWalkable(World::MAP_WIDTH, 2));

  // Valid move
  player.Move(1, 0, world);
  assert(player.GetX() == 3 && player.GetY() == 2);

  // Blocked by top boundary wall (row 0)
  player.Move(0, -1, world); // (3, 1)
  assert(player.GetY() == 1);
  player.Move(0, -1, world); // Blocked at (3, 0)
  assert(player.GetX() == 3 && player.GetY() == 1);

  // Defeated player cannot move
  player.TakeDamage(1000);
  assert(!player.IsAlive());
  player.Move(1, 0, world);
  assert(player.GetX() == 3 && player.GetY() == 1);
}

void TestCharacterDamageAndHealing() {
  Character hero(0, 0, {50, 50, 12, 4}, "TestHero");
  assert(hero.GetName() == "TestHero");
  assert(hero.IsAlive());

  // 10 attack vs 4 defense = 6 damage
  int dmg = hero.TakeDamage(10);
  assert(dmg == 6);
  assert(hero.GetStats().health == 44);

  // Minimum damage is 1 even if defense >= attack
  int minDmg = hero.TakeDamage(2);
  assert(minDmg == 1);
  assert(hero.GetStats().health == 43);

  // Healing does not exceed maxHealth
  hero.Heal(100);
  assert(hero.GetStats().health == 50);

  // Lethal damage
  hero.TakeDamage(500);
  assert(!hero.IsAlive());
  assert(hero.GetStats().health == 0);

  // Dead character cannot take more damage or be healed
  assert(hero.TakeDamage(20) == 0);
  hero.Heal(20);
  assert(!hero.IsAlive());
  assert(hero.GetStats().health == 0);
}

void TestConfigurableEnemyAndCombat() {
  EnemyDefinition goblinDef{"goblin", "Goblin", {30, 30, 12, 3}, 75};
  Enemy goblin(3, 2, goblinDef);
  Player player(2, 2);

  assert(goblin.GetId() == "goblin");
  assert(goblin.GetName() == "Goblin");
  assert(goblin.GetExperienceReward() == 75);
  assert(goblin.IsAlive());

  int dmg1 = goblin.TakeDamage(player.GetStats().attack);
  assert(dmg1 == 12);
  assert(goblin.GetStats().health == 18);
  assert(goblin.IsAlive());

  int counter1 = player.TakeDamage(goblin.GetStats().attack);
  assert(counter1 == 4);
  assert(player.GetStats().health == 96);

  goblin.TakeDamage(player.GetStats().attack);
  goblin.TakeDamage(player.GetStats().attack);
  assert(!goblin.IsAlive());
  assert(goblin.TakeDamage(15) == 0);

  player.GainExperience(goblin.GetExperienceReward());
  assert(player.GetExperience() == 75);
  assert(player.GetLevel() == 1);
}

void TestExperienceAndMultiLevelUp() {
  Player player(2, 2);
  assert(player.GetLevel() == 1);
  assert(player.GetExperience() == 0);
  assert(player.GetExperienceToNextLevel() == 100);

  player.GainExperience(350);
  assert(player.GetLevel() == 3);
  assert(player.GetExperience() == 50);
  assert(player.GetExperienceToNextLevel() == 300);
  assert(player.GetStats().maxHealth == 140);
  assert(player.GetStats().health == 140);
  assert(player.GetStats().attack == 25);
  assert(player.GetStats().defense == 12);

  player.GainExperience(-50);
  assert(player.GetLevel() == 3);
  assert(player.GetExperience() == 50);
}

void TestInventoryOperations() {
  Player player(2, 2);
  Inventory &inv = player.GetInventory();

  assert(inv.GetItemCount() == 0);
  assert(!inv.HasItem("herb"));

  inv.AddItem("");
  assert(inv.GetItemCount() == 0);

  inv.AddItem("herb");
  inv.AddItem("copper_sword");
  assert(inv.GetItemCount() == 2);
  assert(inv.HasItem("herb"));
  assert(inv.HasItem("copper_sword"));
  assert(!inv.HasItem("elixir"));

  const auto &items = inv.GetItems();
  assert(items.size() == 2);
  assert(items[0] == "herb");
  assert(items[1] == "copper_sword");

  // Stackable quantities
  inv.AddItem("herb", 3);
  assert(inv.GetQuantity("herb") == 4);
  assert(inv.GetItemCount() == 5);
  assert(inv.RemoveItem("herb", 2));
  assert(inv.GetQuantity("herb") == 2);
  assert(!inv.RemoveItem("herb", 99));

  assert(inv.RemoveItem("herb", 2));
  assert(!inv.HasItem("herb"));
  assert(inv.GetItemCount() == 1);
}

void TestDemoProjectLoadingAndValidation() {
  const fs::path demoDir = fs::path("projects") / "TheForgottenRealm";
  if (!fs::exists(demoDir / "project.json")) {
    std::cout << "Skipping demo load check (projects/TheForgottenRealm not in CWD)\n";
    return;
  }

  ValidationResult res;
  ProjectDefinition demo = ProjectLoader::LoadProject(demoDir.string(), res);
  assert(res.ok);
  assert(res.errors.empty());
  assert(demo.name == "The Forgotten Realm");
  assert(demo.maps.size() == 3);
  assert(demo.maps.count("village") == 1);
  assert(demo.maps.count("forest") == 1);
  assert(demo.maps.count("dungeon") == 1);
  assert(demo.enemies.count("slime") == 1);
  assert(demo.enemies.count("skeleton") == 1);
  assert(demo.quests.count("save_the_realm") == 1);

  // Verify data-driven World walkability (shallow_water walkable vs water blocked)
  World world;
  world.LoadFromMap(demo.maps.at("village"), demo.tiles);
  assert(world.GetWidth() == 20 && world.GetHeight() == 15);
  assert(world.IsWalkable(17, 3));  // shallow_water
  assert(!world.IsWalkable(18, 3)); // deep water
  assert(world.IsWalkable(17, 7));  // bridge
}

void TestProjectSaveLoadRoundTripAndInvalidData() {
  const fs::path tempDir = fs::temp_directory_path() / "dq_engine_test_proj";
  fs::remove_all(tempDir);

  std::string err;
  ProjectDefinition created =
      ProjectLoader::CreateTemplateProject("TestRealm", tempDir.string(), err);
  assert(err.empty());
  assert(created.maps.count("starter_map") == 1);

  // Edit map tile + add an entity + save + reload
  auto &m = created.maps.at("starter_map");
  m.tiles[5][5] = "water";
  MapEntityPlacement chest;
  chest.id = "chest_test";
  chest.type = "chest";
  chest.name = "Test Chest";
  chest.x = 6;
  chest.y = 5;
  chest.itemId = "healing_potion";
  m.entities.push_back(chest);

  assert(ProjectLoader::SaveProject(created, tempDir.string(), err));

  ValidationResult res;
  ProjectDefinition reloaded = ProjectLoader::LoadProject(tempDir.string(), res);
  assert(res.ok);
  assert(reloaded.name == "TestRealm");
  assert(reloaded.maps.at("starter_map").tiles[5][5] == "water");
  assert(reloaded.maps.at("starter_map").entities.size() ==
         created.maps.at("starter_map").entities.size());

  // Corrupt tile ID should fail validation clearly
  reloaded.maps.at("starter_map").tiles[1][1] = "nonexistent_tile";
  ValidationResult badRes = ProjectLoader::ValidateProject(reloaded);
  assert(!badRes.ok);
  assert(!badRes.errors.empty());

  // Missing project.json should fail loading cleanly
  ValidationResult missingRes;
  ProjectLoader::LoadProject((tempDir / "does_not_exist").string(), missingRes);
  assert(!missingRes.ok);

  fs::remove_all(tempDir);
}

void TestQuestAndEventSystems() {
  ProjectDefinition proj;
  QuestDefinition q;
  q.id = "q_hunt";
  q.name = "Slime Hunt";
  q.objectives.push_back({"kill", "slime", "Kill 2 Slimes", 2});
  q.objectives.push_back({"collect", "dungeon_key", "Find Key", 1});
  q.rewardXp = 250;
  q.rewardItemId = "elder_crest";
  q.rewardItemQty = 1;
  proj.quests[q.id] = q;
  proj.questOrder.push_back(q.id);

  Player player(2, 2);
  QuestSystem quests;
  EventSystem events;

  EventDefinition startEv;
  startEv.id = "ev_start";
  startEv.once = true;
  startEv.actions.push_back({"start_quest", "q_hunt", 1, 0, 0, true});
  startEv.actions.push_back({"set_switch", "quest_started", 1, 0, 0, true});

  EventOutcome out1 = events.ExecuteEvent(startEv, proj, player, quests);
  assert(out1.executed);
  assert(quests.IsActive("q_hunt"));
  assert(events.GetSwitch("quest_started"));

  // Once event should not re-trigger
  EventOutcome outRepeat = events.ExecuteEvent(startEv, proj, player, quests);
  assert(!outRepeat.executed);

  assert(!quests.AreObjectivesMet(q, player.GetInventory()));
  quests.NotifyKill("slime", proj.quests);
  assert(!quests.AreObjectivesMet(q, player.GetInventory()));
  quests.NotifyKill("slime", proj.quests);
  player.GetInventory().AddItem("dungeon_key", 1);
  quests.NotifyCollect(player.GetInventory(), proj.quests);
  assert(quests.AreObjectivesMet(q, player.GetInventory()));

  std::vector<std::string> msgs;
  assert(quests.CompleteQuest(q, player, msgs));
  assert(quests.IsCompleted("q_hunt"));
  assert(player.GetLevel() == 2); // 250 XP -> level 2 (100 used, 150 left)
  assert(player.GetExperience() == 150);
  assert(player.GetInventory().HasItem("elder_crest"));
}

} // namespace

int main() {
  TestWorldAndPlayerMovement();
  TestCharacterDamageAndHealing();
  TestConfigurableEnemyAndCombat();
  TestExperienceAndMultiLevelUp();
  TestInventoryOperations();
  TestDemoProjectLoadingAndValidation();
  TestProjectSaveLoadRoundTripAndInvalidData();
  TestQuestAndEventSystems();

  std::cout << "All DragonQuestRPG engine tests passed!\n";
  return 0;
}
