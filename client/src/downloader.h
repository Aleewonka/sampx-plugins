#pragma once
#include <functional>
#include <string>
#include <vector>

namespace sx::dl {

using ReadyCallback = std::function<void()>;

void Init();
void Declare(const std::string& name, const std::string& version, size_t size);
bool IsReady(const std::string& name);
std::string PathOf(const std::string& name);
void WhenReady(std::vector<std::string> names, ReadyCallback callback);
void Process();
void Shutdown();

}
