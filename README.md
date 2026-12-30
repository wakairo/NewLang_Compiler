# Pank

Pank is an experimental systems language for people who need C's control over
memory layout, allocation, and failure handling. It keeps those operations
explicit and lets the compiler check conditions such as ownership, borrowing,
and bounds. `newlangc` checks Pank source and emits C17, which a host C compiler
turns into an executable.

**Status.** The compiler is approaching conformance with Pank Minus 0.7.
Development is active and incomplete. The language and compiler come without
guarantees. [Specification](docs/reference/CURRENT_SPEC.md) · [Completion criteria and remaining work](docs/NewLang_v0_Completion_Design.md)

## Build and run an example

On a Linux host with GCC 14.2 or later, CMake 3.28 through 3.x, and Make, run:

```sh
git clone https://github.com/wakairo/NewLang_Compiler.git
cd NewLang_Compiler
CC=gcc-14 cmake -S . -B build-frontend -DNEWLANG_FRONTEND_ONLY=ON -DBUILD_TESTING=OFF
cmake --build build-frontend --target newlangc --parallel 2

./build-frontend/newlangc --check examples/device_settings_swap.nl
./build-frontend/newlangc --emit-c17-to build-frontend/settings.c examples/device_settings_swap.nl
gcc-14 -std=c17 -Wall -Wextra -Wpedantic -Werror -fstack-clash-protection \
  build-frontend/settings.c -o build-frontend/settings
./build-frontend/settings
```

This example swaps two fields by borrowing each field for a write and passing
its previous value to the next operation. The checker and the executable exit
successfully without printing output. [Example source](examples/device_settings_swap.nl)

## Explore

- Write and run a first program. [Tutorial](docs/NewLang_Tutorial.md)
- See the scope and assumptions of the checks. [What Pank checks](docs/NewLang_Guarantees.md)
- Read source examples and C interoperability guidance. [Pankish Style](docs/Pankish_Style.md) · [Moving from C to Pank](docs/NewLang_C_Migration.md)
- Set up supported host tools, run the test suite, or install the pinned LLVM SDK for infrastructure validation. [Build and validation](docs/NewLang_Compiler_Build.md)
- Find the language rules, project goals, and contribution workflow. [Project Compass](docs/NewLang_Project_Compass.md) · [Development process](docs/NewLang_Project_Development_Process.md)
