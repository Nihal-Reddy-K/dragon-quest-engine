#pragma once

#include <cstddef>
#include <string>
#include <vector>

struct InventoryEntry {
  std::string itemId;
  int quantity = 1;
};

// Stackable inventory storing item IDs and quantities.
class Inventory {
public:
  void AddItem(const std::string &item, int quantity = 1);
  bool RemoveItem(const std::string &item, int quantity = 1);
  bool HasItem(const std::string &item, int minQuantity = 1) const;
  int GetQuantity(const std::string &item) const;
  std::size_t GetItemCount() const;
  std::vector<std::string> GetItems() const;
  const std::vector<InventoryEntry> &GetEntries() const;
  void Clear();

private:
  std::vector<InventoryEntry> entries;
};
