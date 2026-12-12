#include "editor/EditorHistory.hpp"
#include <utility>

TileBatchCommand::TileBatchCommand(std::string mapId,
                                   std::vector<TileChange> changes,
                                   std::string desc)
    : mapId(std::move(mapId)),
      changes(std::move(changes)),
      description(std::move(desc)) {}

void TileBatchCommand::Execute(ProjectDefinition &project) {
  auto it = project.maps.find(mapId);
  if (it == project.maps.end()) {
    return;
  }
  auto &m = it->second;
  for (const auto &ch : changes) {
    if (ch.layerIndex >= 0 && ch.layerIndex < static_cast<int>(m.layers.size()) &&
        ch.y >= 0 && ch.y < m.height && ch.x >= 0 && ch.x < m.width) {
      m.layers[ch.layerIndex].tiles[ch.y][ch.x] = ch.newTileId;
      if (ch.layerIndex == 0 && ch.y < static_cast<int>(m.tiles.size()) &&
          ch.x < static_cast<int>(m.tiles[ch.y].size())) {
        m.tiles[ch.y][ch.x] = ch.newTileId;
      }
    }
  }
}

void TileBatchCommand::Undo(ProjectDefinition &project) {
  auto it = project.maps.find(mapId);
  if (it == project.maps.end()) {
    return;
  }
  auto &m = it->second;
  for (auto rIt = changes.rbegin(); rIt != changes.rend(); ++rIt) {
    const auto &ch = *rIt;
    if (ch.layerIndex >= 0 && ch.layerIndex < static_cast<int>(m.layers.size()) &&
        ch.y >= 0 && ch.y < m.height && ch.x >= 0 && ch.x < m.width) {
      m.layers[ch.layerIndex].tiles[ch.y][ch.x] = ch.oldTileId;
      if (ch.layerIndex == 0 && ch.y < static_cast<int>(m.tiles.size()) &&
          ch.x < static_cast<int>(m.tiles[ch.y].size())) {
        m.tiles[ch.y][ch.x] = ch.oldTileId;
      }
    }
  }
}

std::string TileBatchCommand::Description() const { return description; }

MapSnapshotCommand::MapSnapshotCommand(std::string mapId,
                                       MapDefinition beforeState,
                                       MapDefinition afterState,
                                       std::string desc)
    : mapId(std::move(mapId)),
      beforeState(std::move(beforeState)),
      afterState(std::move(afterState)),
      description(std::move(desc)) {}

void MapSnapshotCommand::Execute(ProjectDefinition &project) {
  project.maps[mapId] = afterState;
}

void MapSnapshotCommand::Undo(ProjectDefinition &project) {
  project.maps[mapId] = beforeState;
}

std::string MapSnapshotCommand::Description() const { return description; }

void EditorHistory::Clear() {
  undoStack.clear();
  redoStack.clear();
}

void EditorHistory::PushExecuted(std::unique_ptr<IEditorCommand> cmd) {
  if (!cmd) {
    return;
  }
  undoStack.push_back(std::move(cmd));
  redoStack.clear();
  if (undoStack.size() > 80) {
    undoStack.erase(undoStack.begin());
  }
}

void EditorHistory::ExecuteAndPush(std::unique_ptr<IEditorCommand> cmd,
                                   ProjectDefinition &project) {
  if (!cmd) {
    return;
  }
  cmd->Execute(project);
  PushExecuted(std::move(cmd));
}

bool EditorHistory::CanUndo() const { return !undoStack.empty(); }
bool EditorHistory::CanRedo() const { return !redoStack.empty(); }

std::string EditorHistory::Undo(ProjectDefinition &project) {
  if (undoStack.empty()) {
    return "";
  }
  auto cmd = std::move(undoStack.back());
  undoStack.pop_back();
  cmd->Undo(project);
  std::string desc = cmd->Description();
  redoStack.push_back(std::move(cmd));
  return desc;
}

std::string EditorHistory::Redo(ProjectDefinition &project) {
  if (redoStack.empty()) {
    return "";
  }
  auto cmd = std::move(redoStack.back());
  redoStack.pop_back();
  cmd->Execute(project);
  std::string desc = cmd->Description();
  undoStack.push_back(std::move(cmd));
  return desc;
}
