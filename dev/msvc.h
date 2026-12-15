// Lets Visual Studio's compiler build Nabbed for quick local tests. Releases are still built by b.sh with mingw-w64.
#pragma once
#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#define _USE_MATH_DEFINES
#include <guiddef.h>
#include <intrin.h>
#define __builtin_popcount __popcnt
#define __CRT_UUID_DECL(...)
#endif
