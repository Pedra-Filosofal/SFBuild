# SF Build

A single-header C11 build library for reproducible builds with evidence-based reuse.

Most build systems decide what to rebuild from file timestamps. SF Build decides from content fingerprints, physical observation, and explicit contracts — and keeps enough evidence to verify the result.

Current version: `0.15.11-geometric`.

---

## Why

If content changes and `mtime` is preserved, timestamp-based tools silently produce the wrong binary. SF Build doesn't.

In a benchmark against CMake+Ninja, Ninja, Nob, and GNU Make on Windows 10 (4 CPUs, GCC 16.2.0):

- 405 measurements · 3 rounds
- 12 incorrect outputs — all in the same scenario (`same_mtime`), all in the four other tools, all 3 rounds
- SF Build: correct on all 405

If your build is incremental and correctness matters, that is the difference between "it usually works" and "it works when the timestamps lie."

---

## Quick start

```c
#define SF_BUILD_IMPLEMENTATION
#include "sf_build.h"

static SF_Project project(void) {
    return (SF_Project){
        .sources = "src",
        .output  = "app",
        .flags   = SF_ARGS("-O2", "-Wall"),
    };
}

int main(int argc, char **argv) {
    return sf_main(argc, argv, project());
}
```

Compile the recipe as C11. The header is self-contained — no other files needed.

```
./recipe build
./recipe run -- arg1 arg2
./recipe verify
./recipe plan
./recipe inspect -- graph
```

---

## What it does

- **Content-addressed reuse** — rebuild decisions from content fingerprints (BLAKE2b-256) plus physical observation (including `ctime`), not `mtime`.
- **Atomic persistence** — checkpoints and products staged and published by rename. A failed run never leaves a partial artifact in place. Checksums are validated before any candidate enters memory.
- **Verification** — `verify` forces two builds and compares exact product bytes.
- **Distributed execution** — workers over SSH sharing a workspace, per-task tickets and a durable guard so a lost connection can't silently corrupt state.
- **Local artifact cache** — opt-in content-addressed cache for deterministic, byte-only outputs.
- **Structural inspection without executing** — targets, graph, consumers, impact, orphans; levels, critical path, duplicate candidates.
- **Plan and provenance views** — what would execute, why, and what historical evidence backs a reuse decision.
- **Watch mode** — poll maintenance, run a callback between rounds.
- **Built-in C project recipe** — `sf_project` handles sources, objects, flags, link, and profiles (`debug`, `release`, `size`, `sanitize`).
- **Self-rebuild** — the recipe rebuilds itself when its sources change, then re-executes.

---

## Command line

`sf_project_main` provides:

```
build       clean       rebuild     run         info
targets     graph       consumers   impact      orphans
compdb      plan        parallel    redundant   provenance
verify      watch       distributed
```

Options include:

```
-jN / --jobs=N            maximum parallel processes
-q / --quiet              suppress normal messages
-v / --verbose            show command arguments
--profile=NAME            default | debug | release | size | sanitize
--stats                   phase timings and operation counters
--explain                 reasons for admitted/reused tasks
--json=FILE               JSON Lines event log (outside sources/products)
--cache-objects           opt into deterministic byte-only C object cache
--interval-ms=N           watch poll interval (default 500 ms)
--rounds=N                optional finite watch rounds
--color=auto|always|never
```

Queries (`targets`, `graph`, `consumers`, `impact`, `orphans`, `compdb`, `plan`, `parallel`, `redundant`, `provenance`) do not execute commands.

---

## Benchmark

405 measurements · 3 rounds · 12 incorrect outputs · Windows 10, 4 CPUs, GCC 16.2.0 (MinGW-W64). Medians per scenario.

### Correctness

Every one of the 12 incorrect outputs is the same scenario — `same_mtime` (content changed, timestamp preserved) — in every round, in the four other tools:

| Tool | `same_mtime` |
|---|---|
| **SF Build** | correct (5212) |
| Ninja | wrong (5211), all 3 rounds |
| Nob | wrong (5211), all 3 rounds |
| CMake + Ninja | wrong (5211), all 3 rounds |
| GNU Make | wrong (5211), all 3 rounds |

SF Build: `valid=1` on all 405 measurements.

### Time — build clean, 4 workers (ms)

| Units | SF | Ninja | Nob | CMake+Ninja | Make |
|---|---|---|---|---|---|
| 8 | 1224 | **1135** | 1189 | 1675 | 1496 |
| 100 | 12147 | 12505 | 15941 | 16954 | **12014** |
| 500 | 86381 | **75827** | 76276 | 78321 | 77262 |
| 1000 | **124335** | 144859 | 143596 | 127420 | 125717 |

### Time — no changes (ms)

| Units | SF | Ninja | Nob | CMake+Ninja | Make |
|---|---|---|---|---|---|
| 8 | 29 | 40 | **19** | 203 | 155 |
| 100 | **51** | 52 | 92 | 510 | 1127 |
| 500 | 198 | **61** | 214 | 192 | 4389 |
| 1000 | 335 | **64** | 287 | 161 | 7856 |

