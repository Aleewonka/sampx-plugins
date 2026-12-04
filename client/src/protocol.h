#pragma once
#include "util.h"

#include <functional>
#include <string>

namespace sx::net {

constexpr int kProtocolVersion = 1;

using Handler = std::function<void(const Args&)>;
using ResetHandler = std::function<void()>;

void On(const std::string& command, Handler handler);
void OnReset(ResetHandler handler);

bool FilterChat(uint32_t color, const char* text);
void Send(const std::string& line);
void Process();
bool Active();

}
