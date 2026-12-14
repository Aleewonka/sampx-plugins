#pragma once
#include <string>

namespace sx::variants {

struct Variant;

class ScopedSwap {
public:
    explicit ScopedSwap(Variant* v);
    ~ScopedSwap();
    ScopedSwap(const ScopedSwap&) = delete;
    ScopedSwap& operator=(const ScopedSwap&) = delete;

private:
    Variant* variant_ = nullptr;
};

void Init();
void Process();

Variant* ActiveVariant(void* vehicle);
const std::string& VariantName(const Variant* v);
bool VariantAutoRHD(const Variant* v);
bool IsAutomobile(void* vehicle);

}
