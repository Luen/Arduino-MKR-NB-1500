// Use secrets.h when it exists; otherwise build against the example values so
// the project still compiles (it just won't reach your broker).
#pragma once

#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "include/secrets.h not found - using secrets.example.h placeholders"
#include "secrets.example.h"
#endif
