#pragma once

#include "raylib.h"
#include <string>

namespace ui {

bool Button(Rectangle bounds, const char *label, bool active = false,
            Color baseColor = {50, 56, 72, 255});

bool Checkbox(Rectangle bounds, const char *label, bool &value);

bool IntStepper(Rectangle bounds, const char *label, int &value, int step,
                int minVal, int maxVal);

bool TextField(Rectangle bounds, const char *label, std::string &text,
               int fieldId, int &focusedFieldId);

void DrawPanel(Rectangle bounds, const char *title);

} // namespace ui
