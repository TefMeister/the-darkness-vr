#pragma once
#include <cstdint>
struct R{uint32_t u32;}; struct Ctx{R r3;};
#define DECLARE_REX_FUNC(n) void __imp__##n(Ctx&, unsigned char*);
#define REX_HOOK_RAW(n) void n##_hook(Ctx& ctx, unsigned char* base)
