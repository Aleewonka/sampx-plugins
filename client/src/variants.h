#pragma once
#include <string>

class CVehicle;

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
void BeforeVehicleCreate(int vehicleId, int model);
void AfterVehicleCreate(int vehicleId);

Variant* ActiveVariant(CVehicle* vehicle);
const std::string& VariantName(const Variant* v);
bool VariantAutoRHD(const Variant* v);

}
