#pragma once
#include <cstdint>

namespace sx::resa {

bool InlineHook(uintptr_t target, void* fn, void** original);

}
