#pragma once

class Entity {
public:
  Entity(int startX, int startY);

  int GetX() const;
  int GetY() const;

protected:
  int x;
  int y;
};