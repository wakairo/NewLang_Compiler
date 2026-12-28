# NewLang Compiler

NewLang compiler implementation, written in C17. LLVM is the planned primary
backend; the current runnable CLI emits C17 for bounded reference profiles.

**P0 through P7 are complete and merged.** P6 adds the Draft 17.10 bounded
registered closed-sum source slice, and P7 adds bounded dependency-aware
ref-valued match-result joins without changing canonical semantics.
P7 is reviewed/merged and CLOSED. P8 adds host-registered non-generic block bodies,
definition-time validation and body-sensitive direct known calls; **P8 is reviewed/merged and CLOSED**.
P9 implements the Draft 17.11 dedicated `return expression;` item in registered
ordinary-function lexical blocks, with bounded zero/one-normal-arm match flow.
[P9 review evidence](docs/P9_EXPLICIT_RETURN_SLICE_REPORT.md) records the scope and limits.
P10 enforces Draft 17.12's exact `unit` ordinary lexical name reservation while preserving builtin values and member labels.
P12 enforces Draft 17.14 ordinary-name reservation for `fn`, `let`, `return`, and `match`, with diagnostics distinct from core `unit` and member labels preserved.
P11 adds Draft 17.13's bounded top-level non-generic `fn` declarations, whole-unit signature visibility and acyclic body calls. Calls that can enter an active function again are checked by their signatures (section 34.8).

P13 adds Draft 17.15's minimal core `bool` and exact `if (expression) { ... } else { ... }`, finite normal/return joins and if/else ordinary-name reservation. Distinct non-Copy conditional identities remain structured precision rejections. [P13 report](docs/P13_IF_SOURCE_SEMANTIC_SLICE_REPORT.md) records the review scope.

P14 adds exact Draft 17.17 `loop (...) { ... }`, `continue(...);` and `break expression;`
with unknown Copy-carried slots, an exact captured frame, all-edge closure and finite
Break/ref joins. Rich cyclic correlations remain structured precision rejections.
[P14 contract](docs/P14_LOOP_SOURCE_SEMANTIC_SLICE_CONTRACT.md) and
[P14 report](docs/P14_LOOP_SOURCE_SEMANTIC_SLICE_REPORT.md) define the bounded review scope.

## Authority

