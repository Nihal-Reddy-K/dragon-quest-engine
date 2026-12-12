#pragma once

#include "data/Definitions.hpp"
#include <memory>
#include <string>
#include <vector>

struct TileChange {
  int layerIndex = 0;
  int x = 0;
  int y = 0;
  std::string oldTileId;
  std::string newTileId;
};

class IEditorCommand {
public:
  virtual ~IEditorCommand() = default;
  virtual void Execute(ProjectDefinition &project) = 0;
  virtual void Undo(ProjectDefinition &project) = 0;
  virtual std::string Description() const = 0;
};

class TileBatchCommand : public IEditorCommand {
public:
  TileBatchCommand(std::string mapId, std::vector<TileChange> changes,
                   std::string desc);

  void Execute(ProjectDefinition &project) override;
  void Undo(ProjectDefinition &project) override;
  std::string Description() const override;

private:
  std::string mapId;
  std::vector<TileChange> changes;
  std::string description;
};

class MapSnapshotCommand : public IEditorCommand {
public:
  MapSnapshotCommand(std::string mapId, MapDefinition beforeState,
                     MapDefinition afterState, std::string desc);

  void Execute(ProjectDefinition &project) override;
  void Undo(ProjectDefinition &project) override;
  std::string Description() const override;

private:
  std::string mapId;
  MapDefinition beforeState;
  MapDefinition afterState;
  std::string description;
};

class EditorHistory {
public:
  void Clear();
  void PushExecuted(std::unique_ptr<IEditorCommand> cmd);
  void ExecuteAndPush(std::unique_ptr<IEditorCommand> cmd,
                      ProjectDefinition &project);

  bool CanUndo() const;
  bool CanRedo() const;
  std::string Undo(ProjectDefinition &project);
  std::string Redo(ProjectDefinition &project);

private:
  std::vector<std::unique_ptr<IEditorCommand>> undoStack;
  std::vector<std::unique_ptr<IEditorCommand>> redoStack;
};
