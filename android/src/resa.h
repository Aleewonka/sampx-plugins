#pragma once
#include <string>

namespace sx::resa {

void SetPaths(const char* dataDir, const char* configPath);

void SetConnected(bool connected);
bool OnChat(const char* text);
bool PopOutgoing(std::string& out);

}
