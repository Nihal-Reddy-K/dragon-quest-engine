#pragma once

#include "raylib.h"
#include "ui/Theme.hpp"
#include <string>

namespace ui {

bool Button(Rectangle bounds, const char *label, bool active = false,
            Color baseColor = theme::Surface, bool disabled = false);

bool Checkbox(Rectangle bounds, const char *label, bool &value);

bool IntStepper(Rectangle bounds, const char *label, int &value, int step,
                int minVal, int maxVal);

bool TextField(Rectangle bounds, const char *label, std::string &text,
               int fieldId, int &focusedFieldId);

void DrawPanel(Rectangle bounds, const char *title);

void DrawShadowedBox(Rectangle bounds, Color fill = theme::PanelBg,
                     Color border = theme::Bronze, float roundness = 0.04f);

} // namespace ui