The canonical language authority is the [v0 specification](docs/reference/NewLang_v0_spec.md)
on protected main. [CURRENT_SPEC](docs/reference/CURRENT_SPEC.md) explains how to
identify current and historical versions. Reviewed process/backend contracts and
implementation/formal results have their respective policy and evidence roles.
Backend Contract v0.4 defines backend obligations. The Charter, Handoff Manifest
and project process documents are policy/evidence, not language semantics.
[F0 / NewLang_FormalProof](https://github.com/wakairo/NewLang_FormalProof) and the
frozen M7.5 Python oracle are evidence; Lean is not a build dependency.
M7, P4/R1/F1.4/F1.5, P5, R2, M9.1/P6/R3/M9.2/P7 are reviewed/closed.
Semantic Sync checkpoints and later track starts are recorded through separate Coordination handoffs.
See the [P2 grammar audit](docs/P2_MINIMAL_SYNTAX_CONTRACT.md),
[P3 semantic contract](docs/P3_SEMANTIC_SLICE_CONTRACT.md),
[P4 raw-storage contract](docs/P4_RAW_STORAGE_SEMANTIC_SLICE_CONTRACT.md) and
[P5 source contract](docs/P5_SOURCE_FRONTEND_SLICE_CONTRACT.md) and
[P6 sum contract](docs/P6_CLOSED_SUM_SOURCE_SLICE_CONTRACT.md).

## Named C17 output (POSIX host)

Use `newlangc --emit-c17-to OUTPUT.c SOURCE.nl` to preserve an existing output
when compilation or saving fails. The compiler stages the same normal C17 bytes
in a private sibling file, then replaces the target only after emission, flush
and close succeed. Source aliases and symlink/special-file destinations are
refused. Default stdout and `--check` retain their existing behavior.
See [the file-handling contract and tests](tests/p694/README.md) for platform,
permissions, concurrency and crash limits.

## Direct Array4 construction (bounded ordinary CLI)

`newlangc --check SOURCE.nl` and ordinary C17 emission support a `main()->unit`
containing one or two direct local `Array<Option<u8>,4>` constructions, each
with four immediate `Option<u8>::None` initializers, followed by `unit`.
[Examples and implementation limits](tests/p791/README.md) show the exact shape.
Array Copy, standalone Option and Option-returning functions remain **implementation
unsupported**; this is not a language-level prohibition or a decision on their
source eligibility. No indexing, element borrowing or container operations are
provided by this construction path.

## Setup: choose a route

Choose the tools needed for your task, rather than treating the CI operating
system as a requirement for every use of NewLang.

| Your task | Start here | What it covers |
| --- | --- | --- |
| Build/develop the compiler or try source CHECK and bounded C17/native examples | [LLVM-independent frontend build](#llvm-independent-frontend-build); [first-user example](#initial-some-first-user-quickstart-no-llvm) | No LLVM bootstrap, SDK download or LLVM linkage. **NO LLVM / PARTIAL** validation. |
| Build with the pinned SDK and run LLVM infrastructure validation | [Full SDK setup](#full-sdk-setup) | Exact curated LLVM **23.1.3**, including the LLVM C API link/run smoke. Automatic acquisition is restricted to **Ubuntu 24.04 / Debian 13 x86_64** with host prerequisites. |
| Check or apply C/H formatting only | [Formatter only](#formatter-only) | Use an already authenticated, version-checked **clang-format 23.1.3** executable. No compiler build or LLVM C API smoke is required. |

### Requirements and verified environments

[CMakeLists.txt](CMakeLists.txt) requires a C17-capable GNU or Clang host
compiler and **CMake >=3.28, <4.0**. The normal test-enabled build also
requires **Python >=3.12**. A build tool such as make is needed for the
chosen CMake generator. These requirements apply to the selected build
route; formatter-only use does not require CMake or a compiler build.
The existing host code/tests also use POSIX facilities and linker features
such as `--wrap`; merely having a C17 compiler does not establish support
for every OS, Linux distribution or toolchain.

The following are separate records of development, tooling and CI use,
not a universal compatibility matrix or minimum-version table.

**Supported C compilers: GCC 14.2 or later, or Clang.** CI tests GCC 14 and Clang
23.1.3. This applies to building the compiler and to compiling the C it
generates. Older GCC stops with an error, because
[GCC PR114207](https://gcc.gnu.org/PR114207) can silently change the result of a
correct program at `-O2`, `-O3` or `-Os`. On Ubuntu 24.04 the default `gcc` is
13.3; install `gcc-14` and use that name. Some tests call `gcc` directly, so put
a directory where `gcc` links to `gcc-14` first in `PATH` before running the full
suite.

**Recursive functions have a stack limit.** Functions that can call each other
again stop the program with `NewLang: recursion limit reached` once their calls
use 1 MiB of stack. Set another size in bytes when you compile the generated C:
`-DNEWLANG_RECURSION_STACK=4194304`. Pank does not prove that a recursion ends,
just as it does not for a loop. The generated C decides the limit without the
operating system, so these points are yours to check:

- The real stack must be larger than the limit. It also holds one more call of
  such a function, and the calls that lead to no such function. Leave
  room too for the ordinary functions before a cycle or between two cycles: they
  do not look at the limit themselves, so a large array in one of them can
  overflow before the next cycle begins. Lower the limit for threads with a
  small stack.
- Each thread and each call from C starts to count again. A cycle that leads
  through a C function and back into an `export(c)` function is not counted as
  one.
- The number of calls that fit depends on the compiler and its options. A build
  without optimization or with sanitizers stops earlier. If the compiler makes a
  loop of the calls, they need no stack and do not stop.
- The C stops with an error, instead of running unchecked, where GCC or Clang is
  missing or the processor is not one whose stack is known to grow down.

**Pass `-fstack-clash-protection` when you compile the generated C.** The limit
above does not cover every way to run out of stack. Without this option, a
function with a large array can step over the guard page and change other
memory, and the program may not stop at all. Some distributions turn it on by
default and others do not. [Stack safety](docs/NewLang_Stack_Safety.md) (in Japanese) lists the other
conditions, such as threads with a stack of their own, and what is not verified.

| Role / environment | Verified or reported scope | Evidence and limits |
| --- | --- | --- |
| **Compiler development: Debian GNU/Linux 13 x86_64**, existing Codex P environment | P reports GCC **13.3.0 (Ubuntu package)**, SDK Clang **23.1.3**, CMake/CTest **3.31.10**, Python **3.12.14**; frontend-only Debug/strict C17, O0/O2 native and targeted sanitizers. | [P1158 environment card](https://github.com/wakairo/NewLang_Compiler/issues/1158#issuecomment-6632171039), [local result](https://github.com/wakairo/NewLang_Compiler/issues/1158#issuecomment-6630010102), candidate `900533803a2690fa35083e43908123e504b26627`. P-reported, not an independent host audit. **Local LLVM smoke was not tested**; this is not a clean-bootstrap or Debian full-SDK result. |
| **Formatter only: Debian 13.6 x86_64**, separate T environment | Authenticated curated SDK's clang-format **23.1.3**, loader/version readiness and bounded formatter-script cases. | [T1141 result](https://github.com/wakairo/NewLang_Compiler/issues/1141#issuecomment-6627522407), candidate `06d06fc72d031102632c379bc94f10cd60303d81`. No local compiler build, LLVM smoke or full CTest run. Candidate-script results are not proof of adoption on main. |
| **CI: Ubuntu 24.04 x86_64**, GitHub Actions | FULL5: GCC 14 Debug/Release, curated Clang23.1.3, ASan and UBSan; separate GCC frontend-only PARTIAL lane. | [FULL workflow](.github/workflows/compiler-ci.yml), [PARTIAL workflow](.github/workflows/compiler-frontend-ci.yml). Recorded successful main-push [FULL](https://github.com/wakairo/NewLang_Compiler/actions/runs/41812752417) / [PARTIAL](https://github.com/wakairo/NewLang_Compiler/actions/runs/41812753111) at `cdf23f6b8cf6a38caca62e135365277bdb833206`. These results belong to that SHA, not every later checkout. |

P's GCC package origin is Ubuntu, but the reported **host OS is Debian**.
P reports that detailed tool paths/build flags are in existing local
receipts; those unpublished bytes have not been independently audited here.
The exact P OS point release, loader and complete SDK acquisition/activation
details remain unconfirmed here. The environment card is not a fresh-setup
test. Reported host-tool versions are observations, not newly imposed
minimum versions; SDK/formatter **23.1.3** remains a fixed identity.

## Two-byte settings swap (ordinary CLI, no LLVM)

The standalone
[`examples/device_settings_swap.nl`](examples/device_settings_swap.nl) uses
Draft17.33's bounded two-u8 nominal fields: two separate scoped writes swap
`port=7, mode=31` to `port=31, mode=7`, forwarding the first `replace`'s actual
old Copy to the second write. Complete the
[frontend-only build](#llvm-independent-frontend-build) first. The commands
below use GCC 14 as the host compiler example:

```sh
./build-frontend/newlangc --check examples/device_settings_swap.nl
./build-frontend/newlangc examples/device_settings_swap.nl > build-frontend/settings.c
gcc-14 -std=c17 -Wall -Wextra -Wpedantic -Werror build-frontend/settings.c -o build-frontend/settings
./build-frontend/settings
echo $?
ctest --test-dir build-frontend -R '^p679_' --output-on-failure
```

Expected: silent CHECK, generated C17, executable exit0 and **no NewLang guest
stdout**. The registered regression separately observes actual original fields,
old values and forwarding at O0/O2; exit0 alone does not display those values.
This finite lexical example has no heap Allocation/Domain, general nominal ABI,
module privacy or safe-library guarantee. It is a technical composition step,
not a complete real-user checkpoint or Product GO. The separate factored-C
comparison and evidence limits are in [`tests/p679`](tests/p679/README.md).

## Experimental C17 scalar consumer

`newlangc --experimental-c17-u8-export FUNCTION SOURCE` can emit a producer-only
C17 translation unit for one source-checked, zero-argument `u8` helper in the
existing finite Copy body profile. An independent C17 consumer includes the
versioned header and links a separately compiled producer object. This opt-in
target ABI is experimental; it is not source FFI, record-state export or a
safe-library guarantee. See [the contract, commands and evidence](tests/p688/README.md).

## Initial Some: first-user quickstart (no LLVM)

The existing
[`tests/fixtures/node_initial_some.nl`](tests/fixtures/node_initial_some.nl)
demonstrates a bounded **source → semantic check / checked-owned → C17 →
native execution** path. It constructs two lexical `Node` locals; the second
initializes `Option<ptr<Node>>::Some(peer_ptr)` pointing to the first.
This is **not** a heap-allocation example.

The complete installation example below uses **Ubuntu 24.04 x86_64**
(including WSL2 Ubuntu 24.04); this is an example environment, not an OS
requirement for the frontend. It installs GCC 14, make, CMake **>=3.28,
<4.0**, and Python **>=3.12**. Skip `git clone`/`cd` when already in the
repository root and skip package installation when the prerequisites are
already present. On another prepared host, use the
[frontend-only build](#llvm-independent-frontend-build), then run the same
CHECK/emission steps and compile the generated C with your configured host
C compiler. The commands below name `gcc-14` explicitly; no Debian package
installation or fresh-bootstrap procedure is implied.

```sh
git clone https://github.com/wakairo/NewLang_Compiler.git
cd NewLang_Compiler
sudo apt-get update
sudo apt-get install --no-install-recommends -y gcc-14 make cmake python3

CC=gcc-14 cmake -S . -B build-frontend -DCMAKE_BUILD_TYPE=Debug \
  -DNEWLANG_FRONTEND_ONLY=ON
cmake --build build-frontend --parallel 2

./build-frontend/newlangc --check tests/fixtures/node_initial_some.nl
./build-frontend/newlangc tests/fixtures/node_initial_some.nl \
  > build-frontend/node_initial_some.c
gcc-14 -std=c17 -Wall -Wextra -Wpedantic -Werror \
  build-frontend/node_initial_some.c -o build-frontend/node_initial_some
./build-frontend/node_initial_some
echo $?
```

Expected: `--check` succeeds **silently**, emission writes C17 to the
redirected file (not a binary), and `echo $?` prints **0**. This finite
`main()->unit` program prints no guest output. `--check` parses and
semantically checks the actual source and constructs checked-owned state; it
does **not** prove the backend supports every checked program. Normal
`newlangc SOURCE` emits C17 only after checking succeeds.

For the existing stronger native integration test with passive physical
C-pointer/Option observations (the simple exit-code smoke above does not
perform these observations):

```sh
ctest --test-dir build-frontend -R '^node_initial_native\.integration$' --output-on-failure
```

No LLVM bootstrap, SDK download or LLVM linkage is required in this lane.
This demonstrates **only** bounded reference C17, not general/full-program
code generation, a working LLVM language backend or public library API, heap
allocation, nonCopy ownership, general graphs, full soundness or Product GO.
See [CLI contract](#cli-contract) and
[frontend-only build details](#llvm-independent-frontend-build).

<a id="full-sdk-setup"></a>

## Full setup — curated LLVM 23.1.3 (Ubuntu 24.04 / Debian 13 x86_64)

The curated LLVM 23.1.3 toolchain is **adopted on main** (merged PR #451);
this is the full infrastructure/validation route, not required for the
LLVM-independent quickstart. The [current language specification](docs/reference/NewLang_v0_spec.md)
and [version guidance](docs/reference/CURRENT_SPEC.md) are maintained independently
of this toolchain adoption. The full route exercises the LLVM C API smoke;
it does not establish general LLVM lowering or a general language backend,
and is not a build or installation of every upstream LLVM component.

The [bootstrap implementation](scripts/bootstrap.py) selects the identical
[locked archive](scripts/toolchain-lock.json) for **Ubuntu 24.04 x86_64**
(including matching WSL2 Ubuntu userspace) and **Debian 13 x86_64**.
Other hosts are rejected. Linux x86_64 alone is not a compatibility guarantee:
loader/runtime and link-time dependencies must also be satisfied. Minimum
libc/C++ runtime versions for this curated archive have not been established
here; do not reuse ABI limits from the older 23.1.2 packages.

This route does **not** fetch the original 1.19 GB official archive or the
old 23.1.2 apt.llvm.org .deb packages. Use Python >=3.12, CMake >=3.28,<4.0,
a working C/C++ host toolchain, make and zstd. The Ubuntu recipe below
installs the tested GCC 14/G++ 14 toolchain and signed host development
libraries required for LLVM's static-link closure (zlib/zstd/tinfo/XML).
The bootstrap requires **at least 3 GiB of free staging space** for a new
SDK installation; this is not the total disk-space requirement of a build.
Run the commands from the repository root:

```sh
sudo apt-get update
sudo apt-get install --no-install-recommends -y \
  gcc-14 g++-14 make cmake python3 zstd \
  libstdc++6 zlib1g-dev libzstd-dev libtinfo-dev libxml2-dev
python3 scripts/bootstrap.py
. .deps/activate.sh
CC=gcc-14 cmake -S . -B build-gcc -DCMAKE_BUILD_TYPE=Debug
cmake --build build-gcc --parallel 2
ctest --test-dir build-gcc --output-on-failure
./build-gcc/newlangc --version
```

The committed `scripts/toolchain-lock.json` selects exact `llvmorg-23.1.3`
source commit `0d261d1ca552c95a8f007e061c787ac7132fbcbc` and a separate
**unofficial NewLang-curated GitHub prerelease** asset, exact SHA-256
`5369d292ef513d32758634f98ec7cf62c52f82a0a333eb330ecf9a325648b133`
(126,520,077 bytes). Both cached bytes and freshly downloaded GitHub Release
bytes are SHA-checked before bounded `zstd --long=30` tar validation and
rootless extraction. `.deps/activate.sh` activates exact SDK-local
`llvm-config-23`, `clang-23`, `clang-format-23`. It is static-only LLVM;
CMake links the unchanged `llvm.c_api` via static LLVM libraries and uses the
C++ linker **only for the infrastructure C API smoke**. The Production
compiler still uses strict C17. No `latest`, unreviewed mirror, binary
maintainer script, SDK-dependent frontend fallback or trust in cache hits.

The original LLVM GitHub tarball had a verified upstream GPG signature, but
**the curated archive is not separately GPG signed**. Its authenticity is
the *committed exact GitHub-hosted archive SHA*, plus its internal
`PROVENANCE.md` and `licenses/`. Its selection was compared locally against
496 original LLVM SDK entries. License/NOTICE inclusion is a bounded audit,
**not a legal certification or complete SBOM**. See
[toolchain P0 decisions](docs/P0_TOOLCHAIN_DECISIONS.md) and the
[unofficial prerelease](https://github.com/wakairo/NewLang_Compiler/releases/tag/llvm-23.1.3-newlang-sdk-linux-x64-v1)
for authorship, credits, limitations, and the disclosed Unicode-notice date
discrepancy.

For formatting without a compiler build, see [Formatter only](#formatter-only).
The ordinary five-way workflow still executes GCC, GCC Release, Clang, ASan,
UBSan, every registered CTest, and the unchanged `llvm.c_api`. An
independent `NEWLANG_FRONTEND_ONLY=ON` **NO LLVM / PARTIAL** lane remains
available for Production source/checker/C17 reference work during SDK
infrastructure incidents; it never replaces full backend/native proof.

### Debian 13 developer hosts

Use Debian's signed host prerequisites (the development linker names are
required; runtime libraries alone are insufficient):

```sh
sudo apt-get update
sudo apt-get install --no-install-recommends -y \
  gcc g++ make cmake python3 zstd \
  libstdc++6 zlib1g-dev libzstd-dev libncurses-dev libxml2-dev
python3 scripts/bootstrap.py
. .deps/activate.sh
```

Then use the build/test commands above in a **fresh** CMake build directory.
Debian now selects the same exact 23.1.3 asset as Ubuntu, with its own
host-specific prefix and unchanged SHA/size/extraction/marker validation.
The historical Debian **23.1.2** package lock/provenance is retained unchanged
and is no longer the default acquisition path. Its original HTTP404 failures
remain in [R656](https://github.com/wakairo/NewLang_Compiler/issues/656#issuecomment-6286600904)
and [P1517](https://github.com/wakairo/NewLang_Compiler/issues/1517#issuecomment-6971090011).

[T1521's isolated Debian 13.6 measurements](https://github.com/wakairo/NewLang_Compiler/issues/1521)
cover authenticated acquisition, loader/tool versions, the existing LLVM C
API static link/run, strict C17 Clang O0/O2, formatter and minimal ASan/UBSan.
The first `cannot find -lxml2` failure was preserved and resolved with
distribution-trusted developer packages; no manual linker alias is required.
These are finite toolchain measurements, **not** a Debian full compiler/CTest
or general ABI certification, and do not regrade P1517's unexecuted Clang tests.
Ubuntu remains the existing full CI lane. The
[LLVM-independent frontend route](#llvm-independent-frontend-build) remains
available when LLVM infrastructure validation is unnecessary.

## Formatter only

C/H formatting requires the repository checkout, Bash, Git, the host
utilities used by the scripts, and the **authenticated, version-checked
clang-format 23.1.3** executable. It does not require a NewLang compiler
build, CMake configuration or the LLVM C API smoke.

After a successful full bootstrap, `. .deps/activate.sh` selects the pinned
formatter. To use an existing verified executable without full bootstrap,
run from the repository root (replace the placeholder with its real path):

```sh
# Preconditions: provenance, fixed 23.1.3 version and host readiness
# have already been checked. This is not a download/installation recipe.
export CLANG_FORMAT="/absolute/path/to/verified/clang-format"
"$CLANG_FORMAT" --version
bash scripts/check-format.sh
```

The version display is not a substitute for authenticating the executable.
Both formatter scripts honor `CLANG_FORMAT`; otherwise they look for
`clang-format-23`. A binary's filename or a matching major version is not
enough. The check does not rewrite source files; on failure it may produce
a suggestion patch, which must be reviewed before applying. To deliberately
format tracked C/H files in place with the same selected executable:

```sh
bash scripts/format.sh
```

T's Debian13.6 result above establishes formatter-only operation of the
locked SDK tool and the tested script candidate, not full-SDK setup or
adoption of that candidate. See [T1141](https://github.com/wakairo/NewLang_Compiler/issues/1141)
for the ignored-input suggestion issue and its separately reviewed fix.
A general non-Ubuntu formatter acquisition procedure is not documented
here; no new download, OS-spoofing or verification-bypass recipe is implied.

## Other validated configurations

These are LLVM-enabled configurations: complete the full SDK setup and
activate it first. See the linked FULL workflow for the exact CI flags and
runner configuration; these commands do not validate a new host platform.

```sh
. .deps/activate.sh
CC=clang-23 cmake --fresh -S . -B build-clang -DCMAKE_BUILD_TYPE=Debug
cmake --build build-clang --parallel 2
ctest --test-dir build-clang --output-on-failure

CC=clang-23 cmake --fresh -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DNEWLANG_SANITIZER=address
cmake --build build-asan --parallel 2
ctest --test-dir build-asan --output-on-failure

CC=clang-23 cmake --fresh -S . -B build-ubsan -DCMAKE_BUILD_TYPE=Debug -DNEWLANG_SANITIZER=undefined
cmake --build build-ubsan --parallel 2
ctest --test-dir build-ubsan --output-on-failure
```

The historical P0–P14 inventory of **95 CTests** has expanded. The adopted-roadmap snapshot ran **263 CTests per job**; at exact merged PR420 main `6fc8ba26d34a2e2aff0aed92512859ecf40bd0a5`, all five jobs ran **265 tests per job**. Use `ctest --test-dir build-gcc -N`
to inspect the exact inventory of your checkout. The following is a historical
summary of the included source and lexer module unit
tests, six parser unit groups, file-source -> lexer/parser integration,
six P3 semantic unit groups and source -> parser -> checker integration,
ten raw-storage unit groups and the raw -> typed -> raw -> deallocate cycle,
six P5 source-slice unit groups and source -> checked lifetime/aggregate integration,
seven P6 sum-slice unit groups and source -> checked match integration,
five P7 ref-join unit groups and PW1–PW5 source -> checked integration,
four P8 body-registration/exit/ownership/rollback unit groups and body-sensitive direct-call integration,
a targeted R4-01 argument-compatibility regression,
six P9 return syntax/transfer/exit/failure/effects/availability unit groups and Result-like decoder integration,
three P10 unit-name admission/builtin/failure groups,
seven P11 declaration/visibility/body/failure/precision/resource groups,
four P12 structural-name ingress/header/member/failure groups (including if/else),
nine P13 bool/if grammar/outcome/identity/ref/effect/nesting/failure/resource groups,
forty P14 isolated loop source/control/header/join/ownership/OOM workloads,
diagnostic unit checks, five CLI option/help cases (each invoked twice), one
North Star V0 Checked-C source/check/emission/host-execution integration test,
valid LLVM C API module/IR, artifact integrity, and frozen-oracle smoke. ASan includes leak detection; UBSan stops on the first
failure. Imported LLVM binaries are not rebuilt with sanitizers; our C targets
are instrumented. Required checks are these configurations plus GCC Release/NDEBUG and PR CI
(see [P10 report](docs/P10_UNIT_NAME_RESERVATION_REPORT.md)).
The historical 466-test oracle suite and formal proofs are optional evidence;
P0 does not claim to reproduce them in C.

## CLI contract

`--version` prints `newlangc 0.1.0 (P0 bootstrap)`. `--help` (also no arguments)
prints usage; both exit 0. Invalid options / argument counts exit 2.

`newlangc --check SOURCE` runs the same production parser, function-unit
registration and semantic checking of the ordinary `main()` entry, then
destroys the source-generated checked-owned fragment without invoking codegen.
Success exits 0 with zero stdout/stderr bytes. Source I/O failures exit 1;
parser and semantic failures retain their diagnostics and exit 3. A missing
entry is a semantic failure. Backend-unsupported but semantically valid source
can pass `--check`; this does **not** establish C17, LLVM or native support.

For a source path, the bounded CLI path reads the actual source, parses the
source function unit, registers/checks it with the production semantic
checker, then checks an ordinary zero-argument `main()` call selected only
by the driver. Only after these checks does `newlangc SOURCE` emit bounded
C17 reference code to stdout, including the
[initial Some fixture](#initial-some-first-user-quickstart-no-llvm).
Semantic rejection emits no C bytes. Checked programs beyond the finite
emitter profiles report `V1-BACKEND-UNSUPPORTED` and exit 4.

The Checked-C path is a bounded bootstrap/reference execution vehicle
for selected V0/V1/AVS, local-root and Node profiles; it is not a general
C backend and does not replace LLVM as the planned primary backend.

### LLVM-independent frontend build

Use this route to develop/build the compiler and run its existing bounded
C17 reference tests without installing LLVM. From the repository root,
with the [build requirements](#requirements-and-verified-environments)
already satisfied, use a fresh build directory. The example uses `gcc-14`;
select the intended installed GNU/Clang C compiler via `CC`.
P's Debian13 report and the Ubuntu PARTIAL CI are distinct evidence for
their recorded configurations, not a guarantee for every Linux host:

```sh
CC=gcc-14 cmake -S . -B build-frontend -DCMAKE_BUILD_TYPE=Debug \
  -DNEWLANG_FRONTEND_ONLY=ON
cmake --build build-frontend --parallel 2
ctest --test-dir build-frontend --output-on-failure
./build-frontend/newlangc --check tests/fixtures/node_join_same_locator.nl
```

These commands do not invoke bootstrap or fetch LLVM. The explicit option
skips LLVM discovery/import and only the `llvm.c_api` smoke test. All other
tests, including source/checker, negative semantics, OOM/rollback, public
validators and existing C17/native reference tests, remain enabled: that C17
emitter has no LLVM dependency and its ordinary CLI behavior is preserved.
`--check` is available in both builds; existing help/version output is unchanged.

The option defaults **OFF**. The default LLVM-enabled build requires
exact curated LLVM **23.1.3** from the verified SDK prefix, and the normal
five-configuration CI uses that default. Its automatic bootstrap's Ubuntu
restriction is separate from the frontend build requirements. Frontend-only results
are separately scoped partial validation and cannot replace the full gate or
justify merging new backend safety features. No native or Product PASS follows
from checking source alone.

Product/value strategy is recorded in
[`docs/NewLang_Product_Value_Strategy.md`](docs/NewLang_Product_Value_Strategy.md),
the current North Star contract in
[`docs/NewLang_North_Star_Product_Validation.md`](docs/NewLang_North_Star_Product_Validation.md),
and long-horizon C-replacement coverage in
[`docs/NewLang_C_Replacement_Coverage_Map.md`](docs/NewLang_C_Replacement_Coverage_Map.md).

See the [Pank Value Ledger (Japanese)](docs/Pank_Value_Ledger.md) for measured examples, evidence, and coverage limits.

The adopted, non-normative [evidence inventory and development roadmap](docs/NewLang_Development_Roadmap.md)
separates current source/checker/native capabilities from product and research investment gates.

The normal integration test compiles emitted C17
with the configured host C compiler and executes the resulting native program.


### First runnable source-to-C17 program on current main

After completing the `build-gcc` setup above, the following **real NewLang source**
uses the merged ordinary `u8` argument/result path, including **one
helper-to-helper call**. This source is the exact `nested9.nl` witness from
merged [PR420](https://github.com/wakairo/NewLang_Compiler/pull/420).
The compiler writes generated C17 to stdout:

```sh
cat > first-call.nl <<'NEWLANG'
fn echo(x:u8)->u8{x}
fn relay(y:u8)->u8{echo(y)}
fn main()->unit{
    let a=relay(u8(9));
    let b=relay(a);
    b;
    unit
}
NEWLANG
./build-gcc/newlangc first-call.nl > first-call.c
gcc-14 -std=c17 -Wall -Wextra -Wpedantic -Werror first-call.c -o first-call
./first-call
echo $?
ctest --test-dir build-gcc -R '^p2567_values\.integration$' --output-on-failure
```

`echo $?` should print `0` on successful native execution. This is a **toolchain
smoke test**, not an observable guest `u8` output: `main` returns `unit`, and
this bounded emitter does not introduce guest I/O or an exit-value ABI.
The [values test](tests/p2567/values.py) prints the arguments and the results of
nested and direct calls from a copy of the emitted C.

Accepted source constructs beyond this finite emitter profile still
fail closed with `V1-BACKEND-UNSUPPORTED` rather than silently producing C.
Zero-argument ordinary `u8` helpers also reuse that bounded Copy-body/return
path in the default CLI; [two independent field-write examples and tests](tests/p685/README.md)
cover literal/copy-local tails and explicit returns. The actual helper return
feeds the existing scoped field write. CLI entry remains `main()->unit`, with
exit0 and no guest numeric stdout; richer IF/effect bodies and general ABI
are outside this slice.

Two parameters, scoped-ref parameters, and richer callee bodies are not
covered by this example; the merged two-normal-arm `Node` checker admits
certain state-changing matches through checked-owned evidence but **cannot
emit C17 for the newly changed match**. See the
[adopted capability roadmap](docs/NewLang_Development_Roadmap.md) for the
separate SOURCE / CHECK / OWNED / C17 / NATIVE boundaries.

V1 adds only the positive-decimal `u8(DIGITS)` path and immutable u8 locals/use:

```newlang
fn main() -> unit {
    let x = u8(7);
    x;
    unit
}
```

The NewLang checker validates the mathematical value against 0..255 and stores
core u8/value evidence. Checked-C emits that checked value, never reparses the
literal. `u8(256)` and bare `7` reject before emission. `u8(-1)` remains
**Deferred / unchanged**, outside the V1 acceptance claim. No numeric semantics,
other integer families or C representation guarantees are added.
See [V1 contract](docs/NORTH_STAR_V1_TYPED_SCALAR_CONTRACT.md) and
[V1 report](docs/NORTH_STAR_V1_TYPED_SCALAR_REPORT.md).

The merged [PR404](https://github.com/wakairo/NewLang_Compiler/pull/404) implementation also lowers ordinary body-backed `fn echo(x:u8)->u8{x}`
with one runtime Copy u8 formal and one Copy u8 result. Repeated direct calls
and receiving/forwarding a result through a local use typed C17 carriers.
The finite callee body supports scalar Copy locals and a scalar tail/direct
return. Merged [PR420](https://github.com/wakairo/NewLang_Compiler/pull/420)
also supports **one authenticated nested `u8 -> u8` tail call** (relay + leaf).
A second nested level, two arguments, ref/nonCopy signatures, nested call
arguments, and general call graphs remain unsupported in this emitter.
This merged main implementation does not incorporate the unmerged G0/G1 branches;
zero-argument u8 returns retain the original unsupported backend boundary.
See [P399 evidence and limits](docs/P399_U8_COPY_CALL.md).

AVS adds one optional leading source declaration with exactly two core-u8 fields:

```newlang
struct Pair { left: u8, right: u8, }
fn main() -> unit {
    let p = Pair { left: u8(7), right: u8(9), };
    let Pair { left, right } = p;
    left;
    right;
    unit
}
```

This is the bounded D2 profile authorized by Issue #105, not general aggregate
declaration grammar. The existing checker registers the nominal shape, derives
Copy/Discardable and checks complete named-field construction/whole destructuring.
Checked nominal IDs, field indices and scalar values drive synthetic C struct
representation; source names and native layout do not become C ABI guarantees.
Only one leading declaration in one source unit is supported. Richer declaration
profiles and accepted constructs outside the emitter remain explicitly unsupported.
See [AVS contract](docs/NORTH_STAR_AVS_CONTRACT.md) and
[AVS report](docs/NORTH_STAR_AVS_REPORT.md).

The fixed-field gate uses Draft 17.22's one-level `p@left` /
`p@right` Copy reads on a direct source `Pair` local and an ordinary scoped
`loan_write(p@left){|w|replace(w,u8(11))}`. The checker tracks non-owning fixed
subplaces, refreshes target/parent current facts, and preserves the sibling.
Checked-C emits actual member reads/write and captures the old result before
mutation. Unknown dependencies and unsupported profiles stop explicitly.
See the [fixed-field contract](docs/FIXED_FIELD_PRODUCT_GATE_CONTRACT.md) and
[report](docs/FIXED_FIELD_PRODUCT_GATE_REPORT.md).

## Layout and review

Draft 17.21 catch-up adds one bounded recursive declaration category:
`struct Node { next: Option<ptr<Node>>, payload: u8 }` (names are not built-ins).
The checker creates a private incomplete nominal header, resolves the exact
Option/ptr link, rejects unbroken value-containment cycles and completes the same
identity once before checking bodies. None-link construction is semantically
accepted. Draft 17.23's semantic catch-up accepts the completed nominal's
declared link via `local@link`, its scoped ordinary write loan, and Node lexical-root
read / persistent-ptr read reacquisition. Payload/general fields and allocation
remain outside this profile. The bounded two-lexical-root Checked-C gate emits
real local Node addresses, tagged Option copies/replacements, and runtime
Some/None selection with checked read reacquisition. Its separate read-only
native observer asserts pointer identity, old packages and sibling preservation;
this is an intermediate product gate, not a general recursive backend or
North Star PASS. See the [native topology contract](docs/DRAFT_17_23_NODE_EXECUTABLE_CONTRACT.md)
and [report](docs/DRAFT_17_23_NODE_EXECUTABLE_REPORT.md).
The actual-source witness and rule/evidence mapping are in
[the Node link report](docs/DRAFT_17_23_NODE_LINK_SEMANTIC_REPORT.md).
See the [contract](docs/DRAFT_17_21_PRODUCTION_CONTRACT.md) and
[report](docs/DRAFT_17_21_PRODUCTION_REPORT.md).

The bounded Draft17.30 five-root/three-field **pre-detach** Checked-C adapter
emits the complete `tests/fixtures/five_root_three_field.nl` source through
the existing owned certificate revalidator. Native tests exercise all six
allocation worlds, actual heap links and explicit matched cleanup with an
independent read-only observer. See the
[contract](docs/FIVE_ROOT_NATIVE_C17_CONTRACT.md) and
[measured report](docs/FIVE_ROOT_NATIVE_C17_REPORT.md). This gate does not
implement B detach/adoption or claim cJSON product PASS.

Draft 17.22 separates bounded field `local@field` and closed-sum
`SumType::Variant` / `SumType::Variant(expr)` syntax. The two colons must be
adjacent. Exact recursive Option constructors use `Option<ptr<Node>>::None`
or `::Some(p)`; other generic forms remain outside the frontend profile.
Legacy dot routes and receiver/member calls are rejected without fallback.
Existing field/sum semantics and Checked-C evidence are preserved. See the
[migration contract](docs/DRAFT_17_22_SOURCE_PUNCTUATION_CONTRACT.md) and
[report](docs/DRAFT_17_22_SOURCE_PUNCTUATION_REPORT.md).

- `include/newlang/diagnostic.h`, `src/`: small borrowed-data diagnostic API and CLI.
- `include/newlang/{source,token,lexer}.h`, `src/{source,lexer}.c`: immutable
  owned source bytes/name, checked half-open spans, non-owning atom tokens and
  allocation-free streaming lexer. Structural ordinary-name admission is separate from word tokenization; broader comment/encoding rules remain bounded.
- `include/newlang/{syntax,parser}.h`, `src/{syntax,parser}.c`: owned immutable
  syntax trees borrowing source, one-token lookahead, checked failure cleanup,
  structured first diagnostics, four P2 fragment entries and the Draft 17.9 P5
  source-fragment entry for blocks/receiving/registered aggregate forms plus the
  Draft 17.10 constructor/match forms, Draft 17.13 fn-only function-unit entry and Draft 17.15 exact if. Loan
  bodies retain balanced byte regions; their contents are not parsed.
- `include/newlang/{semantic,checked}.h`, `src/{semantic,semantic_check,sum,checked}.c`:
  owning fixture context, canonical types/packages/places/scopes, transactional
  checker, bounded complete ref-result alternatives, conditional occurrence ownership and immutable checked fragments
  (including owned hypothetical arm snapshots); no LLVM linkage or syntax pointers.
- `src/function_body.c`: owned registered-body plans and function-exit dependency checking.
  Host registration supplies named exact signatures and existing lexical-block bodies;
  body-backed direct calls preserve actual alias/dependency relations and tail package identity.
  Source declaration units reuse those plans. Ordinary ref results, core-authority signatures and recursion through owners or pointers remain limited.
- `include/newlang/raw_storage.h`, `src/raw_storage.c`: programmatic successful
  allocation/claim transitions, scalar byte observations and owned raw interval
  summaries. Compiler metadata only; no platform allocator or runtime bitmap.
- `tests/unit/`, `tests/integration/`: C unit / LLVM checks and CLI/artifact tests.
- `oracle/`, `tests/oracle/`: untouched M7.5 archive, identity, and isolated adapter.
- `scripts/`: reproducible bootstrap, dependency lock, formatter/fmt-check helpers.
- `.github/workflows/compiler-ci.yml`: PR-triggered GCC Debug/Release, Clang, ASan, UBSan validation plus
  pinned clang-format checking.
- `docs/NewLang_Aware_C_Guidelines.md`: production C implementation discipline.
- `docs/NewLang_Compiler_Testing_Strategy.md`: unit/integration/oracle/end-to-end test policy.
- `docs/NewLang_Compiler_Review_Guidelines.md`: shared review contract.
- `docs/PRE_P1_SOURCE_INPUT_AND_LOCATION_CONTRACT.md`: preserved-byte and canonical source-span
  foundation.
- `docs/PRE_P1_FOUNDATION_DECISIONS.md`: pre-P1 decisions and explicit deferrals.
- `docs/P1_LEXICAL_CONTRACT_AUDIT.md`: fixed/subset/deferred distinctions and
  lexical spec holes; the scanner subset is not normative NewLang grammar.
- `docs/P1_SOURCE_LEXICAL_FRONTEND_REPORT.md`: contracts, test evidence, findings
  and P2 readiness/adjudication requirements.
- `docs/P2_MINIMAL_SYNTAX_CONTRACT.md`: pre-implementation grammar audit,
  lexical/contextual-word profile, coverage/error distinctions and limits.
- `docs/P2_MINIMAL_SYNTAX_FRONTEND_REPORT.md`: ownership, tests and P3 handoff.
- `docs/P3_SEMANTIC_SLICE_CONTRACT.md`: authority audit, scoped reborrow rule,
  ownership/transaction contracts and conservative limits.
- `docs/P3_FIRST_SEMANTIC_VERTICAL_SLICE_REPORT.md`: operation/loan matrices,
  proved/unproved boundary, tests and P3 review handoff.
- `docs/P4_RAW_STORAGE_SEMANTIC_SLICE_CONTRACT.md`: backing identity, conservation,
  definedness/access, ownership/failure contracts and bounded deferrals.
- `docs/P4_RAW_STORAGE_SEMANTIC_SLICE_REPORT.md`: coverage, validation, findings
  and P4 review handoff.
- `docs/P5_SOURCE_FRONTEND_SLICE_CONTRACT.md`: Draft 17.9 selected source profile,
  receiving/block/aggregate ownership, transaction contracts and limits.
- `docs/P5_SOURCE_FRONTEND_SLICE_REPORT.md`: module inventory, tests and review handoff.
- `docs/P7_REF_VALUED_MATCH_RESULT_JOIN_CONTRACT.md`: public rebasing, complete ref alternatives,
  downstream uses, ownership/rollback and precision boundaries.
- `docs/P7_REF_VALUED_MATCH_RESULT_JOIN_REPORT.md`: PW1–PW5, destructive tests and P7 review handoff.
- `docs/P8_REGISTERED_FUNCTION_BODY_SLICE_CONTRACT.md`: registered body profile, formal/actual
  checking, alias/exit invariants and durable ownership/rollback contracts.
- `docs/P8_REGISTERED_FUNCTION_BODY_SLICE_REPORT.md`: W1–W4 disposition, tests, limits and review handoff.
- `docs/P9_EXPLICIT_RETURN_SLICE_CONTRACT.md`: terminating block items, function exit, bounded match flow, ownership and source limits.
- `docs/P9_EXPLICIT_RETURN_SLICE_REPORT.md`: Phase A, W1/W2, destructive/rollback tests and exact-head review handoff.
- `docs/P13_IF_SOURCE_SEMANTIC_SLICE_CONTRACT.md`: finite if outcome/identity/dependency, durable ownership and precision contract.
- `docs/P13_IF_SOURCE_SEMANTIC_SLICE_REPORT.md`: Phase A, W1–W17, rollback/OOM, validation and review handoff.
- `docs/P12_STRUCTURAL_NAME_RESERVATION_REPORT.md`: admission audit/classification, parser ordering, namespace regression and rollback/OOM evidence.
- `docs/P11_FUNCTION_DECLARATION_SOURCE_CONTRACT.md`: bounded source/unit API and durable body ownership/precision contracts.
- `docs/P11_FUNCTION_DECLARATION_SOURCE_REPORT.md`: Phase A, break-test evidence and review handoff.
- `docs/P10_UNIT_NAME_RESERVATION_REPORT.md`: name-admission audit/rule, builtin/member preservation, rollback/OOM and review evidence.
- `docs/R4_01_ARGUMENT_COMPATIBILITY_FIX_REPORT.md`: shared exclusive/ordinary argument fix,
  canonical test corrections and targeted validation.
- `docs/`: historical [P0 toolchain decisions](docs/P0_TOOLCHAIN_DECISIONS.md),
  [P0 architecture](docs/P0_ARCHITECTURE.md), and [P0 report](docs/P0_REPORT.md).

There is still no full-program parser or semantic checker, typed MIR, LLVM lowering,
optimization framework, broad FFI, concurrency, separate compilation,
self-hosting, public token/AST-dump mode, or a full-program frontend. The module slice supports canonical receiving/block/aggregate forms, registered closed-sum constructor/match, bounded dependency-aware ref results and registered body calls with P9 explicit-return lexical blocks. Only the fn-only declaration-unit profile is supported; broader frontend forms remain unsupported. The CLI **does** emit bounded C17 for selected checked programs via `newlangc SOURCE` (see [CLI contract](#cli-contract) and [initial Some quickstart](#initial-some-first-user-quickstart-no-llvm)); general/full-program CLI code generation remains unsupported.

## Local-root ptr/ref product gate

The Draft 17.18 Provisional read-only profile now checks real lexical loan bodies:

```newlang
fn main() -> unit {
    let x = u8(7);
    let p = loan_read(x) { |r| ptr_from_ref(r) };
    loan_read_ptr(p) { |r2| ptr_from_ref(r2); unit };
    unit
}
```

The ptr package is received after the first loan ends. Reacquisition requires
provenance matching the still-live source local incarnation and its implicit
stability authority; a ptr token alone provides no access authority. Returning
the scoped ref rejects with `P8-EXIT-DEPENDENCY`; reacquiring after the local
ends rejects with `P3-STALE-POINTER`. Both reject before C emission.

Only simple-name u8 local roots and local `ptr<u8>` receiving/use enter this
Checked-C gate. Ordinary local names remain admissible; language-wide policy
for same-spelling declarations/calls remains Provisional. Profile-external
loans and richer accepted checked results remain explicitly unsupported.
C addresses are execution representation, never the semantic safety oracle.
See [gate contract](docs/NORTH_STAR_LOCAL_ROOT_CONTRACT.md) and
[gate evidence](docs/NORTH_STAR_LOCAL_ROOT_REPORT.md). Field mutation, raw storage,
recursive Node, cJSON and later slices are not enabled by this gate.
