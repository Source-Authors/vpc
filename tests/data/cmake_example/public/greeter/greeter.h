// Copyright Valve Corporation, All rights reserved.
//
// Shared library of the vpc /cmake example.

#ifndef EXAMPLE_GREETER_GREETER_H_
#define EXAMPLE_GREETER_GREETER_H_

#if defined(_WIN32)
#if defined(GREETER_DLL_EXPORT)
#define GREETER_API __declspec(dllexport)
#else
#define GREETER_API __declspec(dllimport)
#endif
#else
// Symbols are hidden by default (the scripts), exports are visible.
#define GREETER_API __attribute__((visibility("default")))
#endif

namespace greeter {

// Writes "Hello, <name>! <answer>" into `out`, returns its length or -1.
GREETER_API int Greet(const char *name, char *out, int size);

}  // namespace greeter

#endif  // !EXAMPLE_GREETER_GREETER_H_