### Time — incremental, 100 units (ms)

| Scenario | SF | Ninja | Nob | CMake+Ninja | Make |
|---|---|---|---|---|---|
| edit 1% | 789 | 723 | **592** | 657 | 1216 |
| edit 10% | **1214** | 1875 | 1911 | 1339 | 2715 |
| edit 50% | 6073 | 8541 | 6194 | **5654** | 6357 |
| edit 100% | 18259 | 12614 | 14359 | **11314** | 17924 |
| touch | **267** | 528 | 601 | 609 | 1239 |
| delete object | **292** | 508 | 628 | 624 | 1478 |
| same_mtime | **546** | — | — | — | — |

### Peak memory — no changes (MiB)

| Units | SF | Ninja | Nob | CMake+Ninja | Make |
|---|---|---|---|---|---|
| 8 | **0.79** | 1.62 | 8.74 | 6.50 | 1.44 |
| 100 | **0.89** | 1.69 | 8.72 | 6.70 | 2.36 |
| 500 | **1.63** | 2.15 | 8.72 | 7.84 | 5.18 |
| 1000 | **2.36** | 2.84 | 8.73 | 9.32 | 8.72 |

### Where SF pays

- **noop at scale**: 198 ms / 335 ms at 500 / 1000 units vs Ninja 61 / 64. That is the price of content fingerprinting.
- **Preparation on clean builds**: SF 7–11 s; Ninja and Make 0.
- **Full rebuild (edit 100%)**: SF 18.3 s vs CMake+Ninja 11.3 s.

### Where SF wins

- `touch`, `delete_object`, and any change that leaves content identical
- `edit 10%` and the incremental path around it
- peak memory across all no-op and incremental scenarios
- the only correct output when timestamps lie

### Environment

```
OS:        Windows 10 (10.0.19045)
CPUs:      4
GCC:       gcc 16.2.0 (MinGW-W64, ucrt, posix, SEH)
Ninja:     1.13.2
CMake:     4.4.4
Make:      GNU Make 4.4.1
```

All numbers are medians over 3 rounds.

---

## What you need to guarantee

SF Build asks for explicit premises and documents them rather than hiding them. For the guarantees to hold:

- **Trusted, stable paths** — no aliases, no symlinks in the source namespace.
- **Stable toolchain and environment** during a build.
- **Temporal assumptions**, if you declare them — you assert what the build system is not checking (`SF_Temporal.assumptions`).
- **Stable context** between verify's two rounds.
- **Explicit byte inputs** — anything the build depends on that isn't a declared producer must be declared.

The model guarantees conditionally on these premises. It doesn't try to prove what it can't see — and the premises are in the header.

---

## What it is not

By scope, not by limit:

- not a declarative build language (the recipe is C)
- no dependency manager (`o.bytes` + paths)
- no managed toolchains or declarative cross-compile
- no test model (a test is a step)
- no install / export / IDE project generation
- no ecosystem

It competes with CMake+Ninja as the **executor**: given a graph, run correctly, with evidence. In daily use (incremental, clean, memory), it wins or ties in most scenarios. It pays for content fingerprinting on `noop` at scale — that is the cost of correctness when timestamps lie.

---

## Platform

Linux/POSIX and Windows. C11.

Allocation failure is fatal with a diagnostic and `EXIT_FAILURE`. No rollback is promised on memory exhaustion.

---

## Structure

The header has a section index at the top. The separation is explicit:

- **Semantic core** — the protocol: observation, reuse decision, maintenance transition with terminal acceptance. Independent of build.
- **Domain realization** — filesystem, processes, persistence, cache, scheduling, distributed, acceptance.
- **Services** — clean, inspection, analysis, plan/build, verify, watch, projects, self-rebuild, CLI.

The core does not establish dependency completeness, filesystem stability, digest soundness, process effects, locking, scheduling, or persistence. Each domain section does, and documents its contract at the point of use.

---

## API surface

`SF_Options` controls the build/investigation route. Fields are grouped by concern:

| Group | Fields | Purpose |
|---|---|---|
| Evidence | `bytes`, `nbytes`, `transport_bytes` | Declared byte inputs and cross-session transport |
| Policy | `local`, `temporal`, `cache` | Per-incidence hypotheses, temporal premises, artifact cache |
| Scope | `targets`, `ntargets`, `plan` | Demand restriction and read-only plan |
| Execution | `executor`, `distributed` | Custom executor or SSH worker pool (mutually exclusive) |
| Provenance | `provenance`, `provenance_user` | Historical evidence visitor (read-only) |

Structural inspection uses dedicated entry points (`sf_inspect_current`, `sf_inspect_impact_bounds`) and is not mixed into `SF_Options`.

---

## License

To be determined.
