#include "Character.hpp"
#include "Enemy.hpp"
#include "Inventory.hpp"
#include "Player.hpp"
#include "World.hpp"
#include "combat/BattleSystem.hpp"
#include "combat/EnemyAI.hpp"
#include "data/ProjectLoader.hpp"
#include "editor/EditorHistory.hpp"
#include "editor/ViewportTransform.hpp"
#include "gameplay/EventSystem.hpp"
#include "gameplay/QuestSystem.hpp"
#include "runtime/SaveManager.hpp"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;

namespace {

void TestWorldAndPlayerMovement() {
  World world;
  Player player(2, 2);

  assert(player.GetX() == 2 && player.GetY() == 2);
  assert(world.IsWalkable(2, 2));
  assert(!world.IsWalkable(0, 0));
  assert(!world.IsWalkable(6, 3));
  assert(!world.IsWalkable(-1, 2));
  assert(!world.IsWalkable(World::MAP_WIDTH, 2));

  player.Move(1, 0, world);
  assert(player.GetX() == 3 && player.GetY() == 2);

  player.Move(0, -1, world);
  assert(player.GetY() == 1);
  player.Move(0, -1, world);
  assert(player.GetX() == 3 && player.GetY() == 1);

  player.TakeDamage(1000);
  assert(!player.IsAlive());
  player.Move(1, 0, world);
  assert(player.GetX() == 3 && player.GetY() == 1);
}

void TestCharacterDamageAndHealing() {
  Character hero(0, 0, {50, 50, 12, 4}, "TestHero");
  assert(hero.GetName() == "TestHero");
  assert(hero.IsAlive());

  int dmg = hero.TakeDamage(10);
  assert(dmg == 6);
  assert(hero.GetStats().health == 44);

  int minDmg = hero.TakeDamage(2);
  assert(minDmg == 1);
  assert(hero.GetStats().health == 43);

  hero.Heal(100);
  assert(hero.GetStats().health == 50);

  hero.TakeDamage(500);
  assert(!hero.IsAlive());
  assert(hero.GetStats().health == 0);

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

void TestViewportTransformAndCoordinates() {
  ViewportTransform vt;
  vt.viewportX = 288.0f;
  vt.viewportY = 76.0f;
  vt.viewportW = 720.0f;
  vt.viewportH = 540.0f;
  vt.panX = 24.0f;
  vt.panY = 24.0f;
  vt.zoom = 1.0f;
  vt.tileSize = 32;

  // Clicking outside viewport (e.g. left panel or menu bar) must fail
  assert(!vt.ScreenToTile(100.0f, 100.0f, 20, 15).valid);
  assert(!vt.ScreenToTile(350.0f, 30.0f, 20, 15).valid);

  // Top-left tile (0,0) center
  WorldPoint tlScreen = vt.WorldToScreen(16.0f, 16.0f);
  TileCoord tl = vt.ScreenToTile(tlScreen.x, tlScreen.y, 20, 15);
  assert(tl.valid && tl.x == 0 && tl.y == 0);

  // Center tile (10,7) & bottom-right (19,14)
  WorldPoint centerScreen = vt.WorldToScreen(10.0f * 32.0f + 10.0f,
                                             7.0f * 32.0f + 20.0f);
  TileCoord center = vt.ScreenToTile(centerScreen.x, centerScreen.y, 20, 15);
  assert(center.valid && center.x == 10 && center.y == 7);

  WorldPoint brScreen = vt.WorldToScreen(19.0f * 32.0f + 30.0f,
                                         14.0f * 32.0f + 30.0f);
  TileCoord br = vt.ScreenToTile(brScreen.x, brScreen.y, 20, 15);
  assert(br.valid && br.x == 19 && br.y == 14);

  // Negative world coords must floor to -1 (not truncate to 0)
  TileCoord neg = vt.WorldToTile(-4.0f, -0.5f);
  assert(neg.valid && neg.x == -1 && neg.y == -1);

  // Zoom-to-cursor keeps world point pinned under mouse
  const WorldPoint beforeZoom = vt.ScreenToWorld(500.0f, 280.0f);
  vt.ZoomAtScreenPoint(500.0f, 280.0f, 2.25f);
  const WorldPoint afterZoom = vt.ScreenToWorld(500.0f, 280.0f);
  assert(std::fabs(beforeZoom.x - afterZoom.x) < 0.01f);
  assert(std::fabs(beforeZoom.y - afterZoom.y) < 0.01f);

  // After pan + zoom, WorldToScreen -> ScreenToTile round-trips accurately
  vt.panX -= 115.0f;
  vt.panY += 42.0f;
  WorldPoint p = vt.WorldToScreen(12.0f * 32.0f + 5.0f, 9.0f * 32.0f + 5.0f);
  TileCoord picked = vt.ScreenToTile(p.x, p.y, 20, 15);
  assert(picked.valid && picked.x == 12 && picked.y == 9);
}

void TestEditorHistoryAndMultiLayerWorld() {
  ProjectDefinition proj;
  proj.name = "LayerTest";
  proj.startMapId = "m1";
  for (const auto &t : ProjectLoader::CreateDefaultTiles()) {
    proj.tileOrder.push_back(t.id);
    proj.tiles[t.id] = t;
  }
  MapDefinition m;
  m.id = "m1";
  m.width = 10;
  m.height = 10;
  m.tileSize = 32;
  m.tiles.assign(10, std::vector<std::string>(10, "grass"));
  m.layers = {{"Ground", true, false, false, m.tiles},
              {"Objects", true, false, false,
               std::vector<std::vector<std::string>>(
                   10, std::vector<std::string>(10, ""))}};
  proj.mapOrder.push_back("m1");
  proj.maps["m1"] = m;

  EditorHistory hist;
  hist.ExecuteAndPush(
      std::make_unique<TileBatchCommand>(
          "m1",
          std::vector<TileChange>{{1, 4, 4, "", "tree"},
                                  {0, 5, 5, "grass", "water"}},
          "Paint Tree & Water"),
      proj);

  assert(proj.maps["m1"].layers[1].tiles[4][4] == "tree");
  assert(proj.maps["m1"].layers[0].tiles[5][5] == "water");

  // World walkability blocks (4,4) because Objects layer has non-walkable "tree"
  World world;
  world.LoadFromMap(proj.maps["m1"], proj.tiles);
  assert(!world.IsWalkable(4, 4));
  assert(!world.IsWalkable(5, 5));
  assert(world.IsWalkable(3, 3));

  assert(hist.Undo(proj) == "Paint Tree & Water");
  assert(proj.maps["m1"].layers[1].tiles[4][4].empty());
  assert(proj.maps["m1"].layers[0].tiles[5][5] == "grass");

  assert(hist.Redo(proj) == "Paint Tree & Water");
  assert(proj.maps["m1"].layers[1].tiles[4][4] == "tree");
}

void TestBattleSystemSkillsStatusAndBossAI() {
  ValidationResult res;
  const fs::path demoDir = fs::path("projects") / "TheForgottenRealm";
  ProjectDefinition proj = ProjectLoader::LoadProject(demoDir.string(), res);
  assert(res.ok);

  Player player(2, 2);
  player.Configure(proj.hero);
  player.EquipWeapon("moonlit_blade");
  player.GetInventory().AddItem("healing_potion", 2);

  // Test speed turn order & AoE skill + status application
  std::vector<EnemyTemplate> pack{proj.enemies.at("slime"),
                                    proj.enemies.at("skeleton")};
  BattleSystem battle;
  battle.StartEncounter(player, pack, proj, 42u);
  assert(battle.GetOutcome() == BattleOutcome::Ongoing);
  assert(battle.IsPlayerTurn()); // Hero speed 12 > skeleton 10 > slime 9

  const int slimeStartHp = battle.GetEnemyCombatants()[0].stats.health;
  BattleTurnResult skillRes = battle.PlayerUseSkill("ember_spark", 0, proj);
  assert(!skillRes.messages.empty());
  assert(battle.GetEnemyCombatants()[0].stats.health < slimeStartHp);

  // Advance enemy turns
  while (!battle.IsPlayerTurn() &&
         battle.GetOutcome() == BattleOutcome::Ongoing) {
    battle.ExecuteNextEnemyTurn(proj);
  }
  assert(battle.GetOutcome() == BattleOutcome::Ongoing);

  // Test Boss Phase 2 transition
  BattleSystem bossBattle;
  bossBattle.StartEncounter(player, {proj.enemies.at("malakor")}, proj, 77u);
  while (bossBattle.GetOutcome() == BattleOutcome::Ongoing &&
         !bossBattle.GetEnemyCombatants()[0].phase2Triggered) {
    if (bossBattle.IsPlayerTurn()) {
      bossBattle.PlayerUseSkill("power_slash", 0, proj);
    } else {
      bossBattle.ExecuteNextEnemyTurn(proj);
    }
  }
  assert(bossBattle.GetEnemyCombatants()[0].phase2Triggered ||
         bossBattle.GetOutcome() == BattleOutcome::Victory);
}

void TestEnemyAIPersonalitiesAndElementalAffinities() {
  ValidationResult res;
  const fs::path demoDir = fs::path("projects") / "TheForgottenRealm";
  ProjectDefinition proj = ProjectLoader::LoadProject(demoDir.string(), res);
  assert(res.ok);

  Player player(2, 2);
  player.Configure(proj.hero);

  // 1. Support AI should heal injured ally when affordable
  BattleCombatant supportSelf;
  supportSelf.id = "sup";
  supportSelf.name = "Ember Sprite";
  supportSelf.aiProfile = "support";
  supportSelf.stats = {40, 40, 10, 2, 20, 20};
  supportSelf.skillIds = {"slime_mend", "slime_acid"};

  BattleCombatant injuredAlly;
  injuredAlly.id = "ally";
  injuredAlly.name = "Forest Slime";
  injuredAlly.stats = {40, 12, 10, 2, 10, 10}; // 30% HP

  BattleCombatant heroTarget;
  heroTarget.id = "player";
  heroTarget.stats = player.GetStats();

  EnemyAIDecision healDec = EnemyAI::DecideAction(
      supportSelf, 0, {supportSelf, injuredAlly}, heroTarget, proj.skills, 1,
      50);
  assert(healDec.type == EnemyActionType::HealAlly);
  assert(healDec.skillId == "slime_mend");
  assert(healDec.targetAllyIndex == 1);

  // 2. Unaffordable skill (0 MP) must not be chosen
  supportSelf.stats.mana = 0;
  EnemyAIDecision noManaDec = EnemyAI::DecideAction(
      supportSelf, 0, {supportSelf, injuredAlly}, heroTarget, proj.skills, 1,
      10);
  assert(noManaDec.type == EnemyActionType::Attack);

  // 3. Defensive AI guards when low on HP and has no heal skill
  BattleCombatant defUnit;
  defUnit.id = "def";
  defUnit.name = "Crypt Wraith";
  defUnit.aiProfile = "defensive";
  defUnit.stats = {100, 30, 14, 6, 0, 0}; // 30% HP
  EnemyAIDecision defDec = EnemyAI::DecideAction(
      defUnit, 0, {defUnit}, heroTarget, proj.skills, 1, 20);
  assert(defDec.type == EnemyActionType::Defend);

  // 4. Elemental weakness (Frost Lance ice -> Malakor 150% WEAK!)
  BattleSystem elemBattle;
  elemBattle.StartEncounter(player, {proj.enemies.at("malakor")}, proj, 11u);
  BattleTurnResult iceRes =
      elemBattle.PlayerUseSkill("frost_lance", 0, proj);
  assert(!iceRes.lastMissed);
  assert(iceRes.effectivenessTag == "WEAK!");

  // 5. Multi-enemy turn order & non-stuck battle resolution
  BattleSystem multiBattle;
  multiBattle.StartEncounter(
      player, {proj.enemies.at("slime"), proj.enemies.at("moss_mender")}, proj,
      99u);
  int steps = 0;
  while (multiBattle.GetOutcome() == BattleOutcome::Ongoing && steps < 40) {
    if (multiBattle.IsPlayerTurn()) {
      int target = 0;
      const auto &enemies = multiBattle.GetEnemyCombatants();
      for (int i = 0; i < static_cast<int>(enemies.size()); i++) {
        if (enemies[i].IsAlive()) {
          target = i;
          break;
        }
      }
      multiBattle.PlayerAttack(target);
    } else {
      BattleTurnResult er = multiBattle.ExecuteNextEnemyTurn(proj);
      assert(!er.messages.empty());
    }
    steps++;
  }
  assert(multiBattle.GetOutcome() != BattleOutcome::Ongoing);

  // 6. Mana recovery in combat (Attack +3 MP, Defend +10 MP, Mana Elixir) + Stun + AoE hits
  Player manaHero(2, 2);
  manaHero.Configure(proj.hero);
  manaHero.GetInventory().AddItem("mana_elixir", 1);
  BattleSystem manaBattle;
  manaBattle.StartEncounter(
      manaHero, {proj.enemies.at("slime"), proj.enemies.at("moss_mender")},
      proj, 55u);

  // Spend MP on Ember Spark (AoE) and confirm both enemies appear in hits
  BattleTurnResult aoeRes = manaBattle.PlayerUseSkill("ember_spark", 0, proj);
  assert(aoeRes.hits.size() == 2);
  assert(aoeRes.isMagical);
  assert(manaBattle.GetPlayerCombatant().stats.mana ==
         manaHero.GetStats().maxMana - proj.skills.at("ember_spark").manaCost);
  while (!manaBattle.IsPlayerTurn() &&
         manaBattle.GetOutcome() == BattleOutcome::Ongoing) {
    manaBattle.ExecuteNextEnemyTurn(proj);
  }

  auto firstAliveEnemy = [&]() {
    const auto &ens = manaBattle.GetEnemyCombatants();
    for (int i = 0; i < static_cast<int>(ens.size()); i++) {
      if (ens[i].IsAlive()) {
        return i;
      }
    }
    return 0;
  };

  // Normal Attack on an alive enemy recovers +3 MP on hit
  const int mpBeforeAtk = manaBattle.GetPlayerCombatant().stats.mana;
  BattleTurnResult atkRes = manaBattle.PlayerAttack(firstAliveEnemy());
  assert(!atkRes.hits.empty());
  if (!atkRes.lastMissed) {
    assert(atkRes.manaGained == 3);
    assert(manaBattle.GetPlayerCombatant().stats.mana == mpBeforeAtk + 3);
  }
  while (!manaBattle.IsPlayerTurn() &&
         manaBattle.GetOutcome() == BattleOutcome::Ongoing) {
    manaBattle.ExecuteNextEnemyTurn(proj);
  }

  // Defend recovers up to +10 MP (if encounter still active)
  if (manaBattle.GetOutcome() == BattleOutcome::Ongoing) {
    const int mpBeforeDef = manaBattle.GetPlayerCombatant().stats.mana;
    BattleTurnResult defRes = manaBattle.PlayerDefend();
    assert(defRes.actionKind == "defend");
    assert(manaBattle.GetPlayerCombatant().stats.mana >= mpBeforeDef);
    while (!manaBattle.IsPlayerTurn() &&
           manaBattle.GetOutcome() == BattleOutcome::Ongoing) {
      manaBattle.ExecuteNextEnemyTurn(proj);
    }

    if (manaBattle.GetOutcome() == BattleOutcome::Ongoing) {
      const int mpBeforeElixir = manaBattle.GetPlayerCombatant().stats.mana;
      BattleTurnResult itemRes =
          manaBattle.PlayerUseItem("mana_elixir", manaHero, proj);
      assert(itemRes.manaGained > 0 ||
             mpBeforeElixir == manaBattle.GetPlayerCombatant().stats.maxMana);
    }
  }

  // Check demo tile updates loaded cleanly
  assert(proj.tiles.count("house_roof") == 1);
  assert(!proj.maps.at("forest").layers.empty());
  assert(!proj.maps.at("dungeon").layers.empty());
}

void TestSaveManagerRoundTrip() {
  const fs::path saveFile =
      fs::temp_directory_path() / "dq_engine_test_save.json";
  fs::remove(saveFile);

  RuntimeSaveData out;
  out.projectName = "The Forgotten Realm";
  out.currentMapId = "forest";
  out.playerX = 11;
  out.playerY = 7;
  out.level = 3;
  out.experience = 45;
  out.stats = {140, 112, 25, 12, 40, 28, 14, 8, 12, 12, 150, 96, 6};
  out.weaponId = "iron_sword";
  out.armorId = "leather_armor";
  out.inventory = {{"healing_potion", 3}, {"dungeon_key", 1}};
  out.defeatedEnemies = {"forest_slime_1", "forest_slime_2"};
  out.switches = {{"asked_sanctum_lore", true}};
  out.quests["save_the_realm"] = {QuestStatus::Active, {2, 1, 0}};

  std::string err;
  assert(SaveManager::SaveGame(saveFile.string(), out, err));

  RuntimeSaveData loaded;
  assert(SaveManager::LoadGame(saveFile.string(), loaded, err));
  assert(loaded.currentMapId == "forest");
  assert(loaded.playerX == 11 && loaded.playerY == 7);
  assert(loaded.level == 3 && loaded.experience == 45);
  assert(loaded.weaponId == "iron_sword");
  assert(loaded.inventory.size() == 2);
  assert(loaded.defeatedEnemies.count("forest_slime_1") == 1);
  assert(loaded.switches["asked_sanctum_lore"]);
  assert(loaded.quests["save_the_realm"].status == QuestStatus::Active);

  fs::remove(saveFile);
}

void TestDemoProjectLoadingAndValidation() {
  const fs::path demoDir = fs::path("projects") / "TheForgottenRealm";
  assert(fs::exists(demoDir / "project.json"));

  ValidationResult res;
  ProjectDefinition demo = ProjectLoader::LoadProject(demoDir.string(), res);
  assert(res.ok);
  assert(res.errors.empty());
  assert(demo.name == "The Forgotten Realm");
  assert(demo.maps.size() == 3);
  assert(demo.skills.size() >= 6);
  assert(demo.enemies.count("slime") == 1);
  assert(demo.enemies.count("skeleton") == 1);
  assert(demo.enemies.count("malakor") == 1);
  assert(demo.quests.size() == 2);
  assert(!demo.maps.at("village").layers.empty());

  World world;
  world.LoadFromMap(demo.maps.at("village"), demo.tiles);
  assert(world.GetWidth() == 20 && world.GetHeight() == 15);
  assert(world.IsWalkable(17, 3));
  assert(!world.IsWalkable(18, 3));
  assert(world.IsWalkable(17, 7));
}

void TestProjectSaveLoadRoundTripAndInvalidData() {
  const fs::path tempDir = fs::temp_directory_path() / "dq_engine_test_proj";
  fs::remove_all(tempDir);

  std::string err;
  ProjectDefinition created =
      ProjectLoader::CreateTemplateProject("TestRealm", tempDir.string(), err);
  assert(err.empty());
  assert(created.maps.count("starter_map") == 1);

  auto &m = created.maps.at("starter_map");
  m.tiles[5][5] = "water";
  m.layers[0].tiles[5][5] = "water";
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
  assert(reloaded.maps.at("starter_map").layers[0].tiles[5][5] == "water");
  assert(reloaded.maps.at("starter_map").entities.size() ==
         created.maps.at("starter_map").entities.size());

  reloaded.maps.at("starter_map").layers[0].tiles[1][1] = "nonexistent_tile";
  ValidationResult badRes = ProjectLoader::ValidateProject(reloaded);
  assert(!badRes.ok);
  assert(!badRes.errors.empty());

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
  startEv.actions.push_back({"start_quest", "q_hunt", 1, 0, 0, true, ""});
  startEv.actions.push_back({"set_switch", "quest_started", 1, 0, 0, true, ""});

  EventOutcome out1 = events.ExecuteEvent(startEv, proj, player, quests);
  assert(out1.executed);
  assert(quests.IsActive("q_hunt"));
  assert(events.GetSwitch("quest_started"));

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
  assert(player.GetLevel() == 2);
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
  TestViewportTransformAndCoordinates();
  TestEditorHistoryAndMultiLayerWorld();
  TestDemoProjectLoadingAndValidation();
  TestBattleSystemSkillsStatusAndBossAI();
  TestEnemyAIPersonalitiesAndElementalAffinities();
  TestSaveManagerRoundTrip();
  TestProjectSaveLoadRoundTripAndInvalidData();
  TestQuestAndEventSystems();

  std::cout << "All DragonQuestRPG engine tests passed!\n";
  return 0;
}
