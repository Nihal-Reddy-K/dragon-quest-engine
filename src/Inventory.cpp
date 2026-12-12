#include "Inventory.hpp"
#include <algorithm>

void Inventory::AddItem(const std::string &item, int quantity) {
  if (item.empty() || quantity <= 0) {
    return;
  }

  for (auto &entry : entries) {
    if (entry.itemId == item) {
      entry.quantity += quantity;
      return;
    }
  }

  entries.push_back({item, quantity});
}

bool Inventory::RemoveItem(const std::string &item, int quantity) {
  if (item.empty() || quantity <= 0) {
    return false;
  }

  for (auto it = entries.begin(); it != entries.end(); ++it) {
    if (it->itemId == item) {
      if (it->quantity < quantity) {
        return false;
      }
      it->quantity -= quantity;
      if (it->quantity == 0) {
        entries.erase(it);
      }
      return true;
    }
  }
  return false;
}

bool Inventory::HasItem(const std::string &item, int minQuantity) const {
  return GetQuantity(item) >= minQuantity;
}

int Inventory::GetQuantity(const std::string &item) const {
  for (const auto &entry : entries) {
    if (entry.itemId == item) {
      return entry.quantity;
    }
  }
  return 0;
}

std::size_t Inventory::GetItemCount() const {
  std::size_t total = 0;
  for (const auto &entry : entries) {
    total += static_cast<std::size_t>(entry.quantity);
  }
  return total;
}

std::vector<std::string> Inventory::GetItems() const {
  std::vector<std::string> ids;
  ids.reserve(entries.size());
  for (const auto &entry : entries) {
    ids.push_back(entry.itemId);
  }
  return ids;
}

const std::vector<InventoryEntry> &Inventory::GetEntries() const {
  return entries;
}

void Inventory::Clear() { entries.clear(); }
