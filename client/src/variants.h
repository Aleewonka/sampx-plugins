#pragma once

namespace sx::variants {

void Init();
void Process();
void BeforeVehicleCreate(int vehicleId, int model);
void AfterVehicleCreate(int vehicleId);

}
