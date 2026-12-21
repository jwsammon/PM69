#pragma once
#include <vector>

namespace pm69
{
// values: "id=value;id=value" in real units (%, Hz, dB, choice index, 0/1)
struct FactoryPreset { const char* category; const char* name; const char* values; };
const std::vector<FactoryPreset>& factoryPresets();
} // namespace pm69
