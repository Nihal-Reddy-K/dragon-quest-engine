#include "ui/SimpleUI.hpp"
#include <algorithm>

namespace ui {

bool Button(Rectangle bounds, const char *label, bool active, Color baseColor,
            bool disabled) {
  const Vector2 mouse = GetMousePosition();
  const bool hovered = !disabled && CheckCollisionPointRec(mouse, bounds);
  const bool clicked = hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

  Color fill = baseColor;
  if (disabled) {
    fill = Color{30, 24, 20, 255};
  } else if (active) {
    fill = theme::SurfaceActive;
  } else if (hovered) {
    fill = Color{static_cast<unsigned char>(std::min(255, baseColor.r + 18)),
                 static_cast<unsigned char>(std::min(255, baseColor.g + 15)),
                 static_cast<unsigned char>(std::min(255, baseColor.b + 12)),
                 255};
  }

  DrawRectangleRounded(bounds, 0.14f, 4, fill);
  DrawRectangleRoundedLinesEx(
      bounds, 0.14f, 4, 1.0f,
      disabled ? Color{56, 44, 36, 255}
               : (active ? theme::Gold
                         : (hovered ? theme::Bronze : theme::Border)));

  const int textW = MeasureText(label, 14);
  const int tx =
      static_cast<int>(bounds.x + (bounds.width - static_cast<float>(textW)) * 0.5f);
  const int ty = static_cast<int>(bounds.y + (bounds.height - 14.0f) * 0.5f);
  DrawText(label, std::max(static_cast<int>(bounds.x) + 6, tx), ty, 14,
           disabled ? theme::ParchmentMuted
                    : (active ? theme::Gold : theme::Parchment));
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

  DrawRectangleRounded(box, 0.2f, 4,
                       value ? theme::ForestGreen : theme::InputBg);
  DrawRectangleRoundedLinesEx(box, 0.2f, 4, 1.0f,
                              hovered ? theme::Gold : theme::Bronze);
  if (value) {
    DrawText("v", static_cast<int>(box.x + 5), static_cast<int>(box.y + 1), 14,
             theme::Parchment);
  }
  DrawText(label, static_cast<int>(box.x + 26), static_cast<int>(bounds.y + 4),
           14, theme::Parchment);
  return toggled;
}

bool IntStepper(Rectangle bounds, const char *label, int &value, int step,
                int minVal, int maxVal) {
  bool changed = false;
  DrawText(label, static_cast<int>(bounds.x), static_cast<int>(bounds.y + 4),
           13, theme::ParchmentMuted);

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
  DrawRectangleRounded(valRect, 0.14f, 4, theme::InputBg);
  DrawRectangleRoundedLinesEx(valRect, 0.14f, 4, 1.0f, theme::Border);
  const char *valText = TextFormat("%d", value);
  const int tw = MeasureText(valText, 14);
  DrawText(valText,
           static_cast<int>(valRect.x + (valRect.width - tw) * 0.5f),
           static_cast<int>(valRect.y + 4), 14, theme::Parchment);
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
           theme::ParchmentMuted);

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
  DrawRectangleRounded(box, 0.12f, 4, theme::InputBg);
  DrawRectangleRoundedLinesEx(box, 0.12f, 4, 1.0f,
                              focused ? theme::Gold : theme::Border);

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
           static_cast<int>(box.y + 4), 14, theme::Parchment);
  EndScissorMode();
  return modified;
}

void DrawPanel(Rectangle bounds, const char *title) {
  DrawRectangleRounded(bounds, 0.02f, 4, theme::PanelBg);
  DrawRectangleRoundedLinesEx(bounds, 0.02f, 4, 1.0f, theme::Border);
  DrawRectangle(static_cast<int>(bounds.x + 1), static_cast<int>(bounds.y + 1),
                static_cast<int>(bounds.width - 2), 26, theme::PanelHeader);
  DrawLine(static_cast<int>(bounds.x + 1), static_cast<int>(bounds.y + 27),
           static_cast<int>(bounds.x + bounds.width - 1),
           static_cast<int>(bounds.y + 27), theme::Border);
  DrawText(title, static_cast<int>(bounds.x + 10),
           static_cast<int>(bounds.y + 6), 14, theme::Gold);
}

void DrawShadowedBox(Rectangle bounds, Color fill, Color border,
                     float roundness) {
  Rectangle sh{bounds.x + 4.0f, bounds.y + 5.0f, bounds.width, bounds.height};
  DrawRectangleRounded(sh, roundness, 6, theme::Shadow);
  DrawRectangleRounded(bounds, roundness, 6, fill);
  DrawRectangleRoundedLinesEx(bounds, roundness, 6, 1.5f, border);
}

} // namespace ui
