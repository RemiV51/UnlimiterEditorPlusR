// Compatibility helpers for the Microsoft-style source and MinGW-w64.
#pragma once

#if defined(__GNUC__) && !defined(_MSC_VER)
#define MINGW_W32

#include <algorithm>
#include <cstdint>
using std::max;
using std::min;

#define FUNCTION_ADDRESS(fn) ((DWORD)(uintptr_t)(fn))

#ifndef __cdecl
#define __cdecl
#endif

#define SAFE_TRY if (1)
#define SAFE_EXCEPT(condition) else if (0)

#define PRAGMA_COMMENT_LIB(name)
#else
#define SAFE_TRY __try
#define SAFE_EXCEPT(condition) __except(condition)
#define FUNCTION_ADDRESS(fn) ((DWORD)(fn))
#define PRAGMA_COMMENT_LIB(name) __pragma(comment(lib, name))
#endif
