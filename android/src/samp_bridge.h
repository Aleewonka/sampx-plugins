#pragma once

namespace sx::samp {

using ChatFilter = bool (*)(const char* text);

bool Init(ChatFilter filter);
bool IsConnected();
void SendCommand(const char* text);

}
