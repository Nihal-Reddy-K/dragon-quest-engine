#pragma once

#include "data/Definitions.hpp"
#include <string>
#include <vector>

struct ValidationResult {
  bool ok = true;
  std::vector<std::string> errors;
  std::vector<std::string> warnings;

  void AddError(const std::string &msg) {
    ok = false;
    errors.push_back(msg);
  }

  void AddWarning(const std::string &msg) { warnings.push_back(msg); }
};

class ProjectLoader {
public:
  static ProjectDefinition LoadProject(const std::string &projectDir,
                                       ValidationResult &result);

  static ValidationResult ValidateProject(const ProjectDefinition &project);

  static bool SaveProject(const ProjectDefinition &project,
                          const std::string &projectDir, std::string &errorOut);

  static bool SaveMap(const MapDefinition &map, const std::string &projectDir,
                      std::string &errorOut);

  static ProjectDefinition CreateTemplateProject(const std::string &projectName,
                                                 const std::string &projectDir,
                                                 std::string &errorOut);

  static std::vector<std::string> ListProjects(const std::string &projectsRoot);

  static std::vector<TileDefinition> CreateDefaultTiles();
};
