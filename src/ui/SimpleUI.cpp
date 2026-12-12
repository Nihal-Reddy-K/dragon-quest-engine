#include "ui/SimpleUI.hpp"
#include <algorithm>

namespace ui {

bool Button(Rectangle bounds, const char *label, bool active, Color baseColor) {
  const Vector2 mouse = GetMousePosition();
  const bool hovered = CheckCollisionPointRec(mouse, bounds);
  const bool clicked = hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

  Color fill = baseColor;
  if (active) {
    fill = Color{72, 118, 185, 255};
  } else if (hovered) {
    fill = Color{static_cast<unsigned char>(std::min(255, baseColor.r + 22)),
                 static_cast<unsigned char>(std::min(255, baseColor.g + 22)),
                 static_cast<unsigned char>(std::min(255, baseColor.b + 22)),
                 255};
  }

  DrawRectangleRec(bounds, fill);
  DrawRectangleLinesEx(bounds, 1.0f,
                       active ? GOLD : Color{90, 98, 120, 255});

  const int textW = MeasureText(label, 14);
  const int tx =
      static_cast<int>(bounds.x + (bounds.width - static_cast<float>(textW)) * 0.5f);
  const int ty = static_cast<int>(bounds.y + (bounds.height - 14.0f) * 0.5f);
  DrawText(label, std::max(static_cast<int>(bounds.x) + 4, tx), ty, 14,
           RAYWHITE);
  return clicked;
}

bool Checkbox(Rectangle bounds, const char *label, bool &value) {
  const Rectangle box{bounds.x, bounds.y + 3.0f, 18.0f, 18.0f};
  const Vector2 mouse = GetMousePosition();
  const bool hovered = CheckCollisionPointRec(mouse, bounds);
  const bool toggled = hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
  if (toggled) {
    value = !value;
  }

  DrawRectangleRec(box, value ? Color{68, 155, 92, 255} : Color{40, 44, 56, 255});
  DrawRectangleLinesEx(box, 1.0f, hovered ? GOLD : Color{110, 118, 140, 255});
  if (value) {
    DrawText("X", static_cast<int>(box.x + 5), static_cast<int>(box.y + 2), 14,
             RAYWHITE);
  }
  DrawText(label, static_cast<int>(box.x + 26), static_cast<int>(bounds.y + 4),
           14, RAYWHITE);
  return toggled;
}

bool IntStepper(Rectangle bounds, const char *label, int &value, int step,
                int minVal, int maxVal) {
  bool changed = false;
  DrawText(label, static_cast<int>(bounds.x), static_cast<int>(bounds.y + 4),
           13, LIGHTGRAY);

  const float btnW = 24.0f;
  const float valW = 54.0f;
  const float rightX = bounds.x + bounds.width;
  const Rectangle minusRect{rightX - btnW * 2.0f - valW - 4.0f, bounds.y, btnW,
                            bounds.height};
  const Rectangle valRect{rightX - btnW - valW - 2.0f, bounds.y, valW,
                          bounds.height};
  const Rectangle plusRect{rightX - btnW, bounds.y, btnW, bounds.height};

  if (Button(minusRect, "-")) {
    value = std::max(minVal, value - step);
    changed = true;
  }
  DrawRectangleRec(valRect, Color{26, 28, 36, 255});
  DrawRectangleLinesEx(valRect, 1.0f, Color{80, 88, 110, 255});
  const char *valText = TextFormat("%d", value);
  const int tw = MeasureText(valText, 14);
  DrawText(valText,
           static_cast<int>(valRect.x + (valRect.width - tw) * 0.5f),
           static_cast<int>(valRect.y + 4), 14, RAYWHITE);
  if (Button(plusRect, "+")) {
    value = std::min(maxVal, value + step);
    changed = true;
  }
  return changed;
}

bool TextField(Rectangle bounds, const char *label, std::string &text,
               int fieldId, int &focusedFieldId) {
  bool modified = false;
  DrawText(label, static_cast<int>(bounds.x), static_cast<int>(bounds.y), 12,
           LIGHTGRAY);

  const Rectangle box{bounds.x, bounds.y + 15.0f, bounds.width,
                      bounds.height - 15.0f};
  const Vector2 mouse = GetMousePosition();
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    if (CheckCollisionPointRec(mouse, box)) {
      focusedFieldId = fieldId;
    } else if (focusedFieldId == fieldId) {
      focusedFieldId = -1;
    }
  }

  const bool focused = (focusedFieldId == fieldId);
  DrawRectangleRec(box, Color{24, 26, 34, 255});
  DrawRectangleLinesEx(box, 1.0f, focused ? GOLD : Color{82, 90, 112, 255});

  if (focused) {
    int ch = GetCharPressed();
    while (ch > 0) {
      if (ch >= 32 && ch <= 125 && text.size() < 96) {
        text.push_back(static_cast<char>(ch));
        modified = true;
      }
      ch = GetCharPressed();
    }
    if (IsKeyPressed(KEY_BACKSPACE) && !text.empty()) {
      text.pop_back();
      modified = true;
    }
  }

  std::string shown = text;
  if (focused) {
    shown.push_back('_');
  }
  BeginScissorMode(static_cast<int>(box.x + 2), static_cast<int>(box.y + 1),
                   static_cast<int>(box.width - 4),
                   static_cast<int>(box.height - 2));
  DrawText(shown.c_str(), static_cast<int>(box.x + 6),
           static_cast<int>(box.y + 4), 14, RAYWHITE);
  EndScissorMode();
  return modified;
}

void DrawPanel(Rectangle bounds, const char *title) {
  DrawRectangleRec(bounds, Color{32, 35, 46, 255});
  DrawRectangleLinesEx(bounds, 1.0f, Color{65, 72, 94, 255});
  DrawRectangle(static_cast<int>(bounds.x), static_cast<int>(bounds.y),
                static_cast<int>(bounds.width), 26, Color{42, 47, 62, 255});
  DrawText(title, static_cast<int>(bounds.x + 10), static_cast<int>(bounds.y + 6),
           14, GOLD);
}

} // namespace ui
