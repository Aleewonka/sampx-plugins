#pragma once
#include <string>

struct RpClump;

namespace sx::models {

void Init();
void Process();
RpClump* ReadClump(const std::string& path, bool vehicle);
bool LoadOriginal(int model);
bool IsModelAutoRHD(int model);

}
