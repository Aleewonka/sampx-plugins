#pragma once

#include <string>

class CBaseModelInfo;
struct RpClump;

namespace sx::models {

void Init();
void Process();
RpClump* ReadClump(const std::string& path, CBaseModelInfo* mi, bool vehicle);
bool IsModelAutoRHD(int model);

}
