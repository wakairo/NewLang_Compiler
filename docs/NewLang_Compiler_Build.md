# Build and validate the Pank compiler

The C17-emitting compiler can be built on a prepared Linux host with GCC 14.2 or
later or Clang, CMake 3.28 through 3.x, and Make. Builds with tests enabled also
require Python 3.12 or later. CI uses GCC 14 and the pinned Clang 23.1.3.
GCC 14.2 is the minimum supported GCC for the compiler and its generated C.
[GCC PR114207](https://gcc.gnu.org/PR114207) · [Toolchain decisions](P0_TOOLCHAIN_DECISIONS.md)

On Ubuntu 24.04, install `gcc-14`, `make`, and `cmake` for the [quickstart](../README.md#build-and-run-an-example). The commands use `gcc-14` because the distribution can ship an older default `gcc`. Builds using the full suite should also put the supported GCC first on `PATH` under the name `gcc` for tests that invoke it directly.

## Frontend checks and native execution

`newlangc --check SOURCE` runs source checking. `newlangc SOURCE` emits C17 to
stdout. `newlangc --emit-c17-to FILE SOURCE` writes C17 to a named file and
preserves an existing output on a failed compilation. A successful CHECK
establishes source acceptance. An executable also requires successful C17
emission and a host C compiler. Use the C compiler options and deployment
conditions described in the stack safety guide for generated code. [File handling](../tests/p694/README.md) · [Stack safety](NewLang_Stack_Safety.md)

To enable the frontend tests, use a fresh build directory:

```sh
build_dir=$(mktemp -d ./build-frontend.XXXXXXXX)
CC=gcc-14 cmake -S . -B "$build_dir" -DCMAKE_BUILD_TYPE=Debug -DNEWLANG_FRONTEND_ONLY=ON
cmake --build "$build_dir" --parallel 2
ctest --test-dir "$build_dir" --output-on-failure
```

This route exercises the source checker, C17 emission, and native tests selected
for the LLVM-independent build. [Frontend CI workflow](../.github/workflows/compiler-frontend-ci.yml)

## Full validation with LLVM 23.1.3

The full CI setup uses a pinned LLVM SDK to run the LLVM C API smoke test in
addition to the production compiler's C17 and native tests. On Ubuntu 24.04 or
Debian 13 x86_64, `scripts/bootstrap.py` selects the exact curated SDK and
verifies the downloaded or cached archive against its committed checksum.
A new SDK installation requires at least 3 GiB of free staging space. [Bootstrap script](../scripts/bootstrap.py) · [SDK lock](../scripts/toolchain-lock.json) · [SDK release and provenance](https://github.com/wakairo/NewLang_Compiler/releases/tag/llvm-23.1.3-newlang-sdk-linux-x64-v1)

Ubuntu 24.04 host packages:

```sh
sudo apt-get update
sudo apt-get install --no-install-recommends -y \
  gcc-14 g++-14 make cmake python3 zstd \
  libstdc++6 zlib1g-dev libzstd-dev libtinfo-dev libxml2-dev
```

On Debian 13, use the signed distribution packages `gcc`, `g++`, `make`,
`cmake`, `python3`, `zstd`, `libstdc++6`, `zlib1g-dev`, `libzstd-dev`,
`libncurses-dev`, and `libxml2-dev`.

From the repository root:

```sh
python3 scripts/bootstrap.py
. .deps/activate.sh
build_dir=$(mktemp -d ./build-llvm.XXXXXXXX)
CC=gcc-14 cmake -S . -B "$build_dir" -DCMAKE_BUILD_TYPE=Debug
cmake --build "$build_dir" --parallel 2
ctest --test-dir "$build_dir" --output-on-failure
```

The CMake test suite includes the registered native, checker, and C API tests.
GitHub Actions also runs compiler configurations with ASan and UBSan. [CI checks and test selection](Compiler_CI_2453.md) · [Validation workflow](../.github/workflows/compiler-ci.yml)

## C formatting

Activate the SDK, then run the formatter check from the repository root:

```sh
. .deps/activate.sh
bash scripts/check-format.sh
```

You can also set `CLANG_FORMAT` to an already verified `clang-format` 23.1.3
executable. Use `bash scripts/format.sh` to apply formatting. [Format check](../scripts/check-format.sh)
