/* SF Build — single-header C11 library (Linux/POSIX; experimental Windows backend).
 * Define SF_BUILD_IMPLEMENTATION in exactly one translation unit, before
 * including this header and before other system headers. In all other
 * translation units just include the header normally.
 * See public contracts below. No other library files are required.
 * Quick start: define SF_BUILD_IMPLEMENTATION, include "sf_build.h",
 * and call sf_project() from your build recipe.
 * Compile the recipe as C11. The general route defaults to a fixed build epoch.
 * Allocation failure is fatal: an explicit diagnostic and EXIT_FAILURE.
 * No unwinding or rollback is promised on exhaustion of memory.
 */
/*
 * CONTENTS — search the section identifiers below.
 * Public declarations and implementation retain their separate guards.
 *
 * 1A. Semantic core: public interface
 * A. Public API: build profiles
 * 1B. Semantic core: protocol implementation
 * 2.1 — Hashing: BLAKE2b-256
 * 2.1b — Operational prerequisites: platform and diagnostics
 * 2.2 — Memory and owned storage
 * 2.3 — Time
 * 2.4 — Processes: native spawn, redirection and wait
 * 2.5 — Communication: local pipes and process networks
 * 2.5b — SSH command encoding
 * 2.6 — Filesystem: native backends
 * 2.6b — Filesystem observations
 * 2.6c — Filesystem paths and traversal
 * 2.7 — Locking
 * 2.8a — Checked byte transfer and evidence encoding
 * 2.8b — Persistence I/O
 * 2.8c — Domain persistence field encoding (boundary)
 * 2.9 — Environment, working directory and tool lookup
 * 2.10 — Filesystem services and context (domain-facing)
 * 3.1 — Domain realization: residual storage and ownership
 * 3.2 — Domain realization: temporal investigation
 * 3.3 — Domain realization: source observation and context (S, R)
 * 3.4 — Domain realization: admissibility and residual identities (I, R)
 * 3.5 — Domain realization: historical reuse relation (Q)
 * 3.6 — Domain transformation: preparation and result observation (P)
 * 4.1 — Dependency geometry
 * 4.2 — Historical and temporal investigation
 * 4.3 — Checkpoints and session scope
 * 4.4 — Artifact cache
 * 4.5 — Distributed execution
 * 4.6 — Scheduling and result collection
 * 4.7 — Acceptance: composed stability and completeness (Q, I)
 * 5.1 — Services: clean
 * 5.2 — Services: inspection and structural analysis
 * 5.3 — Services: plan and build orchestration
 * 5.4 — Services: verification
 * 5.5 — Services: watch
 * 5.6 — Services: derived recipes and projects
 * 5.7 — Services: self-rebuild
 * 5.8 — Services: CLI
 */

#if defined(SF_BUILD_IMPLEMENTATION) && !defined(_XOPEN_SOURCE)
#define _XOPEN_SOURCE 700
#endif
#ifndef SF_BUILD_H_INCLUDED
#define SF_BUILD_H_INCLUDED

/* === 1A. Semantic core: public interface ===
 * The core offers observation, a reuse decision, and one maintenance
 * transition with terminal acceptance. Its realization is section 1B,
 * immediately inside the implementation guard. It is domain independent.
 *
 * Required operations (provided by the caller):
 * S: borrowed contextual origin; R: observe S and produce a residual.
 * I: evaluate a contract on a residual; Q: evaluate a relation on two.
 * P: perform the effective transformation of S; release: dispose of an
 * owned residual, including a non-null partial residual on failure.
 * Callbacks and output pointer must be valid; previous is borrowed.
 *
 * SF_INPUTS: admissibility of the current inputs for transformation.
 * SF_COMPLETE: completeness of the observed result.
 * SF_REUSE: current residual, previous residual (in that order).
 * SF_STABLE: pre-transformation residual, post-transformation residual.
 * The realization defines these predicates and must justify their soundness.
 * The core does not establish dependency completeness, filesystem stability,
 * digest soundness, process effects, locking, scheduling or persistence.
 */
#include <stdbool.h>
typedef enum { SF_INPUTS, SF_COMPLETE } SF_Contract;
typedef enum { SF_STABLE, SF_REUSE } SF_Relation;
typedef enum { SF_ERROR = -1, SF_REUSED = 0, SF_EXECUTED = 1, SF_PENDING = 2 } SF_Result;
/* S: contextual origin; R: observation/representation; I: contracts;
Q: relations over residuals; P: effective transformation. */
typedef struct {
    void *S;
    bool (*R)(void *S, void **residual);
    bool (*I)(const void *, SF_Contract);
    bool (*Q)(const void *, const void *, SF_Relation);
    bool (*P)(void *S);
    void (*release)(void *);
} SF;
/* Query never calls P: returns REUSED or PENDING with an owned residual.
 * Maintain returns REUSED or EXECUTED with an owned residual on success.
 * Both set the output to NULL on ERROR; the caller releases successful
 * residuals using the supplied release operation. No rollback is promised.
 */
SF_Result sf_query(const SF *, const void *previous, void **next_residual);
SF_Result sf_maintain(const SF *, const void *previous, void **next_residual);

/* === A. Public API: build profiles === */
#include <stddef.h>
#include <stdint.h>
/* Direct argv execution (NULL terminated, no implicit shell). Redirections
   use file paths. A process is an owned, initially zero token; wait/poll
   consumes it on completion. Do not copy a live token or reap it elsewhere.
   Single-threaded recipe API; poll sets done=false while running and leaves
   exit_code unchanged. POSIX signals map to 128+signal. */
typedef struct {
    char *const *argv;
    const char *in, *out, *err;
    bool append_out, append_err, stderr_to_stdout;
} SF_Command;
typedef struct {
    uintptr_t handle;
} SF_Process;
bool sf_process_start(const SF_Command *, SF_Process *);
bool sf_process_wait(SF_Process *, int *exit_code);
bool sf_process_poll(SF_Process *, bool *done, int *exit_code);
bool sf_run(const SF_Command *);
/* true only on exit 0 */
bool sf_pipeline(const SF_Command *, size_t n);
/* all stages must exit 0 */
/* Build filesystem/context operations. Returned strings and lists are owned
   by the caller (free / sf_paths_free). Paths use '/' on both platforms.
   Use trusted, stable paths without aliases. Recursive mutations require
   relative paths without '.' or '..'; links/reparse points are not followed.
   Copy preserves bytes and POSIX rwx bits, not timestamps/ACLs; extra files
   in a destination tree are retained. Copy returns the usual SF result. */
typedef struct {
    char **v;
    size_t n, cap;
} SF_Paths;
char *sf_path_join(const char *dir, const char *name);
/* lexical, name relative */
char *sf_path_parent(const char *path);
const char *sf_path_name(const char *path);
/* borrowed, final component */
bool sf_mkdirs(const char *path);
SF_Result sf_copy_file(const char *source, const char *destination);
SF_Result sf_copy_tree(const char *source, const char *destination);
bool sf_remove_tree(const char *path);
/* missing is success */
/* Sorted traversal; suffix=NULL means all regular files. Initialize list to
   zero; on failure it remains empty. No links or special files in the tree. */
bool sf_sources(const char *root, const char *suffix, bool recursive, SF_Paths *out);
void sf_paths_free(SF_Paths *paths);
char *sf_cwd(void);
bool sf_chdir(const char *path);
const char *sf_env_get(const char *name);
/* borrowed until environment changes */
bool sf_env_set(const char *name, const char *value);
/* NULL unsets */
char *sf_find_tool(const char *name);
/* executable path, NULL if not found */
char *sf_find_cc(void);
/* CC (one executable), otherwise GCC/Clang-style defaults */
/* Rebuild when an input is newer than the running recipe. inputs[0] is
   its C source; compiler is a NULL-terminated argv prefix (e.g. cc -O2).
   Returns true if current, false on error; on rebuild restarts and exits.
   Candidate must be current and declared input metadata unchanged during
   compilation. Call before starting other children. No concurrent recipe replacement.
   Windows reserves <exe>.sf-old as a temporary backup. */
bool sf_rebuild_self(int argc, char **argv, const char *const *inputs, size_t ninputs,
                     char *const *compiler);
/* One command with declared inputs/outputs. Optional GCC/Clang -MD -MF depfile
   -MT sf is part of argv. Depfile is transient, outside the immutable root.
   All generated inputs must be explicit. Paths and commands are trusted.
   Depfile inputs and source namespace exclude literal backslashes, tabs,
   newlines, carriage returns and colons (except Windows absolute drive prefix).
   External implicit dependencies must obey the same filename contract. */
typedef struct {
    char *const *argv;
    const char *const *in;
    size_t ni;
    const char *const *out;
    size_t no;
    const char *depfile;
} SF_Step;
typedef struct {
    const char *root;
    /* relative immutable source namespace, no symlinks */
    const char *state;
    /* one state/lock for the entire graph, outside root */
    const SF_Step *steps;
    size_t n, workers;
} SF_Profile;
/* Fixed SOURCE_DATE_EPOCH (default 946684800 if absent), stable external toolchain and inputs;
   exclusive ownership of outputs. */
SF_Result sf_profile(const SF_Profile *p);
/* Remove declared and checkpoint-owned products/depfiles and checkpoint; retain lock and dirs.
   General clean needs input/output declarations, not command argv.
   With root/state both NULL, clean a temporal profile without a lock. */
bool sf_clean(const SF_Profile *p);
/* Structural queries use declarations, not a simulated build. Impact and
   consumers cover declared incidences only; implicit depfiles are not inferred.
   Orphans reports historical inventory entries absent from the declarations,
   not authorization to delete. Borrowed facts, no callback reentry. */
typedef enum {
    SF_INSPECT_TARGETS,
    SF_INSPECT_GRAPH,
    SF_INSPECT_CONSUMERS,
    SF_INSPECT_IMPACT,
    SF_INSPECT_ORPHANS
} SF_Inspection;
typedef enum {
    SF_FACT_PRODUCT,
    SF_FACT_INPUT,
    SF_FACT_IMPACT,
    SF_FACT_ORPHAN,
    SF_FACT_DISCOVERED,
    SF_FACT_IMPACT_POSSIBLE,
    SF_FACT_IMPACT_EXCLUDED
} SF_FactKind;
typedef struct {
    SF_FactKind kind;
    size_t task, producer;
    const char *path;
} SF_Fact;
/* task/producer zero-based; SIZE_MAX means absent. Return false to abort. */
typedef bool (*SF_FactVisitor)(void *, const SF_Fact *);
bool sf_inspect(const SF_Profile *, SF_Inspection, const char *path, SF_FactVisitor, void *);
/* Structural projections: levels and longest paths use unit task costs.
   widest_level is NOT maximum antichain width. Duplicate recipe shapes
   are candidates, not permission to merge commands. */
typedef struct {
    size_t tasks, generated_incidences, critical_steps, widest_level, lower_bound_steps,
        duplicate_candidates;
} SF_Analysis;
typedef struct {
    size_t task, level, tail, similar_to; /* similar_to=SIZE_MAX if none */
    bool critical;
    const SF_Step *step;
} SF_TaskAnalysis;
typedef bool (*SF_AnalysisVisitor)(void *, const SF_TaskAnalysis *);
bool sf_analyze(const SF_Profile *, const char *const *targets, size_t ntargets, bool similarity,
                SF_Analysis *, SF_AnalysisVisitor, void *);

/* Additional hypotheses for the temporal observation of the SAME profile.
   The caller asserts these; they are not checked by timestamps. */
enum {
    SF_DEPS_COMPLETE = 1u << 0,
    SF_FIXED_CONFIG = 1u << 1,
    SF_TRUSTED_TIME = 1u << 2,
    SF_EXCLUSIVE_OUTPUTS = 1u << 3,
    SF_STABLE_SESSION = 1u << 4,
    SF_VALID_PHASES = 1u << 5,
    SF_EXTERNAL_ASSUMPTIONS = (1u << 5) - 1,
    SF_TEMPORAL_ASSUMPTIONS = SF_EXTERNAL_ASSUMPTIONS | SF_VALID_PHASES
};
typedef struct {
    unsigned assumptions;
    bool nanoseconds;
    /* End (exclusive) of each consecutive independent batch. All producers
       of generated inputs must be in strictly earlier phases. */
    const size_t *phases;
    size_t nphases;
} SF_Temporal;
/* Local hypotheses for each incidence step/input (arrays have ni entries).
STABLE: exists and all relevant observations unchanged since the last valid
result of this step; externally guaranteed through execution. External
inputs only. TIME: any relevant change implies newer than the oldest output.
The global temporal hypothesis is a default; neither fact is inferred from
current mtime. Config, product integrity, dependencies and session stability
remain external. Unresolved obligations fall back to the general contract. */
enum { SF_INPUT_STABLE = 1, SF_INPUT_TIME = 2 };
/* Unified general investigation: historical evidence and local external
   input hypotheses can coexist. Local arrays have ni entries per step.
   Stable/temporal claims apply to external inputs, relative to the last
   accepted result of that step. Generated inputs use the general relation.
   All general profile contracts remain in force on the general route. NULL
   local selects no additional incidence hypotheses. With no byte requests and
   all temporal premises satisfied, the temporal route needs no checkpoint;
   otherwise the general route still verifies configuration and products. */
/* Same general profile with additional historical observations for selected
   paths. Caller certifies that ALL uses of each selected path (including
   output validity) depend on existence and bytes only, not mtime, mode,
   identity, etc. Regular files, stable session, trusted nanosecond metadata
   and accepted checkpoint, collision-resistant digests, complete dependencies.
   Do not select executable artifacts or C source using __TIMESTAMP__, etc.
 */
/* Optional executor primitive: launch a native proxy process whose exit
   signifies completed task effects in this same trusted workspace.
   Proxy must obey ordinary process ownership/wait/poll semantics.
   Identity must distinguish all execution environment/launcher changes.
   No network, synchronization or worker equivalence is inferred. */
typedef struct {
    const char *identity;
    void *user;
    bool (*start)(void *, size_t task, const SF_Step *, SF_Process *);
} SF_Executor;
/* Trusted worker pool on a coherent shared POSIX workspace mounted at the
   same absolute path on every host. NULL host means local. SSH host aliases,
   strict host-key checking, no interactive authentication. Identity certifies
   equivalent toolchains, relevant environment and complete dependencies.
   No remote host is contacted for plan or for a reused/cached task. */
typedef struct {
    const char *host;
    size_t slots;
} SF_Worker;
typedef struct {
    const SF_Worker *workers;
    size_t n;
    const char *identity;   /* explicit environment equivalence/version */
    const char *ssh;        /* NULL selects ssh from PATH */
    const char *ssh_config; /* optional OpenSSH -F file */
} SF_Distributed;
/* Read-only historical projection. A history slot is not proof of current
   validity; predicted_current is true only for a nonconditional reuse plan.
   Digest and path arrays are borrowed until callback returns. */
typedef struct {
    size_t task;
    const SF_Step *step;
    bool history, predicted_current;
    const unsigned char *action, *result; /* historical 32-byte digests, or NULL */
    const char *const *discovered;
    size_t ndiscovered;
    unsigned reason;         /* SF_Reason */
    bool incidences_current; /* independent evidence for discovered incidences */
} SF_Provenance;
typedef bool (*SF_ProvenanceVisitor)(void *, const SF_Provenance *);
typedef struct {
    const char *const *bytes;
    size_t nbytes;
    const unsigned char *const *local;
    SF_Temporal temporal;
    /* Optional declared product paths. Demand includes every explicit producer
       ancestor; discovered generated inputs must still be explicitly declared.
       Plan observes only, returns SF_PENDING if execution may be needed,
       SF_REUSED for predicted reuse, SF_ERROR on investigation failure.
       Plan reads a checkpoint snapshot without locking or publishing; caller
       must ensure a stable context. No task execution or acceptance. */
    const char *const *targets;
    size_t ntargets;
    bool plan;
    /* Opt-in transport of byte digests across sessions, only for bytes paths.
       Caller guarantees a trusted checkpoint, same metadata domain, and that
       equal full metadata stamps certify equal bytes across these sessions.
       A metadata miss or newly executed product is read normally. */
    bool transport_bytes;
    /* Trusted deterministic actions, byte-only outputs; local artifact cache
       in state+".artifacts". No local/temporal assumptions. */
    bool cache;
    const SF_Executor *executor;
    /* Only used by read-only plan; no mutation/reentry in visitor. */
    SF_ProvenanceVisitor provenance;
    void *provenance_user;
    const SF_Distributed *distributed; /* mutually exclusive with executor */
    /* Read-only evidence projection; use sf_inspect_current. */
    SF_FactVisitor inspect;
    void *inspect_user;
    SF_Inspection inspection;
    const char *inspect_path;
    bool impact_bounds;                /* read-only impact classification */
    bool discovery_output_independent; /* trusted recipe: discovery does not read prior products */
} SF_Options;
bool sf_inspect_impact_bounds(const SF_Profile *, SF_Options, const char *, SF_FactVisitor, void *);
bool sf_inspect_current(const SF_Profile *, SF_Options, SF_Inspection, const char *, SF_FactVisitor,
                        void *);
/* One build profile. Zero options require historical evidence.
   Full temporal assumptions with declared phases avoid graph construction;
   otherwise infer the order from declared edges when temporal evidence suffices.
   Incomplete evidence or requested byte observations retain the general profile.
   Explicit temporal recipes without local policies reject depfiles.
   With local policies, verify the graph (even if phases were supplied).
   A fallback without local/byte policies uses the conservative general view. */
SF_Result sf_build(const SF_Profile *, SF_Options);
/* Execute demanded steps twice without cache; compare external context
   and exact product bytes. First round never publishes. Second publishes
   only on equality. The caller owns the stable inter-round context. */
SF_Result sf_verify(const SF_Profile *, SF_Options);
/* Poll the same maintenance engine; 0 rounds means continue until stopped.
   Callback runs between builds, may stop or update external inputs.
   Last result returned; failed builds can be retried. */
typedef bool (*SF_WatchContinue)(void *, SF_Result, size_t round);
SF_Result sf_watch(const SF_Profile *, SF_Options, unsigned interval_ms, size_t rounds,
                   SF_WatchContinue, void *);

/* Observation only: exact temporal decision for declared inputs/outputs. */
SF_Result sf_query_time(const SF_Step *t, bool nanoseconds);
/* Convenience for a C program, all source inputs immutable; additional link
   dependencies or generated sources should use the general graph interface.
   cc=NULL selects sf_find_cc().
   The C convenience APIs treat intermediate objects as byte-only inputs
   to the linker. They reuse checked digests under the full metadata and
   trusted checkpoint contract of transport_bytes. Define
   SF_BUILD_OBJECT_STAMPS before the implementation for metadata-sensitive
   toolchains. Explicit byte, local and temporal policies take precedence. */
typedef struct {
    const char *source, *object;
    const char *const *flags;
    size_t nflags;
} SF_Unit;
SF_Result sf_profile_c(const char *root, const char *state, const char *cc, const SF_Unit *units,
                       size_t n, const char *output, size_t workers);
bool sf_clean_c(const char *root, const char *state, const SF_Unit *units, size_t n,
                const char *output);

/* Convenience API. Borrowed options; all temporary allocations are internal.
   Paths are project-relative; defaults: src, app (app.exe on Windows),
   .sf-build/<output>.objects and .sf-build/<output>.state, auto CC and CPU count.
   Flags are NULL-terminated; link flags follow objects. Changing external
   link inputs must be declared via sf_build, not just flags. A project root is
   immutable during the build. For generated sources, use sf_build directly. */
typedef enum { SF_LOG_NORMAL, SF_LOG_QUIET, SF_LOG_VERBOSE } SF_Log;
void sf_set_log(SF_Log level);
#define SF_BUILD_VERSION "0.15.11-geometric"
/* Synchronous, borrowed event data; task indices are zero-based (SIZE_MAX
   means no task). Callbacks must not reenter SF Build or mutate the build
   context, environment or filesystem. Completion is not checkpoint acceptance.
   Single-threaded observer, just like logging. NULL callback/metrics disables
   the respective instrumentation. Metrics accumulate until reset by caller. */
typedef enum {
    SF_EVENT_BEGIN,
    SF_EVENT_PHASE,
    SF_EVENT_REUSE,
    SF_EVENT_START,
    SF_EVENT_FINISH,
    SF_EVENT_ACCEPT,
    SF_EVENT_CHECKPOINT,
    SF_EVENT_END,
    SF_EVENT_DIAGNOSTIC,
    SF_EVENT_CLEAN,
    SF_EVENT_RUN,
    SF_EVENT_DEMAND,
    SF_EVENT_PLAN,
    SF_EVENT_CACHE_RESTORE,
    SF_EVENT_CACHE_STORE,
    SF_EVENT_VERIFY,
    SF_EVENT_DISPATCH,
    SF_EVENT_REMOTE_UNCERTAIN
} SF_EventKind;
typedef enum {
    SF_REASON_NONE,
    SF_REASON_NO_HISTORY,
    SF_REASON_MISSING,
    SF_REASON_STALE,
    SF_REASON_CHANGED,
    SF_REASON_DEPENDENCIES,
    SF_REASON_MATCH,
    SF_REASON_TEMPORAL,
    SF_REASON_CONDITIONAL,
    SF_REASON_FORCED
} SF_Reason;
typedef enum {
    SF_DIAG_NONE,
    SF_DIAG_OPERATION,
    SF_DIAG_DECLARATION,
    SF_DIAG_OWNERSHIP,
    SF_DIAG_ORDER,
    SF_DIAG_CHECKPOINT,
    SF_DIAG_PROCESS,
    SF_DIAG_ACCEPTANCE
} SF_Diagnostic;
typedef struct {
    SF_EventKind kind;
    SF_Reason reason;
    SF_Diagnostic diagnostic;
    size_t task, total, workers, related_task; /* related_task: one-based, 0 absent */
    SF_Result result;
    int exit_code; /* -1 if no process status is available */
    double seconds;
    const char *path, *message, *related;
    char *const *argv; /* borrowed; never serialize command arguments by default */
} SF_Event;
typedef struct {
    uint64_t allocation_requests, file_probes, tree_entries, transfer_bytes, fingerprints;
    uint64_t evidence_hits, evidence_reads; /* transported and freshly hashed byte observations */
    uint64_t changed_products, reinvestigations; /* result changes and deferred consumer rechecks */
    uint64_t cache_hits, cache_stores, local_dispatches, remote_dispatches, remote_uncertain;
} SF_Metrics;
typedef struct {
    void (*event)(void *user, const SF_Event *event);
    void *user;
    SF_Metrics *metrics;
    bool no_timing; /* event durations are zero when true */
} SF_Observer;
SF_Observer sf_set_observer(SF_Observer observer); /* returns previous */
size_t sf_cpu_count(void);
typedef struct {
    const char *sources, *output, *objects, *state, *cc;
    const char *const *flags, *const *link_flags;
    size_t workers;
} SF_Project;
#define SF_ARGS(...) ((const char *const[]){__VA_ARGS__, NULL})
SF_Result sf_project(SF_Project project);
SF_Result sf_project_build(SF_Project project, SF_Options options);
SF_Result sf_project_verify(SF_Project project, SF_Options options);
bool sf_project_clean(SF_Project project);
/* Standard recipe entry: build, clean, rebuild, run, info, help, version.
   run forwards arguments following -- and returns the program exit status.
   No implicit shell. See UX.md for profiles, events, and statistics. */
int sf_project_main(int argc, char **argv, SF_Project project);
/* Self-rebuild with default GCC/Clang flags and header dependency. Use
   sf_rebuild_self for additional inputs or custom compiler flags. */
bool sf_self_at(int argc, char **argv, const char *source);
#define sf_self(argc, argv) sf_self_at((argc), (argv), __FILE__)
int sf_main_at(int argc, char **argv, SF_Project project, const char *source);
#define sf_main(argc, argv, ...) sf_main_at((argc), (argv), (__VA_ARGS__), __FILE__)

#endif /* SF_BUILD_H_INCLUDED */

#if defined(SF_BUILD_IMPLEMENTATION) && !defined(SF_BUILD_IMPLEMENTED)
#define SF_BUILD_IMPLEMENTED

/* === 1B. Semantic core: protocol implementation ===
 * Observe -> test completeness and reuse -> otherwise test inputs.
 * Pending maintenance -> transform -> observe -> test stability and
 * completeness -> transfer ownership of the accepted residual.
 * Guarantees are conditional on the supplied operations and contracts;
 * a failed transformation or acceptance can leave effects in S.
 * The intrinsic internal route omits the historical reuse relation.
 * No build-domain or runtime primitive is needed by this section.
 */
#include <stddef.h>
/* Intrinsic goals decide reuse from the current observation alone. */
static SF_Result sf_priv_query(const SF *s, const void *previous, bool intrinsic,
                               void **next_residual) {
    void *r = NULL;
    *next_residual = NULL;
    if (!s->R(s->S, &r))
        goto error;
    if ((intrinsic || previous) && s->I(r, SF_COMPLETE) &&
        (intrinsic || s->Q(r, previous, SF_REUSE))) {
        *next_residual = r;
        return SF_REUSED;
    }
    if (!s->I(r, SF_INPUTS))
        goto error;
    *next_residual = r;
    return SF_PENDING;
error:
    if (r)
        s->release(r);
    return SF_ERROR;
}

SF_Result sf_query(const SF *s, const void *previous, void **next_residual) {
    return sf_priv_query(s, previous, false, next_residual);
}

/* Shared terminal acceptance of a maintenance transition. */
static bool sf_priv_accept(const SF *s, const void *before, void **after) {
    return s->R(s->S, after) && s->Q(before, *after, SF_STABLE) && s->I(*after, SF_COMPLETE);
}

static SF_Result sf_priv_maintain(const SF *s, const void *previous, bool intrinsic,
                                  void **next_residual) {
    void *r = NULL, *n = NULL;
    *next_residual = NULL;
    /* Phase: Observe and decide whether maintenance is required. */
    SF_Result k = sf_priv_query(s, previous, intrinsic, &r);
    if (k != SF_PENDING) {
        *next_residual = r;
        return k;
    }
    /* Phase: Transform, independently observe and validate the result. */
    if (!s->P(s->S) || !sf_priv_accept(s, r, &n))
        goto error;
    s->release(r);
    *next_residual = n;
    return SF_EXECUTED;
error:
    if (r)
        s->release(r);
    if (n)
        s->release(n);
    return SF_ERROR;
}

SF_Result sf_maintain(const SF *s, const void *previous, void **next_residual) {
    return sf_priv_maintain(s, previous, false, next_residual);
}

/* Select one representation at compile time. No runtime policy branch.
   All choices preserve the API and checkpoint representation. */
#define SF_BUILD_OPT_BASELINE 0
#define SF_BUILD_OPT_SPEED 1
#define SF_BUILD_OPT_MEMORY 2
#define SF_BUILD_OPT_BALANCED 3
#ifndef SF_BUILD_OPTIMIZATION
#define SF_BUILD_OPTIMIZATION SF_BUILD_OPT_BALANCED
#endif
#if SF_BUILD_OPTIMIZATION < 0 || SF_BUILD_OPTIMIZATION > 3
#error "Invalid SF_BUILD_OPTIMIZATION"
#endif
/* Experimental override: bit 0 mtime, bit 1 digest, bit 2 tree projection. */
#ifndef SF_BUILD_SEARCH_MASK
#if SF_BUILD_OPTIMIZATION == SF_BUILD_OPT_BASELINE
#define SF_BUILD_SEARCH_MASK 0
#elif SF_BUILD_OPTIMIZATION == SF_BUILD_OPT_SPEED
#define SF_BUILD_SEARCH_MASK 5
#else
#define SF_BUILD_SEARCH_MASK 6
#endif
#endif
#if SF_BUILD_SEARCH_MASK < 0 || SF_BUILD_SEARCH_MASK > 7
#error "SF_BUILD_SEARCH_MASK must be between 0 and 7"
#endif
/* Independent reductions: bit 0 exact incidences, bit 1 streaming history.
   Explicit masks take precedence over profile defaults. */
#ifndef SF_BUILD_REDUCTION_MASK
#if SF_BUILD_OPTIMIZATION == SF_BUILD_OPT_BASELINE
#define SF_BUILD_REDUCTION_MASK 3
#else
#define SF_BUILD_REDUCTION_MASK 0
#endif
#endif
#if SF_BUILD_REDUCTION_MASK < 0 || SF_BUILD_REDUCTION_MASK > 3
#error "SF_BUILD_REDUCTION_MASK must be between 0 and 3"
#endif

/* === 2.1 — Hashing: BLAKE2b-256 === */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
/* BLAKE2b-256 (RFC 7693): incremental digest, no external dependencies. */
typedef struct {
    uint64_t h[8], total;
    unsigned char b[128];
    size_t n;
} sf_priv_Hash;
static const uint64_t sf_priv_iv[] = {
    0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL, 0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL,
    0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL, 0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL};
static const unsigned char sf_priv_sigma[10][16] = {
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15},
    {14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3},
    {11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4},
    {7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8},
    {9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13},
    {2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9},
    {12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11},
    {13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10},
    {6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5},
    {10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0}};
static uint64_t sf_priv_rotr(uint64_t x, unsigned n) {
    return (x >> n) | (x << (64 - n));
}

static uint64_t sf_priv_le64(const unsigned char *p) {
    uint64_t x = 0;
    for (int i = 0; i < 8; i++)
        x |= (uint64_t)p[i] << (8 * i);
    return x;
}

static void sf_priv_mix(uint64_t *v, int a, int b, int c, int d, uint64_t x, uint64_t y) {
    v[a] += v[b] + x;
    v[d] = sf_priv_rotr(v[d] ^ v[a], 32);
    v[c] += v[d];
    v[b] = sf_priv_rotr(v[b] ^ v[c], 24);
    v[a] += v[b] + y;
    v[d] = sf_priv_rotr(v[d] ^ v[a], 16);
    v[c] += v[d];
    v[b] = sf_priv_rotr(v[b] ^ v[c], 63);
}

static void sf_priv_block_scalar(sf_priv_Hash *h, const unsigned char *block, bool final) {
    uint64_t m[16], v[16];
    for (int i = 0; i < 16; i++)
        m[i] = sf_priv_le64(block + 8 * i);
    memcpy(v, h->h, 64);
    memcpy(v + 8, sf_priv_iv, 64);
    v[12] ^= h->total;
    if (final)
        v[14] = ~v[14];
    for (int i = 0; i < 12; i++) {
        const unsigned char *s = sf_priv_sigma[i % 10];
        sf_priv_mix(v, 0, 4, 8, 12, m[s[0]], m[s[1]]);
        sf_priv_mix(v, 1, 5, 9, 13, m[s[2]], m[s[3]]);
        sf_priv_mix(v, 2, 6, 10, 14, m[s[4]], m[s[5]]);
        sf_priv_mix(v, 3, 7, 11, 15, m[s[6]], m[s[7]]);
        sf_priv_mix(v, 0, 5, 10, 15, m[s[8]], m[s[9]]);
        sf_priv_mix(v, 1, 6, 11, 12, m[s[10]], m[s[11]]);
        sf_priv_mix(v, 2, 7, 8, 13, m[s[12]], m[s[13]]);
        sf_priv_mix(v, 3, 4, 9, 14, m[s[14]], m[s[15]]);
    }
    for (int i = 0; i < 8; i++)
        h->h[i] ^= v[i] ^ v[i + 8];
}

/* AVX2 is isolated from the baseline ISA. GCC/Clang runtime detection
   includes OS support for YMM state. Other targets retain the scalar path.
   Define SF_BUILD_NO_SIMD to force the portable implementation. */
// clang-format off
#if !defined(SF_BUILD_NO_SIMD) && (defined(__x86_64__) || defined(__i386__)) \
    && (defined(__GNUC__) || defined(__clang__)) && !defined(_MSC_VER)
// clang-format on
#include <immintrin.h>
#define SF_PRIV_AVX2 __attribute__((target("avx2")))

/* MinGW GCC can misalign the stack slots for by-value __m256i arguments
   at -O0. Keep this helper inside the AVX2 block on Win64. */
#if defined(__MINGW64__) && defined(__GNUC__) && !defined(__clang__)
__attribute__((__always_inline__))
#endif
static SF_PRIV_AVX2 inline void sf_priv_mix4(__m256i *a, __m256i *b, __m256i *c, __m256i *d,
                                             __m256i x, __m256i y) {
    __m256i t;
    *a = _mm256_add_epi64(_mm256_add_epi64(*a, *b), x);
    t = _mm256_xor_si256(*d, *a);
    *d = _mm256_shuffle_epi32(t, 0xb1);
    *c = _mm256_add_epi64(*c, *d);
    t = _mm256_xor_si256(*b, *c);
    *b = _mm256_or_si256(_mm256_srli_epi64(t, 24), _mm256_slli_epi64(t, 40));
    *a = _mm256_add_epi64(_mm256_add_epi64(*a, *b), y);
    t = _mm256_xor_si256(*d, *a);
    *d = _mm256_or_si256(_mm256_srli_epi64(t, 16), _mm256_slli_epi64(t, 48));
    *c = _mm256_add_epi64(*c, *d);
    t = _mm256_xor_si256(*b, *c);
    *b = _mm256_or_si256(_mm256_srli_epi64(t, 63), _mm256_slli_epi64(t, 1));
}

static SF_PRIV_AVX2 void sf_priv_block_avx2(sf_priv_Hash *h, const unsigned char *block, bool final) {
    uint64_t m[16];
    memcpy(m, block, sizeof m); /* x86 is little-endian */
    __m256i a, b, c, d, ha, hb;
    memcpy(&ha, h->h, 32);
    memcpy(&hb, h->h + 4, 32);
    a = ha;
    b = hb;
    memcpy(&c, sf_priv_iv, 32);
    memcpy(&d, sf_priv_iv + 4, 32);
    d = _mm256_xor_si256(d, _mm256_setr_epi64x((long long)h->total, 0, final ? -1LL : 0LL, 0));
    for (int i = 0; i < 12; i++) {
        const unsigned char *s = sf_priv_sigma[i % 10];
        sf_priv_mix4(&a, &b, &c, &d, _mm256_setr_epi64x(m[s[0]], m[s[2]], m[s[4]], m[s[6]]),
                     _mm256_setr_epi64x(m[s[1]], m[s[3]], m[s[5]], m[s[7]]));
        b = _mm256_permute4x64_epi64(b, 0x39);
        c = _mm256_permute4x64_epi64(c, 0x4e);
        d = _mm256_permute4x64_epi64(d, 0x93);
        sf_priv_mix4(&a, &b, &c, &d, _mm256_setr_epi64x(m[s[8]], m[s[10]], m[s[12]], m[s[14]]),
                     _mm256_setr_epi64x(m[s[9]], m[s[11]], m[s[13]], m[s[15]]));
        b = _mm256_permute4x64_epi64(b, 0x93);
        c = _mm256_permute4x64_epi64(c, 0x4e);
        d = _mm256_permute4x64_epi64(d, 0x39);
    }
    a = _mm256_xor_si256(ha, _mm256_xor_si256(a, c));
    b = _mm256_xor_si256(hb, _mm256_xor_si256(b, d));
    memcpy(h->h, &a, 32);
    memcpy(h->h + 4, &b, 32);
}
#undef SF_PRIV_AVX2
#endif

static void sf_priv_block(sf_priv_Hash *h, const unsigned char *block, bool final) {
    // clang-format off
#if !defined(SF_BUILD_NO_SIMD) && (defined(__x86_64__) || defined(__i386__)) \
    && (defined(__GNUC__) || defined(__clang__)) && !defined(_MSC_VER)
    // clang-format on
    if (__builtin_cpu_supports("avx2")) {
        sf_priv_block_avx2(h, block, final);
        return;
    }
#endif
    sf_priv_block_scalar(h, block, final);
}

static sf_priv_Hash sf_priv_hash_init(void) {
    sf_priv_Hash h = {0};
    memcpy(h.h, sf_priv_iv, 64);
    h.h[0] ^= 0x01010020;
    return h;
}

static void sf_priv_hash_add(sf_priv_Hash *h, const void *p, size_t n) {
    const unsigned char *s = p;
    if (!n)
        return;
    const size_t width = sizeof h->b;
    if (h->n) {
        size_t space = width - h->n;
        if (n <= space) {
            memcpy(h->b + h->n, s, n);
            h->n += n;
            return;
        }
        if (space) {
            memcpy(h->b + h->n, s, space);
            s += space;
            n -= space;
        }
        h->total += width;
        sf_priv_block(h, h->b, false);
    }
    /* Only compress a block when another byte follows it. BLAKE2b must
       mark the last block final even when it is exactly full. */
    while (n > width) {
        h->total += width;
        sf_priv_block(h, s, false);
        s += width;
        n -= width;
    }
    memcpy(h->b, s, n);
    h->n = n;
}

static void sf_priv_hash_end(sf_priv_Hash *h, unsigned char out[32]) {
    h->total += h->n;
    memset(h->b + h->n, 0, 128 - h->n);
    sf_priv_block(h, h->b, true);
    for (int i = 0; i < 32; i++)
        out[i] = (unsigned char)(h->h[i / 8] >> (8 * (i % 8)));
}

/* === 2.1b — Operational prerequisites: platform and diagnostics === */
#include <time.h>
#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <io.h>
#include <direct.h>
#else
#include <dirent.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
static SF_Log sf_priv_log = SF_LOG_NORMAL;
static bool sfz_pretty;
static SF_Observer sfz_observer;
SF_Observer sf_set_observer(SF_Observer observer) {
    SF_Observer old = sfz_observer;
    sfz_observer = observer;
    return old;
}
// clang-format off
#define SFZ_METRIC(field, amount) do { if(sfz_observer.metrics) sfz_observer.metrics->field += (amount); } while(0)
// clang-format on
// clang-format off
#define SFZ_EVENT(...) do { if(sfz_observer.event) { SF_Event e={__VA_ARGS__}; sfz_observer.event(sfz_observer.user,&e); } } while(0)
// clang-format on
static bool sfz_diag(SF_Diagnostic code, const char *message, const char *path, const char *related,
                     size_t task) {
    SFZ_EVENT(.kind = SF_EVENT_DIAGNOSTIC, .diagnostic = code, .task = task, .result = SF_ERROR,
              .exit_code = -1, .message = message, .path = path, .related = related);
    return false;
}
void sf_set_log(SF_Log level) {
    sf_priv_log = level;
}

size_t sf_cpu_count(void) {
#ifdef _WIN32
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    return info.dwNumberOfProcessors ? info.dwNumberOfProcessors : 1;
#else
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    return n > 0 ? (size_t)n : 1;
#endif
}

static void sf_priv_status(const char *action, const char *path) {
    if (sf_priv_log != SF_LOG_QUIET &&
        !(sfz_pretty && (!strcmp(action, "Build") || !strcmp(action, "Build completed") ||
                         !strcmp(action, "Already up to date") || !strcmp(action, "Build failed"))))
        fprintf(stderr, "[SF] %s%s%s\n", action, path ? ": " : "", path ? path : "");
}

static void sf_priv_log_command(char *const *argv) {
    if (sf_priv_log != SF_LOG_VERBOSE)
        return;
    fputs("[SF] argv:", stderr);
    for (size_t i = 0; argv[i]; i++)
        fprintf(stderr, " [%s]", argv[i]);
    fputc('\n', stderr);
}

static void sfz_report(void *v, const SF_Event *e);
static bool sf_priv_error(const char *op, const char *path) {
    sfz_diag(SF_DIAG_OPERATION, op, path, NULL, SIZE_MAX);
    /* The CLI observer already printed the structured diagnostic. */
    if (sfz_observer.event != sfz_report)
        fprintf(stderr, "SF: %s%s%s\n", op, path ? ": " : "", path ? path : "");
    return false;
}

/* === 2.2 — Memory and owned storage === */
/* Allocation failure is fatal; callers own returned storage. */
/* A build recipe is a standalone tool. Allocation failure is fatal. */
static void sf_priv_oom(void) {
    fputs("SF: fatal: out of memory\n", stderr);
    exit(EXIT_FAILURE);
}

static void *sf_priv_mem(void *p, size_t n) {
    SFZ_METRIC(allocation_requests, 1);
    void *q = realloc(p, n ? n : 1);
    if (!q)
        sf_priv_oom();
    return q;
}

static void *sf_priv_zero(size_t n, size_t size) {
    if (size && n > SIZE_MAX / size)
        sf_priv_oom();
    SFZ_METRIC(allocation_requests, 1);
    void *p = calloc(n ? n : 1, size ? size : 1);
    if (!p)
        sf_priv_oom();
    return p;
}

/* Private monotonic storage. Only fixed-size, scope-owned allocations
   belong here. Never realloc a block or individually free a returned pointer.
   The header has fundamental alignment; byte strings need no padding. */
typedef union sfz_Block {
    struct {
        union sfz_Block *next;
        size_t used, capacity;
    } h;
    max_align_t alignment;
} sfz_Block;
typedef struct {
    sfz_Block *head;
    size_t next_size;
} sfz_Arena;

static void *sfz_alloc(sfz_Arena *a, size_t bytes, size_t alignment) {
    sfz_Block *b = a->head;
    size_t pad = b ? (alignment - b->h.used % alignment) % alignment : 0;
    size_t left = b ? b->h.capacity - b->h.used : 0;
    if (!bytes)
        return NULL;
    if (pad > left || bytes > left - pad) {
        size_t chunk = a->next_size ? a->next_size : 1024;
        size_t capacity = bytes > chunk ? bytes : chunk;
        if (capacity > SIZE_MAX - sizeof *b)
            sf_priv_oom();
        b = sf_priv_mem(NULL, sizeof *b + capacity);
        b->h.used = 0;
        b->h.capacity = capacity;
        /* Oversized arrays do not displace the current small allocation block. */
        if (bytes > chunk && a->head) {
            b->h.next = a->head->h.next;
            a->head->h.next = b;
        } else {
            b->h.next = a->head;
            a->head = b;
            a->next_size = chunk < 4096 ? chunk * 2 : chunk;
        }
        pad = 0;
    }
    unsigned char *p = (unsigned char *)(b + 1) + b->h.used + pad;
    b->h.used += pad + bytes;
    return p;
}
static void sfz_release_arena(sfz_Arena *a) {
    while (a->head) {
        sfz_Block *b = a->head;
        a->head = b->h.next;
        free(b);
    }
    a->next_size = 0;
}
static char *sfz_arena_string(sfz_Arena *a, const char *s, const char *suffix) {
    size_t n = strlen(s), m = strlen(suffix);
    if (n > SIZE_MAX - m - 1)
        sf_priv_oom();
    char *p = sfz_alloc(a, n + m + 1, 1);
    memcpy(p, s, n);
    memcpy(p + n, suffix, m + 1);
    return p;
}

/* Store: a typed sequence owns storage; its element semantics stay with
   the caller. Capacity is representation, not part of the sequence. */
static void *sf_priv_reserve(void *v, size_t *cap, size_t need, size_t width, size_t initial) {
    if (need <= *cap)
        return v;
    if (!width || need > SIZE_MAX / width)
        sf_priv_oom();
    size_t limit = SIZE_MAX / width;
    size_t n = *cap ? *cap : initial;
    if (n > limit)
        n = limit;
    while (n < need)
        n = n > limit / 2 ? limit : n * 2;
    v = sf_priv_mem(v, n * width);
    *cap = n;
    return v;
}

static char *sf_priv_owned_path(char *p) {
    if (!p && errno == ENOMEM)
        sf_priv_oom();
    return p;
}

// clang-format off
#define SFZ_PUSH(a,x) do { (a)->v = sf_priv_reserve((a)->v, &(a)->cap, (a)->n+1, sizeof *(a)->v, 8); (a)->v[(a)->n++] = (x); } while (0)
// clang-format on
static char *sfz_slice(const char *p, size_t n) {
    char *s = sf_priv_mem(NULL, n + 1);
    memcpy(s, p, n);
    s[n] = 0;
    return s;
}
static char *sfz_dup(const char *p) {
    return sfz_slice(p, strlen(p));
}
static char *sfz_cat(const char *a, const char *b, bool sep) {
    size_t n = strlen(a), m = strlen(b);
    if (m > SIZE_MAX - n - 2)
        sf_priv_oom();
    char *r = sf_priv_mem(NULL, n + m + sep + 1);
    memcpy(r, a, n);
    if (sep)
        r[n++] = '/';
    memcpy(r + n, b, m + 1);
    return r;
}

/* === 2.3 — Time === */
/* Timing is optional; pause retries interruption on POSIX. */
static double sfz_clock(void) {
    if (!sfz_observer.event || sfz_observer.no_timing)
        return 0;
#ifdef _WIN32
    LARGE_INTEGER t, f;
    if (!QueryPerformanceCounter(&t) || !QueryPerformanceFrequency(&f))
        return 0;
    return (double)t.QuadPart / (double)f.QuadPart;
#else
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t))
        return 0;
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
#endif
}
static double sfz_elapsed(double start) {
    double end = sfz_clock();
    return start > 0 && end >= start ? end - start : 0;
}
static bool sfz_newer(struct timespec a, struct timespec b, bool ns) {
    return a.tv_sec > b.tv_sec || (ns && a.tv_sec == b.tv_sec && a.tv_nsec > b.tv_nsec);
}
static void sfz_pause(unsigned ms) {
#ifdef _WIN32
    Sleep(ms);
#else
    struct timespec t = {(time_t)(ms / 1000), (long)(ms % 1000) * 1000000};
    while (nanosleep(&t, &t) && errno == EINTR) {
    }
#endif
}
static bool sf_priv_exit_error(const char *name, int code) {
    fprintf(stderr, "SF: command %s exited with status %d\n", name, code);
    return false;
}

/* === 2.4 — Processes: native spawn, redirection and wait === */
static char *sf_priv_tool(const char *p);
#ifdef _WIN32
typedef HANDLE sf_priv_Stream;
#define SF_BUILD_PRIV_NO_STREAM NULL
static void sf_priv_stream_close(sf_priv_Stream s) {
    if (s)
        CloseHandle(s);
}

static bool sf_priv_pipe(sf_priv_Stream p[2]) {
    return CreatePipe(&p[0], &p[1], NULL, 0) != 0;
}

static sf_priv_Stream sf_priv_redirect(const char *p, bool input, bool append) {
    HANDLE h = CreateFileA(p,
                           input    ? GENERIC_READ
                           : append ? FILE_APPEND_DATA
                                    : GENERIC_WRITE,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                           input    ? OPEN_EXISTING
                           : append ? OPEN_ALWAYS
                                    : CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    return h == INVALID_HANDLE_VALUE ? NULL : h;
}

/* Quote argv according to the Windows C runtime parser, including empty
   arguments, embedded quotes and trailing backslashes. No shell involved. */
static char *sf_priv_command_line(char *const *argv) {
    size_t n = 1;
    for (size_t i = 0; argv[i]; i++) {
        size_t k = strlen(argv[i]);
        if (k > (SIZE_MAX - n - 4) / 2)
            return NULL;
        n += 2 * k + 4;
    }
    char *s = sf_priv_mem(NULL, n);
    char *w = s;
    for (size_t i = 0; argv[i]; i++) {
        if (i)
            *w++ = ' ';
        *w++ = '"';
        const char *p = argv[i];
        while (*p) {
            size_t k = 0;
            while (*p == '\\') {
                k++;
                p++;
            }
            size_t m = (*p == '"' || !*p) ? 2 * k : k;
            while (m--)
                *w++ = '\\';
            if (*p == '"')
                *w++ = '\\';
            if (*p)
                *w++ = *p++;
        }
        *w++ = '"';
    }
    *w = 0;
    return s;
}

static bool sf_priv_spawn(char *const *argv, sf_priv_Stream in, sf_priv_Stream out,
                          sf_priv_Stream err, SF_Process *p) {
    char *line = sf_priv_command_line(argv), *exe = sf_priv_tool(argv[0]);
    if (!line || !exe) {
        free(line);
        free(exe);
        return false;
    }
    STARTUPINFOEXA si = {0};
    si.StartupInfo.cb = sizeof si;
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    HANDLE src[] = {in, out, err}, dup[3] = {0};
    DWORD ids[] = {STD_INPUT_HANDLE, STD_OUTPUT_HANDLE, STD_ERROR_HANDLE};
    bool ok = true;
    for (int i = 0; i < 3; i++) {
        HANDLE h = src[i] ? src[i] : GetStdHandle(ids[i]);
        bool owned = false;
        if (!h || h == INVALID_HANDLE_VALUE) {
            h = CreateFileA("NUL", i ? GENERIC_WRITE : GENERIC_READ,
                            FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
            owned = true;
        }
        ok = h != INVALID_HANDLE_VALUE &&
             DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &dup[i], 0, TRUE,
                             DUPLICATE_SAME_ACCESS);
        if (owned && h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        if (!ok)
            break;
    }
    SIZE_T bytes = 0;
    bool initialized = false;
    PROCESS_INFORMATION pi = {0};
    if (ok) {
        InitializeProcThreadAttributeList(NULL, 1, 0, &bytes);
        si.lpAttributeList = sf_priv_mem(NULL, bytes);
        ok = InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &bytes);
        initialized = ok;
    }
    if (ok)
        ok = UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                       dup, sizeof dup, NULL, NULL) != 0;
    if (ok) {
        si.StartupInfo.hStdInput = dup[0];
        si.StartupInfo.hStdOutput = dup[1];
        si.StartupInfo.hStdError = dup[2];
        ok = CreateProcessA(exe, line, NULL, NULL, TRUE, EXTENDED_STARTUPINFO_PRESENT, NULL, NULL,
                            &si.StartupInfo, &pi) != 0;
    }
    if (initialized)
        DeleteProcThreadAttributeList(si.lpAttributeList);
    free(si.lpAttributeList);
    for (int i = 0; i < 3; i++)
        if (dup[i])
            CloseHandle(dup[i]);
    free(line);
    free(exe);
    if (ok) {
        CloseHandle(pi.hThread);
        p->handle = (uintptr_t)pi.hProcess;
    } else
        fprintf(stderr, "SF: cannot start %s\n", argv[0]);
    return ok;
}

static bool sf_priv_wait(SF_Process *p, bool block, bool *done, int *code) {
    if (!p || !p->handle || !done || !code)
        return false;
    *done = false;
    HANDLE h = (HANDLE)p->handle;
    DWORD r = WaitForSingleObject(h, block ? INFINITE : 0);
    if (r == WAIT_TIMEOUT)
        return true;
    if (r != WAIT_OBJECT_0)
        return false;
    DWORD status;
    if (!GetExitCodeProcess(h, &status))
        return false;
    CloseHandle(h);
    p->handle = 0;
    *done = true;
    *code = (int)status;
    return true;
}

#else
typedef int sf_priv_Stream;
#define SF_BUILD_PRIV_NO_STREAM (-1)
static void sf_priv_stream_close(sf_priv_Stream s) {
    if (s >= 0)
        close(s);
}

static int sf_priv_cloexec(int fd) {
    if (fd < 0)
        return -1;
    if (fd < 3) {
        int copy = fcntl(fd, F_DUPFD_CLOEXEC, 3);
        close(fd);
        return copy;
    }
    if (fcntl(fd, F_SETFD, FD_CLOEXEC) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static bool sf_priv_pipe(sf_priv_Stream p[2]) {
    int q[2];
    if (pipe(q))
        return false;
    p[0] = sf_priv_cloexec(q[0]);
    p[1] = sf_priv_cloexec(q[1]);
    if (p[0] >= 0 && p[1] >= 0)
        return true;
    sf_priv_stream_close(p[0]);
    sf_priv_stream_close(p[1]);
    return false;
}

static sf_priv_Stream sf_priv_redirect(const char *p, bool input, bool append) {
    return sf_priv_cloexec(
        open(p, O_CLOEXEC | (input ? O_RDONLY : O_WRONLY | O_CREAT | (append ? O_APPEND : O_TRUNC)),
             0666));
}

static bool sf_priv_spawn(char *const *argv, sf_priv_Stream in, sf_priv_Stream out,
                          sf_priv_Stream err, SF_Process *p) {
    pid_t pid;
    int e;
    if (in < 0 && out < 0 && err < 0)
        e = posix_spawnp(&pid, argv[0], NULL, NULL, argv, environ);
    else {
        posix_spawn_file_actions_t a;
        e = posix_spawn_file_actions_init(&a);
        if (e) {
            errno = e;
            return false;
        }
        int fds[] = {in, out, err};
        for (int i = 0; i < 3 && !e; i++)
            if (fds[i] >= 0)
                e = posix_spawn_file_actions_adddup2(&a, fds[i], i);
        if (!e)
            e = posix_spawnp(&pid, argv[0], &a, NULL, argv, environ);
        posix_spawn_file_actions_destroy(&a);
    }
    if (e) {
        errno = e;
        perror(argv[0]);
        return false;
    }
    p->handle = (uintptr_t)pid;
    return true;
}

static bool sf_priv_wait(SF_Process *p, bool block, bool *done, int *code) {
    if (!p || !p->handle || !done || !code)
        return false;
    *done = false;
    int status;
    pid_t pid;
    do
        pid = waitpid((pid_t)p->handle, &status, block ? 0 : WNOHANG);
    while (pid < 0 && errno == EINTR);
    if (pid < 0) {
        if (errno == ECHILD)
            p->handle = 0;
        return false;
    }
    if (!pid)
        return true;
    p->handle = 0;
    *done = true;
    *code = WIFEXITED(status)     ? WEXITSTATUS(status)
            : WIFSIGNALED(status) ? 128 + WTERMSIG(status)
                                  : 1;
    return true;
}

#endif
static bool sf_priv_stream_valid(sf_priv_Stream s) {
    return s != SF_BUILD_PRIV_NO_STREAM;
}

static bool sf_priv_start(const SF_Command *c, sf_priv_Stream in, sf_priv_Stream out,
                          SF_Process *p) {
    if (!c || !c->argv || !c->argv[0] || !p || p->handle || (c->stderr_to_stdout && c->err))
        return false;
    if ((c->in && sf_priv_stream_valid(in)) || (c->out && sf_priv_stream_valid(out)))
        return false;
    /* Open stdout only once when merging stderr. */
    if (c->out && c->err && !strcmp(c->out, c->err))
        return false;
    const char *paths[] = {c->in, c->out, c->err};
    bool append[] = {false, c->append_out, c->append_err};
    sf_priv_Stream streams[] = {in, out, SF_BUILD_PRIV_NO_STREAM};
    sf_priv_Stream owned[] = {SF_BUILD_PRIV_NO_STREAM, SF_BUILD_PRIV_NO_STREAM,
                              SF_BUILD_PRIV_NO_STREAM};
    bool ok = true;
    for (size_t i = 0; ok && i < 3; i++)
        if (paths[i]) {
            owned[i] = streams[i] = sf_priv_redirect(paths[i], i == 0, append[i]);
            ok = sf_priv_stream_valid(owned[i]);
        }
    if (ok && c->stderr_to_stdout && !sf_priv_stream_valid(streams[1])) {
#ifdef _WIN32
        streams[1] = GetStdHandle(STD_OUTPUT_HANDLE);
        if (streams[1] == INVALID_HANDLE_VALUE)
            streams[1] = NULL;
#else
        owned[1] = streams[1] = sf_priv_cloexec(dup(STDOUT_FILENO));
        ok = sf_priv_stream_valid(owned[1]);
#endif
    }
    if (ok) {
        sf_priv_log_command(c->argv);
        ok = sf_priv_spawn(c->argv, streams[0], streams[1],
                           c->stderr_to_stdout ? streams[1] : streams[2], p);
    } else
        sf_priv_error("redirection failed", c->argv[0]);
    for (size_t i = 0; i < 3; i++)
        sf_priv_stream_close(owned[i]);
    return ok;
}

bool sf_process_start(const SF_Command *c, SF_Process *p) {
    return sf_priv_start(c, SF_BUILD_PRIV_NO_STREAM, SF_BUILD_PRIV_NO_STREAM, p);
}

bool sf_process_wait(SF_Process *p, int *code) {
    bool done;
    return sf_priv_wait(p, true, &done, code) && done;
}

bool sf_process_poll(SF_Process *p, bool *done, int *code) {
    return sf_priv_wait(p, false, done, code);
}

/* === 2.5 — Communication: local pipes and process networks === */
/* Pipe endpoints are closed by the coordinator; started children are reaped. */
/* Process networks are interpreted directly, without a generic executor. */
bool sf_run(const SF_Command *c) {
    SF_Process p = {0};
    int code;
    return sf_process_start(c, &p) && sf_process_wait(&p, &code) &&
           (!code || sf_priv_exit_error(c->argv[0], code));
}
bool sf_pipeline(const SF_Command *cmd, size_t n) {
    if (!cmd || !n)
        return false;
    for (size_t i = 0; i < n; i++)
        if (!cmd[i].argv || !cmd[i].argv[0] || (i && cmd[i].in) || (i + 1 < n && cmd[i].out))
            return false;
    SF_Process *ps = sf_priv_zero(n, sizeof *ps);
    sf_priv_Stream in = SF_BUILD_PRIV_NO_STREAM;
    size_t i = 0;
    for (; i < n; i++) {
        sf_priv_Stream ends[2] = {SF_BUILD_PRIV_NO_STREAM, SF_BUILD_PRIV_NO_STREAM};
        if (i + 1 < n && !sf_priv_pipe(ends))
            break;
        bool ok = sf_priv_start(cmd + i, in, ends[1], ps + i);
        sf_priv_stream_close(in);
        sf_priv_stream_close(ends[1]);
        in = ends[0];
        if (!ok)
            break;
    }
    sf_priv_stream_close(in);
    bool ok = i == n;
    for (size_t j = 0; j < i; j++) {
        int code;
        bool done = sf_process_wait(ps + j, &code);
        if (!done || code)
            ok = false;
    }
    free(ps);
    return ok;
}

/* === 2.5b — SSH command encoding === */
/* Owned shell command buffer; single-quote escaping preserves argument
   boundaries. Transport admission and acknowledgement remain external. */
typedef struct {
    char *v;
    size_t n, cap;
} sfz_Script;
static void sfz_script_add(sfz_Script *s, const char *p, size_t n) {
    if (n >= SIZE_MAX - s->n)
        sf_priv_oom();
    s->v = sf_priv_reserve(s->v, &s->cap, s->n + n + 1, 1, 128);
    memcpy(s->v + s->n, p, n);
    s->n += n;
    s->v[s->n] = 0;
}
static void sfz_script_text(sfz_Script *s, const char *p) {
    sfz_script_add(s, p, strlen(p));
}
static void sfz_script_quote(sfz_Script *s, const char *p) {
    sfz_script_text(s, "'");
    const char *q = p;
    while (*p) {
        if (*p == '\'') {
            sfz_script_add(s, q, (size_t)(p - q));
            sfz_script_text(s, "'\\''");
            q = p + 1;
        }
        p++;
    }
    sfz_script_add(s, q, (size_t)(p - q));
    sfz_script_text(s, "'");
}

/* === 2.6 — Filesystem: native backends === */
/* Platform file observations. Windows uses file IDs and ChangeTime, not the
   CRT's creation-time ctime, which would weaken the incremental contract. */
#ifdef _WIN32
typedef struct {
    uint64_t st_dev, st_ino, st_mode, st_size, st_nlink;
    struct timespec st_mtim, st_ctim;
} sf_priv_Stat;
enum { sf_priv_regular = 1, sf_priv_directory_type = 2, sf_priv_symlink = 3 };
static int sf_priv_win_error(void) {
    DWORD e = GetLastError();
    errno = e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? ENOENT
            : e == ERROR_ALREADY_EXISTS || e == ERROR_FILE_EXISTS  ? EEXIST
                                                                   : EACCES;
    return -1;
}

static struct timespec sf_priv_win_time(LARGE_INTEGER t) {
    int64_t ticks = t.QuadPart - INT64_C(116444736000000000);
    struct timespec r = {(time_t)(ticks / 10000000), (long)(ticks % 10000000) * 100};
    if (r.tv_nsec < 0) {
        r.tv_sec--;
        r.tv_nsec += 1000000000;
    }
    return r;
}

static int sf_priv_handle_stat(HANDLE h, sf_priv_Stat *s) {
    BY_HANDLE_FILE_INFORMATION i;
    FILE_BASIC_INFO b;
    if (!GetFileInformationByHandle(h, &i) ||
        !GetFileInformationByHandleEx(h, FileBasicInfo, &b, sizeof b))
        return sf_priv_win_error();
    uint64_t mode = (i.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ? sf_priv_symlink
                    : (i.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)   ? sf_priv_directory_type
                                                                        : sf_priv_regular;
    *s = (sf_priv_Stat){i.dwVolumeSerialNumber,
                        ((uint64_t)i.nFileIndexHigh << 32) | i.nFileIndexLow,
                        mode | ((uint64_t)i.dwFileAttributes << 8),
                        ((uint64_t)i.nFileSizeHigh << 32) | i.nFileSizeLow,
                        i.nNumberOfLinks,
                        sf_priv_win_time(b.LastWriteTime),
                        sf_priv_win_time(b.ChangeTime)};
    return 0;
}

static int sf_priv_stat_impl(const char *p, sf_priv_Stat *s, bool follow) {
    HANDLE h =
        CreateFileA(p, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    NULL, OPEN_EXISTING,
                    FILE_FLAG_BACKUP_SEMANTICS | (follow ? 0 : FILE_FLAG_OPEN_REPARSE_POINT), NULL);
    if (h == INVALID_HANDLE_VALUE)
        return sf_priv_win_error();
    int r = sf_priv_handle_stat(h, s);
    CloseHandle(h);
    return r;
}

static int sf_priv_lstat(const char *p, sf_priv_Stat *s) {
    return sf_priv_stat_impl(p, s, false);
}

static int sf_priv_stat(const char *p, sf_priv_Stat *s) {
    return sf_priv_stat_impl(p, s, true);
}

static int sf_priv_fstat(int fd, sf_priv_Stat *s) {
    return sf_priv_handle_stat((HANDLE)_get_osfhandle(fd), s);
}

static bool sf_priv_isreg(uint64_t mode) {
    return (mode & 255) == sf_priv_regular;
}

static bool sf_priv_isdir(uint64_t mode) {
    return (mode & 255) == sf_priv_directory_type;
}

static int sf_priv_open_read(const char *p) {
    HANDLE h = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return sf_priv_win_error();
    sf_priv_Stat s;
    if (sf_priv_handle_stat(h, &s) || !sf_priv_isreg(s.st_mode)) {
        CloseHandle(h);
        errno = EINVAL;
        return -1;
    }
    int fd = _open_osfhandle((intptr_t)h, _O_RDONLY | _O_BINARY | _O_NOINHERIT);
    if (fd < 0)
        CloseHandle(h);
    return fd;
}

static int sf_priv_close(int fd) {
    return _close(fd);
}

static int sf_priv_read(int fd, void *p, unsigned n) {
    return _read(fd, p, n);
}

static FILE *sf_priv_fdopen(int fd, const char *m) {
    return _fdopen(fd, m);
}

static int sf_priv_unlink(const char *p) {
    return _unlink(p);
}

static int sf_priv_mkdir(const char *p) {
    return _mkdir(p);
}

static bool sf_priv_replace(const char *a, const char *b) {
    return MoveFileExA(a, b, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

static int sf_priv_temp(char *p) {
    size_t n = strlen(p);
    if (n < 6)
        return -1;
    for (unsigned i = 0; i < 1024; i++) {
        snprintf(p + n - 6, 7, "%06lx",
                 (unsigned long)((GetCurrentProcessId() + GetTickCount() + i) & 0xffffff));
        int fd =
            _open(p, _O_CREAT | _O_EXCL | _O_RDWR | _O_BINARY | _O_NOINHERIT, _S_IREAD | _S_IWRITE);
        if (fd >= 0)
            return fd;
        if (errno != EEXIST)
            return -1;
    }
    return -1;
}

static char *sf_priv_cwd(void) {
    return sf_priv_owned_path(_getcwd(NULL, 0));
}

static char **sf_priv_environment(void) {
    return _environ;
}

static char *sf_priv_executable(const char *argv0) {
    (void)argv0;
    char *p = sf_priv_mem(NULL, 32768);
    DWORD n = GetModuleFileNameA(NULL, p, 32768);
    if (!n || n >= 32768) {
        free(p);
        return NULL;
    }
    return p;
}

#else
typedef struct stat sf_priv_Stat;
#define sf_priv_lstat lstat
#define sf_priv_stat stat
#define sf_priv_fstat fstat
#define sf_priv_isreg S_ISREG
#define sf_priv_isdir S_ISDIR
static int sf_priv_open_read(const char *p) {
    return open(p, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
}

#define sf_priv_close close
#define sf_priv_read read
#define sf_priv_fdopen fdopen
#define sf_priv_unlink unlink
static int sf_priv_mkdir(const char *p) {
    return mkdir(p, 0777);
}

static bool sf_priv_replace(const char *a, const char *b) {
    return rename(a, b) == 0;
}

#define sf_priv_temp mkstemp
static char *sf_priv_cwd(void) {
    return sf_priv_owned_path(getcwd(NULL, 0));
}

static char **sf_priv_environment(void) {
    return environ;
}

static char *sf_priv_executable(const char *argv0) {
#ifdef __linux__
    (void)argv0;
    return sf_priv_owned_path(realpath("/proc/self/exe", NULL));
#else
    return argv0 ? sf_priv_tool(argv0) : NULL;
#endif
}

#endif

/* === 2.6b — Filesystem observations === */
/* One no-follow observation, with explicit treatment of a missing parent.
   The general residual accepts ENOTDIR as absence; mutation paths do not. */
static SF_Result sf_priv_probe(const char *path, sf_priv_Stat *st, bool missing_parent) {
    SFZ_METRIC(file_probes, 1);
    if (!sf_priv_lstat(path, st))
        return SF_REUSED;
    return errno == ENOENT || (missing_parent && errno == ENOTDIR) ? SF_PENDING : SF_ERROR;
}

static bool sf_priv_regular_product(const sf_priv_Stat *st) {
    return sf_priv_isreg(st->st_mode) && st->st_nlink == 1;
}

/* Product admissibility is independent of the evidence policy. */
static SF_Result sf_priv_product_probe(const char *path, sf_priv_Stat *st) {
    SF_Result found = sf_priv_probe(path, st, false);
    return found == SF_REUSED && !sf_priv_regular_product(st) ? SF_ERROR : found;
}

/* === 2.6c — Filesystem paths and traversal === */
/* Path constructors return owned strings. Traversal rejects unsupported
   objects and propagates callback and enumeration failures. */
static bool sfz_under(const char *p, const char *root) {
    size_t n = strlen(root);
#ifdef _WIN32
    return !_strnicmp(p, root, n) && (!p[n] || p[n] == '/');
#else
    return !strncmp(p, root, n) && (!p[n] || p[n] == '/');
#endif
}
static bool sfz_relative(const char *p) {
    if (!p || !*p || *p == '/')
        return false;
#ifdef _WIN32
    if (strpbrk(p, "\\:"))
        return false;
#endif
    while (*p) {
        size_t n = strcspn(p, "/");
        if (!n || (n == 1 && *p == '.') || (n == 2 && !strncmp(p, "..", 2)))
            return false;
        p += n;
        if (*p && !*++p)
            return false;
    }
    return true;
}
static bool sfz_depname(const char *p) {
    if (!p || !*p || strpbrk(p, "\\\t\r\n"))
        return false;
#ifdef _WIN32
    if (p[0] && p[1] == ':' && p[2] == '/')
        p += 2;
#endif
    return !strchr(p, ':');
}
const char *sf_path_name(const char *p) {
    if (!p)
        return NULL;
    const char *s = strrchr(p, '/');
    return s ? s + 1 : p;
}
char *sf_path_join(const char *a, const char *b) {
    if (!a || !b)
        return NULL;
    if (!*a || !*b)
        return sfz_dup(*a ? a : b);
    while (*b == '/')
        b++;
    return sfz_cat(a, b, a[strlen(a) - 1] != '/');
}
char *sf_path_parent(const char *p) {
    if (!p || !*p)
        return NULL;
    size_t n = strlen(p);
    while (n > 1 && p[n - 1] == '/')
        n--;
#ifdef _WIN32
    if (n == 2 && p[1] == ':')
        return sfz_cat(p, "/", false);
#endif
    while (n && p[n - 1] != '/')
        n--;
    if (!n)
        return sfz_dup(".");
    while (n > 1 && p[n - 1] == '/') {
#ifdef _WIN32
        if (n == 3 && p[1] == ':')
            break;
#endif
        n--;
    }
    return sfz_slice(p, n);
}
void sf_paths_free(SF_Paths *p) {
    if (p) {
        for (size_t i = 0; i < p->n; i++)
            free(p->v[i]);
        free(p->v);
        *p = (SF_Paths){0};
    }
}
static int sfz_cmp(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}
/* Check every prefix before touching an object. Missing prefixes are fine for
   a non-mutating preflight; existing symlinks never count as directories. */
static SF_Result sfz_dirs(const char *path, bool create) {
    if (!path || !*path)
        return SF_ERROR;
    char *p = sfz_dup(path);
    size_t n = strlen(p), i = 0;
    SF_Result r = SF_REUSED;
#ifdef _WIN32
    if (strchr(p, '\\') || (p[0] == '/' && p[1] == '/')) {
        free(p);
        return SF_ERROR;
    }
    if (n >= 2 && p[1] == ':')
        i = 2;
#endif
    while (i < n && p[i] == '/')
        i++;
    for (; i < n;) {
        while (i < n && p[i] != '/')
            i++;
        char c = p[i];
        p[i] = 0;
        sf_priv_Stat st;
        SF_Result k = sf_priv_probe(p, &st, false);
        if (k == SF_REUSED && !sf_priv_isdir(st.st_mode))
            r = SF_ERROR;
        else if (k == SF_ERROR)
            r = SF_ERROR;
        else if (k == SF_PENDING) {
            if (!create) {
                r = SF_PENDING;
                break;
            }
            if ((sf_priv_mkdir(p) && errno != EEXIST) || sf_priv_lstat(p, &st) ||
                !sf_priv_isdir(st.st_mode))
                r = SF_ERROR;
            else
                r = SF_EXECUTED;
        }
        p[i] = c;
        if (r == SF_ERROR)
            break;
        while (i < n && p[i] == '/')
            i++;
    }
    free(p);
    return r;
}
static SF_Result sfz_parent(const char *p, bool create) {
    char *q = sf_path_parent(p);
    SF_Result r = sfz_dirs(q, create);
    free(q);
    return r;
}
bool sf_mkdirs(const char *p) {
    return sfz_dirs(p, true) != SF_ERROR;
}
static bool sfz_remove(const char *p) {
    return !sf_priv_unlink(p) || errno == ENOENT;
}
static SF_Result sfz_product(const char *p, sf_priv_Stat *st) {
    SF_Result parent = sfz_parent(p, false);
    if (parent != SF_REUSED)
        return parent;
    return sf_priv_product_probe(p, st);
}
/* Consecutive products often share an object directory. Borrow one verified
   prefix from the interned paths for this read-only sweep only. Never carry it
   across execution, acceptance or mutations. Always probe the actual leaf. */
typedef struct {
    const char *path;
    size_t length;
} sfz_ProductParent;
static SF_Result sfz_product_in_pass(sfz_ProductParent *parent, const char *path,
                                     sf_priv_Stat *st) {
    const char *slash = strrchr(path, '/');
    size_t length = slash ? (size_t)(slash - path) + 1 : 0;
    if (!parent->path || parent->length != length || memcmp(parent->path, path, length)) {
        SF_Result k = sfz_parent(path, false);
        parent->path = NULL;
        if (k != SF_REUSED)
            return k;
        parent->path = path;
        parent->length = length;
    }
    return sf_priv_product_probe(path, st);
}

/* Native directory source. The walk is the only recursive structural operation. */
typedef struct {
    SF_Paths a;
    const char *suffix;
    bool recursive;
} sfz_Scan;
static bool sfz_scan(void *, const char *, const sf_priv_Stat *, size_t, bool *);
static bool sfz_list(const char *p, SF_Paths *a, sfz_Scan *scan) {
#ifdef _WIN32
    char *pattern = sf_path_join(p, "*");
    WIN32_FIND_DATAA data;
    HANDLE h = FindFirstFileA(pattern, &data);
    free(pattern);
    if (h == INVALID_HANDLE_VALUE)
        return GetLastError() == ERROR_FILE_NOT_FOUND;
    do {
        if (!strcmp(data.cFileName, ".") || !strcmp(data.cFileName, ".."))
            continue;
        /* Discovery only needs the filename. Directories and reparse points
           still go through the no-follow walker. Full tree observations never
           take this shortcut and still collect identity and change times. */
        if (scan && (!scan->suffix || !strchr(scan->suffix, '/')) &&
            !(data.dwFileAttributes &
                      (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE))) {
            SFZ_METRIC(tree_entries, 1);
            size_t n = strlen(data.cFileName), m = scan->suffix ? strlen(scan->suffix) : 0;
            if (n >= m && (!m || !strcmp(data.cFileName + n - m, scan->suffix)))
                SFZ_PUSH(&scan->a, sf_path_join(p, data.cFileName));
        } else
            SFZ_PUSH(a, sfz_dup(data.cFileName));
    } while (FindNextFileA(h, &data));
    bool ok = GetLastError() == ERROR_NO_MORE_FILES;
    FindClose(h);
#else
    (void)scan;
    DIR *d = opendir(p);
    if (!d)
        return false;
    struct dirent *e;
    bool ok;
    for (;;) {
        errno = 0;
        e = readdir(d);
        if (!e) {
            ok = !errno;
            break;
        }
        if (strcmp(e->d_name, ".") && strcmp(e->d_name, ".."))
            SFZ_PUSH(a, sfz_dup(e->d_name));
    }
    if (closedir(d))
        ok = false;
#endif
    if (a->n > 1)
        qsort(a->v, a->n, sizeof *a->v, sfz_cmp);
    return ok;
}
typedef bool (*sfz_Visit)(void *, const char *, const sf_priv_Stat *, size_t, bool *);
typedef bool (*sfz_Leave)(void *, const char *);
static bool sfz_walk(const char *p, size_t depth, void *ctx, sfz_Visit visit, sfz_Leave leave) {
    SFZ_METRIC(tree_entries, 1);
    sf_priv_Stat st;
    if (sf_priv_lstat(p, &st))
        return false;
    bool dir = sf_priv_isdir(st.st_mode), descend = dir;
    if (!dir && !sf_priv_isreg(st.st_mode))
        return false;
    if (!visit(ctx, p, &st, depth, &descend))
        return false;
    if (!dir || !descend)
        return true;
    SF_Paths a = {0};
    bool ok = sfz_list(p, &a, visit == sfz_scan ? (sfz_Scan *)ctx : NULL);
    for (size_t i = 0; ok && i < a.n; i++) {
        char *q = sf_path_join(p, a.v[i]);
        ok = sfz_walk(q, depth + 1, ctx, visit, leave);
        free(q);
    }
    sf_paths_free(&a);
    return ok && (!leave || leave(ctx, p));
}

/* === 2.7 — Locking === */
/* Successful acquisition returns an owned descriptor; closing releases it. */
#ifdef _WIN32
static int sf_priv_lock(const char *p) {
    HANDLE h = CreateFileA(p, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_ALWAYS, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return -1;
    sf_priv_Stat s;
    OVERLAPPED o = {0};
    if (sf_priv_handle_stat(h, &s) || !sf_priv_isreg(s.st_mode) ||
        !LockFileEx(h, LOCKFILE_EXCLUSIVE_LOCK, 0, 1, 0, &o)) {
        CloseHandle(h);
        return -1;
    }
    int fd = _open_osfhandle((intptr_t)h, _O_RDWR | _O_BINARY | _O_NOINHERIT);
    if (fd < 0)
        CloseHandle(h);
    return fd;
}

#else
static int sf_priv_lock(const char *p) {
    int fd = open(p, O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0)
        return -1;
    struct flock l = {.l_type = F_WRLCK, .l_whence = SEEK_SET};
    int k;
    do
        k = fcntl(fd, F_SETLKW, &l);
    while (k < 0 && errno == EINTR);
    if (k < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

#endif

/* === 2.8a — Checked byte transfer and evidence encoding === */
/* Encodes physical observations, not task reuse decisions. The digest is
   accepted only after descriptor and pathname observations agree. */
typedef unsigned char sfz_Digest[32];
static void sfz_num(sf_priv_Hash *h, uint64_t v) {
    unsigned char b[8];
    for (unsigned i = 0; i < 8; i++)
        b[i] = (unsigned char)(v >> (8 * i));
    sf_priv_hash_add(h, b, 8);
}
static void sfz_text(sf_priv_Hash *h, const char *s) {
    sfz_num(h, strlen(s));
    sf_priv_hash_add(h, s, strlen(s));
}
static void sfz_stat_hash(sf_priv_Hash *h, const sf_priv_Stat *s) {
    uint64_t v[] = {s->st_dev,          s->st_ino,         s->st_mode,
                    s->st_size,         s->st_nlink,       s->st_mtim.tv_sec,
                    s->st_mtim.tv_nsec, s->st_ctim.tv_sec, s->st_ctim.tv_nsec};
    for (size_t i = 0; i < sizeof v / sizeof *v; i++)
        sfz_num(h, v[i]);
}
static bool sfz_same(const void *a, const void *b) {
    return !memcmp(a, b, 32);
}
static void sfz_stamp(const sf_priv_Stat *s, SF_Result k, sfz_Digest d) {
    sf_priv_Hash h = sf_priv_hash_init();
    sfz_num(&h, k);
    if (k == SF_REUSED)
        sfz_stat_hash(&h, s);
    sf_priv_hash_end(&h, d);
}
/* Byte transfer combines emission and hashing without an intermediate buffer. */
static bool sfz_bytes(const char *p, const sf_priv_Stat *expected, FILE *out, sfz_Digest digest) {
    int fd = sf_priv_open_read(p);
    if (fd < 0)
        return false;
    sf_priv_Stat st;
    sfz_Digest before, after;
    sfz_stamp(expected, SF_REUSED, before);
    bool ok = !sf_priv_fstat(fd, &st) && sf_priv_isreg(st.st_mode);
    if (ok) {
        sfz_stamp(&st, SF_REUSED, after);
        ok = sfz_same(before, after);
    }
    sf_priv_Hash h = sf_priv_hash_init();
    unsigned char buf[32768];
    while (ok) {
        long n = sf_priv_read(fd, buf, sizeof buf);
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0) {
            ok = false;
            break;
        }
        if (!n)
            break;
        SFZ_METRIC(transfer_bytes, (uint64_t)n);
        if (digest)
            sf_priv_hash_add(&h, buf, (size_t)n);
        if (out && fwrite(buf, 1, (size_t)n, out) != (size_t)n)
            ok = false;
    }
    if (ok) {
        ok = !sf_priv_fstat(fd, &st);
        if (ok) {
            sfz_stamp(&st, SF_REUSED, after);
            ok = sfz_same(before, after);
        }
    }
    if (sf_priv_close(fd))
        ok = false;
    if (ok) {
        ok = !sf_priv_lstat(p, &st);
        if (ok) {
            sfz_stamp(&st, SF_REUSED, after);
            ok = sfz_same(before, after);
        }
    }
    if (ok && digest)
        sf_priv_hash_end(&h, digest);
    return ok;
}

/* === 2.8b — Persistence I/O === */
/* Staging owns temporary names and streams; publish consumes both.
   Wire readers consume their stream and validate bounded bodies; writers
   retain caller-owned streams and report failures before publication. */
static FILE *sfz_stage(const char *p, char **tmp) {
    *tmp = sfz_cat(p, ".sf-tmp.XXXXXX", false);
    int fd = sf_priv_temp(*tmp);
    if (fd < 0) {
        free(*tmp);
        *tmp = NULL;
        return NULL;
    }
    FILE *f = sf_priv_fdopen(fd, "wb");
    if (!f) {
        sf_priv_close(fd);
        sfz_remove(*tmp);
        free(*tmp);
        *tmp = NULL;
    }
    return f;
}
static bool sfz_publish(FILE *f, char *tmp, const char *p, bool ok) {
    if (fclose(f))
        ok = false;
    if (ok)
        ok = sf_priv_replace(tmp, p);
    if (!ok)
        sfz_remove(tmp);
    free(tmp);
    return ok;
}
/* The streaming reader hashes the bounded body as blocks arrive. Parsing
   produces only in-memory candidates; publication of ownership/history and
   candidate use are gated by the final checksum. Legacy bodies are drained. */
typedef struct {
    size_t n, at;
#if SF_BUILD_REDUCTION_MASK & 2
    FILE *f;
    sf_priv_Hash hash;
    unsigned char block[4096];
    size_t pos, end;
#else
    unsigned char *v;
#endif
} sfz_Wire;
static bool sfz_take(sfz_Wire *w, void *out, size_t n) {
    if (n > w->n - w->at)
        return false;
#if SF_BUILD_REDUCTION_MASK & 2
    unsigned char *p = out;
    while (n) {
        if (w->pos == w->end) {
            size_t remain = w->n - w->at, len = remain < sizeof w->block ? remain : sizeof w->block;
            if (fread(w->block, 1, len, w->f) != len)
                return false;
            sf_priv_hash_add(&w->hash, w->block, len);
            w->pos = 0;
            w->end = len;
        }
        size_t k = w->end - w->pos;
        if (k > n)
            k = n;
        if (p) {
            memcpy(p, w->block + w->pos, k);
            p += k;
        }
        w->pos += k;
        w->at += k;
        n -= k;
    }
#else
    if (out)
        memcpy(out, w->v + w->at, n);
    w->at += n;
#endif
    return true;
}
/* Same checked wire scope for history and artifact manifests. */
static bool sfz_wire_begin(sfz_Wire *w, FILE *f, size_t n) {
    *w = (sfz_Wire){.n = n - 32};
    bool ok = true;
#if SF_BUILD_REDUCTION_MASK & 2
    w->f = f;
    w->hash = sf_priv_hash_init();
#else
    w->v = sf_priv_mem(NULL, n);
    ok = fread(w->v, 1, n, f) == n && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    sf_priv_Hash h = sf_priv_hash_init();
    sfz_Digest digest;
    if (ok) {
        sf_priv_hash_add(&h, w->v, n - 32);
        sf_priv_hash_end(&h, digest);
        ok = sfz_same(digest, w->v + n - 32);
    }
#endif
    return ok;
}
static bool sfz_wire_done(sfz_Wire *w, bool ok) {
#if SF_BUILD_REDUCTION_MASK & 2
    if (ok) {
        sfz_Digest expected, actual;
        ok = sfz_take(w, NULL, w->n - w->at) && fread(expected, 1, 32, w->f) == 32 &&
             fgetc(w->f) == EOF && !ferror(w->f);
        if (ok) {
            sf_priv_hash_end(&w->hash, actual);
            ok = sfz_same(expected, actual);
        }
    }
    fclose(w->f);
#else
    free(w->v);
#endif
    return ok;
}
/* Batch serialized fields before hashing and writing. The wire bytes and
   checksum are unchanged; failed batches never reach publication. */
typedef struct {
    FILE *f;
    sf_priv_Hash h;
    bool ok;
    size_t used, total;
    unsigned char block[4096];
} sfz_Writer;
static void sfz_flush(sfz_Writer *w) {
    if (!w->ok || !w->used)
        return;
    w->ok = fwrite(w->block, 1, w->used, w->f) == w->used;
    if (w->ok)
        sf_priv_hash_add(&w->h, w->block, w->used);
    w->used = 0;
}
static void sfz_write(sfz_Writer *w, const void *p, size_t n) {
    if (!w->ok)
        return;
    if (n > 64u * 1024u * 1024u - 32u - w->total) {
        w->ok = false;
        return;
    }
    w->total += n;
    const unsigned char *src = p;
    while (n && w->ok) {
        if (!w->used && n >= sizeof w->block) {
            size_t k = n - n % sizeof w->block;
            w->ok = fwrite(src, 1, k, w->f) == k;
            if (w->ok)
                sf_priv_hash_add(&w->h, src, k);
            src += k;
            n -= k;
        } else {
            size_t k = sizeof w->block - w->used;
            if (k > n)
                k = n;
            memcpy(w->block + w->used, src, k);
            w->used += k;
            src += k;
            n -= k;
            if (w->used == sizeof w->block)
                sfz_flush(w);
        }
    }
}
static bool sfz_writer_done(sfz_Writer *w) {
    sfz_flush(w);
    if (!w->ok)
        return false;
    sfz_Digest d;
    sf_priv_hash_end(&w->h, d);
    return fwrite(d, 1, 32, w->f) == 32;
}

/* === 2.8c — Domain persistence field encoding (boundary) === */
/* History and artifact field limits belong to the existing wire format,
   not to the underlying stream or hashing primitives. */
static bool sfz_get32(sfz_Wire *w, uint32_t *v) {
    return sfz_take(w, v, 4);
}
static char *sfz_getpath(sfz_Wire *w) {
    uint32_t n;
    if (!sfz_get32(w, &n) || !n || n > 65536 || n > w->n - w->at)
        return NULL;
    char *p = sf_priv_mem(NULL, (size_t)n + 1);
    if (!sfz_take(w, p, n) || memchr(p, 0, n)) {
        free(p);
        return NULL;
    }
    p[n] = 0;
    return p;
}
/* History paths are borrowed until the next read; interning copies them. */
static char *sfz_getpath_reuse(sfz_Wire *w, char **buf, size_t *cap) {
    uint32_t n;
    if (!sfz_get32(w, &n) || !n || n > 65536 || n > w->n - w->at)
        return NULL;
    /* The previous path is dead: grow geometrically without preserving it.
       Clamp to the wire limit, including the terminating NUL. */
    size_t need = (size_t)n + 1;
    if (*cap < need) {
        size_t next = *cap ? *cap : 64;
        while (next < need)
            next = next > 65537u / 2 ? 65537u : next * 2;
        free(*buf);
        *buf = sf_priv_mem(NULL, next);
        *cap = next;
    }
    if (!sfz_take(w, *buf, n) || memchr(*buf, 0, n))
        return NULL;
    (*buf)[n] = 0;
    return *buf;
}
static void sfz_write32(sfz_Writer *w, size_t v) {
    if (v > 1000000) {
        w->ok = false;
        return;
    }
    uint32_t x = (uint32_t)v;
    sfz_write(w, &x, 4);
}
static void sfz_writepath(sfz_Writer *w, const char *p) {
    size_t n = strlen(p);
    if (!n || n > 65536) {
        w->ok = false;
        return;
    }
    sfz_write32(w, n);
    sfz_write(w, p, n);
}

/* === 2.9 — Environment, working directory and tool lookup === */
/* Returned paths are owned; environment values are borrowed. Native lookup
   failures return NULL; environment and directory mutations report failure. */
static char *sfz_public(char *p) {
#ifdef _WIN32
    if (p)
        for (char *s = p; *s; s++)
            if (*s == '\\')
                *s = '/';
#endif
    return p;
}
char *sf_cwd(void) {
    return sfz_public(sf_priv_cwd());
}
bool sf_chdir(const char *p) {
    if (!p)
        return false;
#ifdef _WIN32
    return !_chdir(p);
#else
    return !chdir(p);
#endif
}
const char *sf_env_get(const char *n) {
    return n && *n && !strchr(n, '=') ? getenv(n) : NULL;
}
bool sf_env_set(const char *n, const char *v) {
    if (!n || !*n || strchr(n, '='))
        return false;
#ifdef _WIN32
    return (!v || *v) && !_putenv_s(n, v ? v : "");
#else
    return v ? !setenv(n, v, 1) : !unsetenv(n);
#endif
}
static char *sf_priv_tool(const char *p) {
    if (!p || !*p)
        return NULL;
#ifdef _WIN32
    char *q = sf_priv_mem(NULL, 32768);
    DWORD n = SearchPathA(NULL, p, ".exe", 32768, q, NULL);
    sf_priv_Stat st;
    if (n && n < 32768 && !sf_priv_stat(q, &st) && sf_priv_isreg(st.st_mode))
        return q;
    free(q);
    return NULL;
#else
    if (strchr(p, '/')) {
        sf_priv_Stat st;
        return !access(p, X_OK) && !sf_priv_stat(p, &st) && sf_priv_isreg(st.st_mode)
                   ? sf_priv_owned_path(realpath(p, NULL))
                   : NULL;
    }
    const char *s = getenv("PATH");
    if (!s)
        s = "/bin:/usr/bin";
    for (;;) {
        size_t n = strcspn(s, ":");
        char *dir = n ? sfz_slice(s, n) : sfz_dup(".");
        char *q = sf_path_join(dir, p), *r = sf_priv_tool(q);
        free(dir);
        free(q);
        if (r || !s[n])
            return r;
        s += n + 1;
    }
#endif
}
char *sf_find_tool(const char *p) {
    return sfz_public(sf_priv_tool(p));
}
char *sf_find_cc(void) {
    const char *cc = getenv("CC");
    if (cc && *cc)
        return sf_find_tool(cc);
    const char *names[] = {
#ifndef _WIN32
        "cc",
#endif
        "gcc", "clang"};
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
        char *p = sf_find_tool(names[i]);
        if (p)
            return p;
    }
    return NULL;
}

/* === 2.10 — Filesystem services and context (domain-facing) === */
SF_Result sf_copy_file(const char *a, const char *b) {
    if (!a || !sfz_relative(b) || sfz_parent(a, false) != SF_REUSED)
        return SF_ERROR;
    sf_priv_Stat x, y;
    sfz_Digest dx, dy, copy;
    if (sf_priv_lstat(a, &x) || !sf_priv_isreg(x.st_mode))
        return SF_ERROR;
    SF_Result k = sfz_product(b, &y);
    if (k == SF_ERROR)
        return k;
    if (k == SF_REUSED) {
        if (x.st_dev == y.st_dev && x.st_ino == y.st_ino)
            return SF_ERROR;
        if (!sfz_bytes(a, &x, NULL, dx) || !sfz_bytes(b, &y, NULL, dy))
            return SF_ERROR;
#ifdef _WIN32
        if (sfz_same(dx, dy))
            return SF_REUSED;
#else
        if (sfz_same(dx, dy) && (x.st_mode & 0777) == (y.st_mode & 0777))
            return SF_REUSED;
#endif
    }
    if (sfz_parent(b, true) == SF_ERROR)
        return SF_ERROR;
    char *tmp;
    FILE *f = sfz_stage(b, &tmp);
    if (!f)
        return SF_ERROR;
    bool ok =
        sfz_bytes(a, &x, f, k == SF_REUSED ? copy : NULL) && (k != SF_REUSED || sfz_same(dx, copy));
#ifndef _WIN32
    if (ok)
        ok = !fchmod(fileno(f), x.st_mode & 0777);
#endif
    return sfz_publish(f, tmp, b, ok) ? SF_EXECUTED : SF_ERROR;
}
typedef struct {
    const char *src, *dst;
    bool changed;
} sfz_Copy;
static bool sfz_copy_visit(void *v, const char *p, const sf_priv_Stat *st, size_t depth,
                           bool *dir) {
    (void)st;
    sfz_Copy *c = v;
    if (!depth && !*dir)
        return false;
    char *q = sf_path_join(c->dst, p + strlen(c->src));
    SF_Result k = *dir ? sfz_dirs(q, true) : sf_copy_file(p, q);
    free(q);
    c->changed |= k == SF_EXECUTED;
    return k != SF_ERROR;
}
SF_Result sf_copy_tree(const char *a, const char *b) {
    if (!sfz_relative(a) || !sfz_relative(b) || sfz_under(a, b) || sfz_under(b, a) ||
        sfz_parent(a, false) != SF_REUSED)
        return SF_ERROR;
    sfz_Copy c = {a, b, false};
    return sfz_walk(a, 0, &c, sfz_copy_visit, NULL) ? (c.changed ? SF_EXECUTED : SF_REUSED)
                                                    : SF_ERROR;
}
static bool sfz_delete_visit(void *ctx, const char *p, const sf_priv_Stat *st, size_t depth,
                             bool *dir) {
    (void)ctx;
    (void)st;
    (void)depth;
    return *dir || sfz_remove(p);
}
static bool sfz_delete_dir(void *ctx, const char *p) {
    (void)ctx;
#ifdef _WIN32
    return !_rmdir(p);
#else
    return !rmdir(p);
#endif
}
bool sf_remove_tree(const char *p) {
    if (!sfz_relative(p))
        return false;
    SF_Result k = sfz_parent(p, false);
    if (k != SF_REUSED)
        return k == SF_PENDING;
    sf_priv_Stat st;
    k = sf_priv_probe(p, &st, false);
    return k == SF_PENDING ||
           (k == SF_REUSED && sfz_walk(p, 0, NULL, sfz_delete_visit, sfz_delete_dir));
}
static bool sfz_scan(void *v, const char *p, const sf_priv_Stat *st, size_t depth, bool *descend) {
    sfz_Scan *s = v;
    if (!depth && !*descend)
        return false;
    if (*descend) {
        *descend = !depth || s->recursive;
        return true;
    }
    size_t n = strlen(p), m = s->suffix ? strlen(s->suffix) : 0;
    if (sf_priv_isreg(st->st_mode) && n >= m && (!m || !strcmp(p + n - m, s->suffix)))
        SFZ_PUSH(&s->a, sfz_dup(p));
    return true;
}
bool sf_sources(const char *p, const char *suffix, bool recursive, SF_Paths *out) {
    if (!out || out->v || out->n || !p || sfz_parent(p, false) != SF_REUSED)
        return false;
    sfz_Scan s = {.suffix = suffix, .recursive = recursive};
    bool ok = sfz_walk(p, 0, &s, sfz_scan, NULL);
    if (ok) {
        if (s.a.n > 1)
            qsort(s.a.v, s.a.n, sizeof *s.a.v, sfz_cmp);
        *out = s.a;
    } else
        sf_paths_free(&s.a);
    return ok;
}

/* === 3.1 — Domain realization: residual storage and ownership === */
/* Interned paths, physical observations and task identities form the
   concrete build representation. Store destruction releases owned paths
   and evidence; build destruction also releases graph and scope resources.
   These are specialized build operations, not an SF callback adapter. */
_Static_assert(SF_ERROR >= -4 && SF_PENDING <= 3, "private result field range");
_Static_assert(SF_REASON_NONE >= 0 && SF_REASON_FORCED <= 15, "private reason field range");
/* Only task-domain indices are narrowed. File IDs, CSR offsets and
   incidence counts have no task-count bound and remain size_t. */
typedef uint32_t sfz_TaskIndex;
#define SFZ_TASK_LIMIT 1000000u
_Static_assert(SFZ_TASK_LIMIT < UINT32_MAX, "task index and sentinel range");
typedef struct {
    size_t *v, n, cap;
} sfz_Ids;
typedef struct {
    char *path;
    sfz_TaskIndex owner; /* task+1; zero means external */
    /* Private flags: never addressed or serialized as a structure. */
    bool product : 1, reserved : 1, input : 1, inventory : 1, bytes : 1, seen : 1, tree : 1,
        needed : 1;
    bool transport : 1, candidate : 1, evidence_dirty : 1, changed : 1;
    signed int present : 3; /* SF_Result: -1 through 2 */
#if SF_BUILD_SEARCH_MASK & 1
    struct timespec mtime;
#else
    sf_priv_Stat stat;
#endif
    sfz_Digest stamp;
#if SF_BUILD_SEARCH_MASK & 2
    unsigned char *content;
#else
    sfz_Digest value;
#endif
} sfz_File;
typedef struct {
    sfz_File *v;
    size_t n, cap, *index, slots;
    sfz_Arena arena; /* paths, lazy byte digests and task incidences */
} sfz_Store;
static size_t sfz_key(const char *s) {
    size_t h = 2166136261u;
    while (*s)
        h = (h ^ (unsigned char)*s++) * 16777619u;
    return h;
}
/* A miss already identifies an empty slot. Rehashing known distinct IDs
   needs only an empty slot, not another string equality search. */
static size_t sfz_empty_slot(const size_t *index, size_t slots, size_t key) {
    size_t k = key & (slots - 1);
    while (index[k])
        k = (k + 1) & (slots - 1);
    return k;
}
static size_t sfz_slot(const sfz_Store *s, const char *p, size_t key) {
    size_t k = key & (s->slots - 1);
    while (s->index[k] && strcmp(s->v[s->index[k] - 1].path, p))
        k = (k + 1) & (s->slots - 1);
    return k;
}
static size_t sfz_find(const sfz_Store *s, const char *p) {
    return s->slots ? s->index[sfz_slot(s, p, sfz_key(p))] : 0;
}
static size_t sfz_id(sfz_Store *s, const char *p) {
    size_t key = sfz_key(p), k = 0;
    if (s->slots) {
        k = sfz_slot(s, p, key);
        if (s->index[k])
            return s->index[k] - 1;
    }
    if (!s->slots || s->n >= s->slots / 2) {
        if (s->slots > SIZE_MAX / 2)
            sf_priv_oom();
        free(s->index);
        s->slots = s->slots ? s->slots * 2 : 32;
        s->index = sf_priv_zero(s->slots, sizeof *s->index);
        for (size_t i = 0; i < s->n; i++)
            s->index[sfz_empty_slot(s->index, s->slots, sfz_key(s->v[i].path))] = i + 1;
        k = sfz_empty_slot(s->index, s->slots, key);
    }
    size_t i = s->n;
    SFZ_PUSH(s, ((sfz_File){.path = sfz_arena_string(&s->arena, p, "")}));
    s->index[k] = i + 1;
    return i;
}
static void sfz_store_free(sfz_Store *s) {
    sfz_release_arena(&s->arena);
    free(s->v);
    free(s->index);
}
static struct timespec sfz_mtime(const sfz_File *f) {
#if SF_BUILD_SEARCH_MASK & 1
    return f->mtime;
#else
    return f->stat.st_mtim;
#endif
}
static const unsigned char *sfz_value(const sfz_File *f) {
#if SF_BUILD_SEARCH_MASK & 2
    return f->bytes && f->present == SF_REUSED ? f->content : f->stamp;
#else
    return f->value;
#endif
}
/* A transported digest is a candidate, never an observation by itself.
   The path must be observed now; generated products are read after execution
   even when their stamp happens to match a prior candidate. */
static unsigned char *sfz_content(sfz_Store *store, sfz_File *f) {
#if SF_BUILD_SEARCH_MASK & 2
    if (!f->content)
        f->content = sfz_alloc(&store->arena, 32, 1);
    return f->content;
#else
    (void)store;
    return f->value;
#endif
}
static bool sfz_capture(sfz_Store *store, sfz_File *f, SF_Result present,
                        const sf_priv_Stat *st) {
    if (present == SF_ERROR)
        return false;
    sfz_Digest stamp;
    sfz_stamp(st, present, stamp);
    bool hit = f->transport && f->candidate && !f->seen && present == SF_REUSED &&
               sfz_same(f->stamp, stamp);
    f->present = present;
    if (present == SF_REUSED) {
#if SF_BUILD_SEARCH_MASK & 1
        f->mtime = st->st_mtim;
#else
        f->stat = *st;
#endif
    }
    memcpy(f->stamp, stamp, 32);
    if (f->bytes && present == SF_REUSED) {
        if (!sf_priv_isreg(st->st_mode))
            return false;
        if (hit) {
            SFZ_METRIC(evidence_hits, 1);
        } else {
            if (!sfz_bytes(f->path, st, NULL, sfz_content(store, f)))
                return false;
            SFZ_METRIC(evidence_reads, 1);
            if (f->transport)
                f->evidence_dirty = true;
            f->candidate = false;
        }
    } else {
        if (f->candidate)
            f->evidence_dirty = true;
        f->candidate = false;
#if !(SF_BUILD_SEARCH_MASK & 2)
        memcpy(f->value, f->stamp, 32);
#endif
    }
    f->seen = true;
    return true;
}
static bool sfz_observe(sfz_Store *store, sfz_File *f, bool refresh) {
    if (f->seen && !refresh)
        return true;
    sf_priv_Stat st;
    SF_Result k = f->owner ? sfz_product(f->path, &st) : sf_priv_probe(f->path, &st, true);
    return sfz_capture(store, f, k, &st);
}
typedef struct {
    sfz_Ids in, out;
    size_t group; /* 0 = empty; immutable ordered external incidence group */
    sfz_Digest old_action, old_result, action, result, config;
    size_t head, degree;
    bool dirty : 1, invalidated : 1, changed : 1, needed : 1, restored : 1, incidences_current : 1;
    unsigned int reason : 4; /* SF_Reason: 0 through 9 */
} sfz_Task;
/* Graph representation shares the task residual lifetime; head/degree
   are geometry, not evidence of semantic equality. */
/* A task index fits uint32_t (declaration count <= 1,000,000).
   The incidence is the original input occurrence, not a mutable pointer.
   UINT32_MAX conservatively falls back for an unrepresentable occurrence. */
#if SF_BUILD_REDUCTION_MASK & 1
typedef struct {
    uint32_t to, incidence;
} sfz_Edge;
#else
typedef struct {
    sfz_TaskIndex to;
} sfz_Edge;
#endif
typedef struct {
    sfz_Ids ids;
    size_t key;
    sfz_Digest digest;
    bool observed : 1, complete : 1, hashed : 1, checked : 1, usable : 1;
} sfz_Group;
typedef struct {
    const char *name;
    size_t id;
} sfz_Tool;
typedef struct {
    char *ssh, *cwd;
    size_t *active, capacity, next;
    bool guard_created;
} sfz_Distribution;
typedef struct {
    const SF_Profile *p;
    SF_Options o;
    sfz_Store files;
    sfz_Task *tasks;
    sfz_Edge *edges;
    size_t ne;
    sfz_TaskIndex *queue;
    sfz_Group *groups;
    size_t ng, cg, *group_index, group_slots;
    bool temporal, phases, loaded, depfiles, partial;
    size_t total;
    sfz_Digest ns, root, common, previous;
    char *lock, *cache, *guard;
    int fd;
    sfz_Distribution dist;
    sfz_Tool tools[16]; /* bounded per-epoch cache; collisions only lose reuse */
} sfz_Build;
static unsigned sfz_policy(const sfz_Build *b, size_t t, size_t i) {
    unsigned v = b->o.local && b->o.local[t] ? b->o.local[t][i] : 0;
    if (b->o.temporal.assumptions & SF_TRUSTED_TIME)
        v |= SF_INPUT_TIME;
    return v;
}
static void sfz_free(sfz_Build *b) {
    for (size_t i = 0; i < b->ng; i++)
        free(b->groups[i].ids.v);
    free(b->groups);
    free(b->group_index);
    free(b->tasks);
    free(b->edges);
    free(b->queue);
    sfz_store_free(&b->files);
    free(b->lock);
    free(b->cache);
    free(b->guard);
    free(b->dist.ssh);
    free(b->dist.cwd);
    free(b->dist.active);
    if (b->fd >= 0)
        sf_priv_close(b->fd);
}
static bool sfz_guard_overlap(const sfz_Build *b, const char *p) {
    return b->guard && (sfz_under(p, b->guard) || sfz_under(b->guard, p));
}
static bool sfz_product_name(const sfz_Build *b, const char *p) {
    return sfz_relative(p) && !sfz_guard_overlap(b, p) &&
           (!b->lock ||
            (!sfz_under(p, b->p->root) && strcmp(p, b->p->state) && strcmp(p, b->lock))) &&
           (!b->cache || (!sfz_under(p, b->cache) && !sfz_under(b->cache, p)));
}

/* === 3.2 — Domain realization: temporal investigation === */
/* Native timestamps are sufficient only under the caller's temporal premises. */
static SF_Result sfz_query(const SF_Step *t, bool ns, const unsigned char *policy) {
    if (!t || !t->no || !t->out || (t->ni && !t->in))
        return SF_ERROR;
    bool missing = false, have = false;
    struct timespec oldest = {0};
    sf_priv_Stat st;
    for (size_t i = 0; i < t->no; i++) {
        if (!t->out[i])
            return SF_ERROR;
        SF_Result k = sfz_product(t->out[i], &st);
        if (k == SF_ERROR)
            return k;
        if (k == SF_PENDING) {
            missing = true;
            continue;
        }
        if (!have || sfz_newer(oldest, st.st_mtim, ns))
            oldest = st.st_mtim;
        have = true;
    }
    for (size_t i = 0; i < t->ni; i++) {
        if (!t->in[i] || sf_priv_lstat(t->in[i], &st) || !sf_priv_isreg(st.st_mode))
            return SF_ERROR;
        if (!(policy && (policy[i] & SF_INPUT_STABLE)) && have && sfz_newer(st.st_mtim, oldest, ns))
            missing = true;
    }
    return missing ? SF_PENDING : SF_REUSED;
}
SF_Result sf_query_time(const SF_Step *t, bool ns) {
    return sfz_query(t, ns, NULL);
}

/* === 3.3 — Domain realization: source observation and context (S, R) === */
/* Tree traversal, physical stamps and hashing establish the source view.
   The environment and tool identities belong to the context, not the core.
   Observations are conditional on the filesystem and executor contracts. */
typedef struct {
    sfz_Build *b;
    sf_priv_Hash names, full;
    bool capture, need_names;
} sfz_Tree;
static bool sfz_tree_observe(void *v, const char *p, const sf_priv_Stat *st, size_t depth,
                             bool *dir) {
    sfz_Tree *t = v;
    if ((!depth && !*dir) || (t->b->depfiles && !sfz_depname(p)))
        return false;
    if (t->need_names) {
        sfz_text(&t->names, p);
        sfz_num(&t->names, *dir);
        if (*dir)
            sfz_stat_hash(&t->names, st);
    }
    sfz_text(&t->full, p);
    sfz_stat_hash(&t->full, st);
    if (t->capture) {
        if (t->b->partial) {
            size_t id = sfz_find(&t->b->files, p);
            if (!id || !t->b->files.v[id - 1].needed)
                return true;
        }
#if SF_BUILD_SEARCH_MASK & 4
        size_t found = sfz_find(&t->b->files, p);
        if (!found)
            return true;
        size_t id = found - 1;
#else
        size_t id = sfz_id(&t->b->files, p);
#endif
        sfz_File *f = t->b->files.v + id;
        if (f->owner || !sfz_capture(&t->b->files, f, SF_REUSED, st))
            return false;
        f->tree = true; /* the full tree digest covers this exact observation */
    }
    return true;
}
static bool sfz_tree_digest(sfz_Build *b, bool capture, sfz_Digest names, sfz_Digest full) {
    sfz_Tree t = {b, sf_priv_hash_init(), sf_priv_hash_init(), capture, names != NULL};
    if (sfz_parent(b->p->root, false) != SF_REUSED ||
        !sfz_walk(b->p->root, 0, &t, sfz_tree_observe, NULL))
        return sf_priv_error("unsupported depfile path or invalid source tree", b->p->root);
    if (names)
        sf_priv_hash_end(&t.names, names);
    sf_priv_hash_end(&t.full, full);
    return true;
}
/* Context identity: environment, executable, declared byte inputs and
   executor identity. No remote environment equivalence is inferred here. */
static bool sfz_common(sfz_Build *b, sfz_Digest digest) {
    sf_priv_Hash h = sf_priv_hash_init();
    char *cwd = sf_cwd();
    if (!cwd)
        return false;
    sfz_text(&h, cwd);
    free(cwd);
    for (char **e = sf_priv_environment(); *e; e++)
        sfz_text(&h, *e);
    sfz_num(&h, 0);
#if defined(__linux__) || defined(_WIN32)
    char *exe = sf_priv_executable(NULL);
    sf_priv_Stat st;
    bool ok = exe && !sf_priv_stat(exe, &st);
    free(exe);
    if (!ok)
        return false;
    sfz_stat_hash(&h, &st);
#endif
    for (size_t i = 0; i < b->o.nbytes; i++)
        sfz_text(&h, b->o.bytes[i]);
    if (b->o.executor) {
        sfz_text(&h, "sf-executor-v1");
        sfz_text(&h, b->o.executor->identity);
    }
    if (b->o.distributed) {
        const SF_Distributed *d = b->o.distributed;
        sfz_text(&h, "sf-distributed-shared-v1");
        sfz_text(&h, d->identity);
        sfz_num(&h, d->n);
        for (size_t i = 0; i < d->n; i++)
            sfz_text(&h, d->workers[i].host ? d->workers[i].host : "");
        if (b->dist.ssh) {
            sf_priv_Stat st;
            sfz_text(&h, b->dist.ssh);
            if (sf_priv_stat(b->dist.ssh, &st) || !sf_priv_isreg(st.st_mode))
                return false;
            sfz_stat_hash(&h, &st);
        }
        if (d->ssh_config) {
            sf_priv_Stat st;
            sfz_text(&h, d->ssh_config);
            if (sf_priv_stat(d->ssh_config, &st) || !sf_priv_isreg(st.st_mode))
                return false;
            sfz_stat_hash(&h, &st);
        }
    }
    sf_priv_hash_end(&h, digest);
    return true;
}
static bool sfz_config(sfz_Build *b, size_t i, sfz_Digest digest) {
    const SF_Step *t = b->p->steps + i;
    sf_priv_Hash h = sf_priv_hash_init();
    sf_priv_hash_add(&h, b->common, 32);
    for (size_t j = 0; t->argv[j]; j++)
        sfz_text(&h, t->argv[j]);
    sfz_num(&h, 0);
    const char *name = t->argv[0];
    sfz_Tool *slot = b->tools + sfz_key(name) % 16;
    if (!slot->name || strcmp(slot->name, name)) {
        char *tool = sf_find_tool(name);
        if (!tool)
            return sf_priv_error("tool not found", name);
        *slot = (sfz_Tool){name, sfz_id(&b->files, tool)};
        free(tool);
    }
    sfz_File *f = b->files.v + slot->id;
    if (f->owner || f->reserved || !sfz_observe(&b->files, f, false) || f->present != SF_REUSED)
        return false;
    sf_priv_hash_add(&h, f->stamp, 32);
    sfz_num(&h, t->ni);
    for (size_t j = 0; j < t->ni; j++) {
        sfz_text(&h, t->in[j]);
        sfz_num(&h, sfz_policy(b, i, j));
    }
    sfz_num(&h, b->o.temporal.nanoseconds);
    sfz_num(&h, t->no);
    for (size_t j = 0; j < t->no; j++)
        sfz_text(&h, t->out[j]);
    sfz_text(&h, t->depfile ? t->depfile : "");
    if (t->depfile)
        sf_priv_hash_add(&h, b->ns, 32);
    sf_priv_hash_end(&h, digest);
    return true;
}
/* The same group can be interpreted once per observation epoch. Groups
   only contain external incidences; generated inputs remain explicit. */
static bool sfz_group_observe(sfz_Build *b, size_t id, bool hash, bool *complete) {
    if (!id)
        return true;
    sfz_Group *g = b->groups + id - 1;
    if (!g->observed || (hash && !g->hashed)) {
        sf_priv_Hash h = sf_priv_hash_init();
        g->complete = true;
        if (hash)
            sfz_num(&h, g->ids.n);
        for (size_t i = 0; i < g->ids.n; i++) {
            sfz_File *f = b->files.v + g->ids.v[i];
            if (f->owner || f->reserved || !sfz_observe(&b->files, f, false))
                return false;
            g->complete &= f->present == SF_REUSED;
            if (hash) {
                sfz_text(&h, f->path);
                sf_priv_hash_add(&h, sfz_value(f), 32);
            }
        }
        if (hash) {
            sf_priv_hash_end(&h, g->digest);
            g->hashed = true;
        }
        g->observed = true;
    }
    *complete &= g->complete;
    return true;
}

/* === 3.4 — Domain realization: admissibility and residual identities (I, R) === */
/* Completeness requires present products and inputs; timestamp policies
   rely on the declared temporal premises. Action and result are distinct. */
/* Resolve the two identities independently. On an obligatory first build,
   establish all initial observations but defer hashing to acceptance. */
static bool sfz_fingerprint_project(sfz_Build *b, size_t i, bool hash, bool action, bool result,
                                    bool *complete, bool *stale) {
    if (hash)
        SFZ_METRIC(fingerprints, 1);
    sfz_Task *t = b->tasks + i;
    sf_priv_Hash a, r;
    if (hash && action)
        a = sf_priv_hash_init();
    if (hash && result)
        r = sf_priv_hash_init();
    if (hash && action) {
        sfz_text(&a, "action-8");
        sf_priv_hash_add(&a, t->config, 32);
    }
    if (hash && result) {
        sfz_text(&r, "result-8");
        sfz_num(&r, t->out.n);
    }
    *complete = true;
    *stale = false;
    struct timespec oldest = {0};
    bool have = false;
    for (size_t j = 0; j < t->out.n; j++) {
        sfz_File *f = b->files.v + t->out.v[j];
        if (!sfz_observe(&b->files, f, false))
            return false;
        if (f->present != SF_REUSED)
            *complete = false;
        else if (!have || sfz_newer(oldest, sfz_mtime(f), b->o.temporal.nanoseconds)) {
            oldest = sfz_mtime(f);
            have = true;
        }
        if (hash && result)
            sf_priv_hash_add(&r, sfz_value(f), 32);
    }
    for (size_t j = 0; j < t->in.n; j++) {
        sfz_File *f = b->files.v + t->in.v[j];
        if (!sfz_observe(&b->files, f, false))
            return false;
        if (f->present != SF_REUSED)
            *complete = false;
        unsigned policy = !f->owner ? sfz_policy(b, i, j) : 0;
        if (hash && action)
            sfz_text(&a, f->path);
        if (policy & SF_INPUT_STABLE) {
            if (f->present != SF_REUSED)
                return false;
            continue;
        }
        if ((policy & SF_INPUT_TIME) && !f->bytes) {
            if (!have || f->present != SF_REUSED ||
                sfz_newer(sfz_mtime(f), oldest, b->o.temporal.nanoseconds))
                *stale = true;
            continue;
        }
        if (hash && action)
            sf_priv_hash_add(&a, sfz_value(f), 32);
    }
    if (!sfz_group_observe(b, t->group, hash && action, complete))
        return false;
    if (hash && action) {
        sfz_num(&a, t->group != 0);
        if (t->group)
            sf_priv_hash_add(&a, b->groups[t->group - 1].digest, 32);
        sf_priv_hash_end(&a, t->action);
    }
    if (hash && result)
        sf_priv_hash_end(&r, t->result);
    return true;
}
static bool sfz_fingerprint(sfz_Build *b, size_t i, bool hash, bool *complete, bool *stale) {
    return sfz_fingerprint_project(b, i, hash, true, true, complete, stale);
}

/* === 3.5 — Domain realization: historical reuse relation (Q) === */
/* Matching digests alone do not establish admissibility or stability. */
static bool sfz_has_history(const sfz_Build *b, const sfz_Task *t) {
    static const sfz_Digest zero = {0};
    return b->loaded && (!sfz_same(t->old_action, zero) || !sfz_same(t->old_result, zero));
}
static bool sfz_matches(const sfz_Task *t) {
    return sfz_same(t->action, t->old_action) && sfz_same(t->result, t->old_result);
}
/* Dependencies supplied by composed mechanisms below: demand selection and
   discovery parsing. Neither is an independent semantic-core callback. */
static bool sfz_wanted(const sfz_Build *b, size_t i);
static bool sfz_depfile(sfz_Build *b, size_t t, const char *p);

/* === 3.6 — Domain transformation: preparation and result observation (P) === */
/* Regular-file checks, directory creation and removal prepare effects.
   Completion requires successful exit, valid discovery and observed products.
   Actual process launch and collection remain in the composed scheduler. */
/* Product preflight establishes admissibility, not successful execution. */
static bool sfz_products_ok(sfz_Build *b) {
    sfz_ProductParent parent = {0};
    for (size_t i = 0; i < b->files.n; i++)
        if (b->files.v[i].product && (!b->partial || b->files.v[i].needed)) {
            sfz_File *f = b->files.v + i;
            sf_priv_Stat st;
            SF_Result k = sfz_product_in_pass(&parent, f->path, &st);
            if (k == SF_ERROR)
                return sf_priv_error("invalid product", f->path);
            /* Reuse the preflight observation as the initial observation of real
           products; reserved depfiles are not task results. Temporal plans
           retain only their original structural preflight. */
            if (!b->temporal && f->owner && !sfz_capture(&b->files, f, k, &st))
                return false;
        }
    return true;
}
static bool sfz_prepare(sfz_Build *b, size_t i) {
    const SF_Step *t = b->p->steps + i;
    sf_priv_Stat st;
    for (size_t j = 0; j < t->ni; j++)
        if (sf_priv_lstat(t->in[j], &st) || !sf_priv_isreg(st.st_mode))
            return sf_priv_error("missing input", t->in[j]);
    for (size_t j = 0; j < t->no + (t->depfile != NULL); j++) {
        const char *p = j < t->no ? t->out[j] : t->depfile;
        if (sfz_product(p, &st) == SF_ERROR || sfz_parent(p, true) == SF_ERROR || !sfz_remove(p))
            return false;
    }
    return true;
}
static void sfz_failed(const SF_Step *t) {
    sf_priv_Stat st;
    for (size_t j = 0; j < t->no + (t->depfile != NULL); j++) {
        const char *p = j < t->no ? t->out[j] : t->depfile;
        if (sfz_product(p, &st) == SF_REUSED)
            sfz_remove(p);
    }
}
static bool sfz_refresh_products(sfz_Build *b, size_t i) {
    const SF_Step *t = b->p->steps + i;
    sf_priv_Stat st;
    bool ok = true;
    for (size_t j = 0; ok && j < t->no; j++) {
        sfz_File *f = b->files.v + b->tasks[i].out.v[j];
        if (b->temporal)
            ok = sfz_product(f->path, &st) == SF_REUSED;
        else {
            sfz_Digest prior;
            bool known = f->seen && f->present == SF_REUSED;
            if (known)
                memcpy(prior, sfz_value(f), 32);
            ok = sfz_observe(&b->files, f, true) && f->present == SF_REUSED;
            if (ok) {
                f->changed = !known || !sfz_same(prior, sfz_value(f));
                b->tasks[i].changed |= f->changed;
                if (f->changed)
                    SFZ_METRIC(changed_products, 1);
            }
        }
    }
    return ok;
}
static bool sfz_finish(sfz_Build *b, size_t i, int code) {
    const SF_Step *t = b->p->steps + i;
    bool ok = code == 0;
    sf_priv_Stat st;
    if (ok && t->depfile) {
        ok = sfz_product(t->depfile, &st) == SF_REUSED && sfz_depfile(b, i, t->depfile);
        if (!sfz_remove(t->depfile))
            ok = false;
    }
    if (ok)
        ok = sfz_refresh_products(b, i);
    /* Historical candidates are unaccepted, but may match the old checkpoint
       after reobservation. Temporal reuse has no such evidence. */
    if (!ok) {
        if (code)
            sf_priv_exit_error(t->argv[0], code);
        if (b->temporal)
            sfz_failed(t);
    }
    return ok;
}

/* === 4.1 — Dependency geometry === */
/* Unique producers, CSR occurrence ranges and topological demand closure.
   The fused declaration pass establishes admissibility before scheduling. */
/* Declaration establishes unique ownership and admissible paths. The same
   pass counts graph incidences; keep this fused traversal to preserve cost
   and failure order. CSR materialization below belongs to graph geometry. */
static bool sfz_declare(sfz_Build *b, bool commands) {
    const SF_Profile *p = b->p;
    if (!p || !p->workers || (p->n && !p->steps) || p->n > SFZ_TASK_LIMIT || (commands && !p->n))
        return false;
    b->tasks = sf_priv_zero(p->n, sizeof *b->tasks);
    if (p->root || p->state) {
        if (!b->temporal) {
            if (!sfz_relative(p->root) || !sfz_relative(p->state) || sfz_under(p->state, p->root))
                return false;
            b->lock = sfz_cat(p->state, ".lock", false);
            b->guard = sfz_cat(p->state, ".remote-pending", false);
            b->files.v = NULL;
            if (sfz_guard_overlap(b, p->root))
                return false;
            if (b->o.cache) {
                b->cache = sfz_cat(p->state, ".artifacts", false);
                if (sfz_under(b->cache, p->root) || sfz_under(p->root, b->cache))
                    return false;
            }
            size_t id = sfz_id(&b->files, p->state);
            b->files.v[id].reserved = true;
            id = sfz_id(&b->files, b->lock);
            b->files.v[id].reserved = true;
        }
    } else if (!b->temporal)
        return false;
    /* Phase: Establish unique product ownership. */
    for (size_t i = 0; i < p->n; i++) {
        const SF_Step *t = p->steps + i;
        sfz_Task *r = b->tasks + i;
        if ((commands && (!t->argv || !t->argv[0])) || !t->out || !t->no || (t->ni && !t->in) ||
            (b->temporal && t->depfile))
            return false;
        /* Declaration fixes both lengths. These slices are never grown. */
        if (t->no > SIZE_MAX / sizeof(size_t) || t->ni > SIZE_MAX / sizeof(size_t))
            return false;
        r->in.v = sfz_alloc(&b->files.arena, t->ni * sizeof(size_t), _Alignof(size_t));
        r->out.v = sfz_alloc(&b->files.arena, t->no * sizeof(size_t), _Alignof(size_t));
        r->in.cap = t->ni;
        r->out.cap = t->no;
        b->depfiles |= t->depfile != NULL;
        for (size_t j = 0; j < t->no + (t->depfile != NULL); j++) {
            const char *s = j < t->no ? t->out[j] : t->depfile;
            if (!sfz_product_name(b, s))
                return false;
            size_t id = sfz_id(&b->files, s);
            sfz_File *f = b->files.v + id;
            if (f->reserved || f->product) {
                SFZ_EVENT(.kind = SF_EVENT_DIAGNOSTIC, .diagnostic = SF_DIAG_OWNERSHIP, .task = i,
                          .related_task = f->owner, .result = SF_ERROR, .exit_code = -1,
                          .message =
                              "conflicting product ownership (each product must have one producer)",
                          .path = s);
                return false;
            }
            f->product = f->inventory = true;
            if (j < t->no) {
                f->owner = i + 1;
                r->out.v[r->out.n++] = id;
            } else
                f->reserved = true;
        }
    }
    /* Phase: Register input incidences and count outgoing edges. */
    for (size_t i = 0; i < p->n; i++) {
        const SF_Step *t = p->steps + i;
        sfz_Task *r = b->tasks + i;
        for (size_t j = 0; j < t->ni; j++) {
            const char *s = t->in[j];
            if (!s || !*s || sfz_guard_overlap(b, s) || (t->depfile && !sfz_depname(s)) ||
                (b->cache && (sfz_under(s, b->cache) || sfz_under(b->cache, s))))
                return false;
            size_t id = sfz_id(&b->files, s);
            sfz_File *f = b->files.v + id;
            unsigned pol = commands ? sfz_policy(b, i, j) : 0;
            if (f->reserved || f->owner == i + 1 || (pol & ~3u) ||
                ((pol & SF_INPUT_STABLE) && f->owner))
                return false;
            f->input = true;
            r->in.v[r->in.n++] = id;
            if (f->owner && !b->phases) {
                sfz_Task *from = b->tasks + f->owner - 1;
                if (b->ne == SIZE_MAX)
                    return false;
                from->head++;
                b->ne++;
                r->degree++;
            }
        }
    }
    /* Boundary: composed graph geometry within declaration.
       CSR: count outgoing occurrences, prefix sum, then fill backwards.
       Backward fill preserves the former prepend-list traversal order,
       including repeated inputs and distinct products of one producer. */
    if (!b->phases && b->ne) {
        if (b->ne > SIZE_MAX / sizeof *b->edges)
            return false;
        b->edges = sf_priv_mem(NULL, b->ne * sizeof *b->edges);
        size_t end = 0;
        for (size_t i = 0; i < p->n; i++) {
            end += b->tasks[i].head;
            b->tasks[i].head = end;
        }
        for (size_t i = 0; i < p->n; i++) {
            sfz_Task *r = b->tasks + i;
            for (size_t j = 0; j < r->in.n; j++) {
                size_t owner = b->files.v[r->in.v[j]].owner;
                if (!owner)
                    continue;
                size_t e = --b->tasks[owner - 1].head;
#if SF_BUILD_REDUCTION_MASK & 1
                b->edges[e] = (sfz_Edge){(uint32_t)i, j < UINT32_MAX ? (uint32_t)j : UINT32_MAX};
#else
                b->edges[e] = (sfz_Edge){i};
#endif
            }
        }
    }
    for (size_t i = 0; i < b->o.nbytes; i++) {
        const char *s = b->o.bytes[i];
        if (!s || !*s || sfz_guard_overlap(b, s) ||
            (b->cache && (sfz_under(s, b->cache) || sfz_under(b->cache, s))))
            return false;
        size_t id = sfz_id(&b->files, s);
        b->files.v[id].bytes = true;
        b->files.v[id].transport = b->o.transport_bytes;
    }
    return true;
}
/* Each producer owns [head, next producer head), or [head, ne). */
static size_t sfz_edge_end(const sfz_Build *b, size_t i) {
    return i + 1 < b->p->n ? b->tasks[i + 1].head : b->ne;
}
static bool sfz_order(sfz_Build *b) {
    size_t n = b->p->n;
    b->queue = sf_priv_zero(n, sizeof *b->queue);
    if (b->phases) {
        size_t begin = 0;
        const SF_Temporal *t = &b->o.temporal;
        if (!t->phases || !t->nphases)
            return false;
        for (size_t j = 0; j < t->nphases; j++) {
            size_t end = t->phases[j];
            if (end <= begin || end > n)
                return false;
            for (size_t i = begin; i < end; i++) {
                sfz_Task *r = b->tasks + i;
                for (size_t k = 0; k < r->in.n; k++)
                    if (b->files.v[r->in.v[k]].owner > begin)
                        return false;
            }
            begin = end;
        }
        if (begin != n)
            return false;
        for (size_t i = 0; i < n; i++)
            b->queue[i] = i;
        return true; /* strict phase order proves acyclicity */
    }
    size_t *degree = sf_priv_zero(n, sizeof *degree), tail = 0;
    for (size_t i = 0; i < n; i++) {
        degree[i] = b->tasks[i].degree;
        if (!degree[i])
            b->queue[tail++] = i;
    }
    for (size_t at = 0; at < tail; at++)
        for (size_t e = b->tasks[b->queue[at]].head, end = sfz_edge_end(b, b->queue[at]); e < end;
             e++) {
            size_t t = b->edges[e].to;
            if (!--degree[t])
                b->queue[tail++] = t;
        }
    free(degree);
    return tail == n;
}
/* Restrict by the reverse topological closure of declared product demand.
   Historical discovered incidences are external, never hidden producers. */
static bool sfz_wanted(const sfz_Build *b, size_t i) {
    return !b->partial || b->tasks[i].needed;
}
static bool sfz_demand(sfz_Build *b) {
    size_t n = b->p->n;
    b->total = n;
    if (!b->o.ntargets)
        return true;
    for (size_t j = 0; j < b->o.ntargets; j++) {
        const char *p = b->o.targets[j];
        size_t id = p ? sfz_find(&b->files, p) : 0;
        if (!id || !b->files.v[id - 1].owner)
            return sf_priv_error("unknown build target", p);
        b->tasks[b->files.v[id - 1].owner - 1].needed = true;
    }
    b->total = 0;
    for (size_t k = n; k; k--) {
        sfz_Task *t = b->tasks + b->queue[k - 1];
        if (!t->needed)
            continue;
        b->total++;
        for (size_t j = 0; j < t->in.n; j++) {
            sfz_File *f = b->files.v + t->in.v[j];
            f->needed = true;
            if (f->owner)
                b->tasks[f->owner - 1].needed = true;
        }
        for (size_t j = 0; j < t->out.n; j++)
            b->files.v[t->out.v[j]].needed = true;
        const char *dep = b->p->steps[b->queue[k - 1]].depfile;
        if (dep)
            b->files.v[sfz_find(&b->files, dep) - 1].needed = true;
    }
    b->partial = b->total != n;
    return true;
}

/* === 4.2 — Historical and temporal investigation === */
/* Discovery is external or explicitly declared; history cannot add hidden producers.
   Temporal evidence depends on the assumptions of section 3.2. */
/* Incidence factor: equality is exact ordered ID equality, not hash equality.
   Declared occurrences are interpreted separately with their local policies. */
static bool sfz_declared(const sfz_Task *t, size_t id) {
    for (size_t i = 0; i < t->in.n; i++)
        if (t->in.v[i] == id)
            return true;
    return false;
}
static size_t sfz_group_slot(const sfz_Build *b, size_t key, const sfz_Ids *ids) {
    size_t k = key & (b->group_slots - 1);
    while (b->group_index[k]) {
        const sfz_Group *g = b->groups + b->group_index[k] - 1;
        if (g->key == key && g->ids.n == ids->n &&
            !memcmp(g->ids.v, ids->v, ids->n * sizeof *ids->v))
            break;
        k = (k + 1) & (b->group_slots - 1);
    }
    return k;
}
static size_t sfz_group(sfz_Build *b, sfz_Ids ids) {
    if (!ids.n) {
        free(ids.v);
        return 0;
    }
    size_t key = 2166136261u;
    for (size_t i = 0; i < ids.n; i++)
        key = (key ^ ids.v[i]) * 16777619u;
    size_t k = 0;
    if (b->group_slots) {
        k = sfz_group_slot(b, key, &ids);
        if (b->group_index[k]) {
            size_t id = b->group_index[k];
            free(ids.v);
            return id;
        }
    }
    if (!b->group_slots || b->ng >= b->group_slots / 2) {
        if (b->group_slots > SIZE_MAX / 2)
            sf_priv_oom();
        free(b->group_index);
        b->group_slots = b->group_slots ? b->group_slots * 2 : 32;
        b->group_index = sf_priv_zero(b->group_slots, sizeof *b->group_index);
        for (size_t i = 0; i < b->ng; i++)
            b->group_index[sfz_empty_slot(b->group_index, b->group_slots, b->groups[i].key)] =
                i + 1;
        k = sfz_empty_slot(b->group_index, b->group_slots, key);
    }
    b->groups = sf_priv_reserve(b->groups, &b->cg, b->ng + 1, sizeof *b->groups, 16);
    b->groups[b->ng] = (sfz_Group){.ids = ids, .key = key};
    return b->group_index[k] = ++b->ng;
}
/* Depfile grammar: a single sf: rule, escapes and continuation separators. */
static bool sfz_depfile(sfz_Build *b, size_t t, const char *p) {
    FILE *f = fopen(p, "rb");
    if (!f)
        return false;
    char hdr[3];
    bool ok = fread(hdr, 1, 3, f) == 3 && !memcmp(hdr, "sf:", 3), end = false, any = false;
    char *word = NULL;
    size_t n = 0, cap = 0;
    sfz_Ids deps = {0};
    int ch;
    while (ok) {
        ch = fgetc(f);
        bool eof = ch == EOF;
        if (ch == '\r') {
            ch = fgetc(f);
            if (ch != '\n') {
                ok = false;
                break;
            }
        }
        if (ch == '\\') {
            ch = fgetc(f);
            if (ch == '\r')
                ch = fgetc(f);
            if (ch == '\n')
                ch = '\t';
            else if (ch == ' ' || ch == '#')
                goto literal;
            else {
                ok = false;
                break;
            }
        }
        if (eof || ch == ' ' || ch == '\t' || ch == '\n') {
            if (n) {
                any = true;
                word[n] = 0;
                ok = sfz_depname(word);
                if (ok) {
                    size_t id = sfz_id(&b->files, word);
                    sfz_File *file = b->files.v + id;
                    if (file->reserved || sfz_guard_overlap(b, file->path) ||
                        (b->cache && sfz_under(file->path, b->cache)))
                        ok = false;
                    else if (file->owner)
                        ok = sfz_declared(b->tasks + t, id);
                    if (ok)
                        ok = sfz_observe(&b->files, file, false) && file->present == SF_REUSED;
                    if (ok && !sfz_declared(b->tasks + t, id))
                        SFZ_PUSH(&deps, id);
                }
                n = 0;
            }
            if (eof)
                break;
            if (ch == '\n')
                end = true;
            continue;
        }
        if (ch == '$') {
            if (fgetc(f) != '$') {
                ok = false;
                break;
            }
        } else if (ch == '#' || !ch) {
            ok = false;
            break;
        }
    literal:
        if (end) {
            ok = false;
            break;
        }
        word = sf_priv_reserve(word, &cap, n + 2, 1, 64);
        word[n++] = (char)ch;
    }
    ok = ok && !ferror(f) && any;
    fclose(f);
    free(word);
    if (ok)
        b->tasks[t].group = sfz_group(b, deps);
    else
        free(deps.v);
    return ok;
}
/* Initial investigation: combine current residuals with historical evidence. */
/* Admission combines domain observations with history and demand. */
static bool sfz_initial(sfz_Build *b) {
    if (b->partial)
        for (size_t i = 0; i < b->p->n; i++)
            if (sfz_wanted(b, i) && b->tasks[i].group) {
                sfz_Ids *ids = &b->groups[b->tasks[i].group - 1].ids;
                for (size_t j = 0; j < ids->n; j++)
                    b->files.v[ids->v[j]].needed = true;
            }
    /* Phase: Observe source namespace and context. */
    if (!sfz_tree_digest(b, true, b->depfiles ? b->ns : NULL, b->root) || !sfz_common(b, b->common))
        return false;
    for (size_t i = 0; i < b->p->n; i++) {
        if (!sfz_wanted(b, i))
            continue;
        sfz_Task *r = b->tasks + i;
        if (!sfz_config(b, i, r->config))
            return false;
        bool obsolete = !b->p->steps[i].depfile && r->group;
        if (r->group && !obsolete) {
            sfz_Group *g = b->groups + r->group - 1;
            if (!g->checked) {
                g->usable = true;
                for (size_t j = 0; j < g->ids.n; j++) {
                    sfz_File *f = b->files.v + g->ids.v[j];
                    if (f->reserved || f->owner || sfz_guard_overlap(b, f->path) ||
                        (b->cache && sfz_under(f->path, b->cache))) {
                        g->usable = false;
                        break;
                    }
                }
                g->checked = true;
            }
            /* New generated/reserved incidences force rediscovery. A changed
               declaration is already distinguished by the configuration hash. */
            obsolete = !g->usable;
        }
        if (obsolete)
            r->group = 0;
        bool history = sfz_has_history(b, r), complete, stale;
        if (!sfz_fingerprint(b, i, history && !obsolete, &complete, &stale))
            return false;
        r->reason = obsolete          ? SF_REASON_DEPENDENCIES
                    : !history        ? SF_REASON_NO_HISTORY
                    : !complete       ? SF_REASON_MISSING
                    : stale           ? SF_REASON_STALE
                    : !sfz_matches(r) ? SF_REASON_CHANGED
                                      : SF_REASON_MATCH;
        r->dirty = r->reason != SF_REASON_MATCH;
        /* A matching action certifies discovery independently of products,
           except where input evidence relies on product-relative timestamps. */
        r->incidences_current = !r->dirty;
        if (b->o.discovery_output_independent && b->p->steps[i].depfile && history && !obsolete &&
            sfz_same(r->action, r->old_action)) {
            bool inputs = true;
            for (size_t j = 0; j < r->in.n; j++) {
                sfz_File *f = b->files.v + r->in.v[j];
                unsigned policy = f->owner ? 0 : sfz_policy(b, i, j);
                if (f->present != SF_REUSED ||
                    ((policy & SF_INPUT_TIME) && !(policy & SF_INPUT_STABLE) && !f->bytes))
                    inputs = false;
            }
            if (r->group && !b->groups[r->group - 1].complete)
                inputs = false;
            r->incidences_current |= inputs;
        }
    }
    return true;
}

/* === 4.3 — Checkpoints and session scope === */
/* Only checked history may justify reuse; partial acceptance has no global digest. */
/* Checkpoint 8: inventory, shared incidence groups, action/result pairs.
   Optional checkpoint 9 adds path, full metadata stamp, byte digest records.
   Candidates are restricted to current explicit byte policies and are never
   used before a fresh metadata observation.
   All-zero pair = no accepted task evidence; zero global = partial acceptance.
   5/6/7 inventories are accepted for migration; older digests are not reused. */
static bool sfz_load(sfz_Build *b, bool clean) {
    sf_priv_Stat st;
    SF_Result found = sfz_product(b->p->state, &st);
    if (found == SF_PENDING)
        return true;
    if (found != SF_REUSED || st.st_size < 45 || st.st_size > 64 * 1024 * 1024)
        return false;
    int fd = sf_priv_open_read(b->p->state);
    if (fd < 0)
        return false;
    FILE *f = sf_priv_fdopen(fd, "rb");
    if (!f) {
        sf_priv_close(fd);
        return false;
    }
    sfz_Wire w;
    bool ok = sfz_wire_begin(&w, f, (size_t)st.st_size), retained = false;
    char *scratch = NULL;
    size_t capacity = 0;
    char magic[13];
    ok = ok && sfz_take(&w, magic, sizeof magic) && !memcmp(magic, "SF-PROFILE-", 11) &&
         magic[12] == 0;
    int version = ok ? magic[11] - '0' : 0;
    uint32_t count = 0;
    sfz_Ids inventory = {0};
    if (ok && (version == 5 || version == 6 || version == 7 || version == 8 || version == 9)) {
        ok = sfz_get32(&w, &count) && count <= 1000000;
        for (uint32_t i = 0; ok && i < count; i++) {
            char *p = sfz_getpath_reuse(&w, &scratch, &capacity);
            ok = p && sfz_relative(p);
            if (ok)
                SFZ_PUSH(&inventory, sfz_id(&b->files, p));
        }
    } else
        ok = ok && (version == 3 || version == 4);
    if (ok && version == 7) {
        uint32_t tasks = 0;
        sfz_Digest ignored;
        ok = sfz_get32(&w, &tasks) && tasks <= 1000000 && sfz_take(&w, ignored, 32);
        for (size_t i = 0; ok && i < tasks; i++) {
            ok = sfz_take(&w, ignored, 32) && sfz_get32(&w, &count) && count <= 1000000;
            for (uint32_t j = 0; ok && j < count; j++) {
                char *p = sfz_getpath_reuse(&w, &scratch, &capacity);
                ok = p && sfz_depname(p);
            }
        }
        ok = ok && w.at == w.n;
    }
    if (ok && (version == 8 || version == 9)) {
        uint32_t groups = 0, tasks = 0;
        ok = sfz_get32(&w, &groups) && groups <= 1000000 && groups <= (w.n - w.at) / 9;
        size_t *map = ok && !clean ? sf_priv_zero((size_t)groups + 1, sizeof *map) : NULL;
        for (uint32_t i = 1; ok && i <= groups; i++) {
            sfz_Ids ids = {0};
            ok = sfz_get32(&w, &count) && count && count <= 1000000;
            for (uint32_t j = 0; ok && j < count; j++) {
                char *p = sfz_getpath_reuse(&w, &scratch, &capacity);
                ok = p && sfz_depname(p);
                if (ok && map) {
                    SFZ_PUSH(&ids, sfz_id(&b->files, p));
                }
            }
            if (ok && map)
                map[i] = sfz_group(b, ids);
            else
                free(ids.v);
        }
        ok = ok && sfz_get32(&w, &tasks) && tasks <= 1000000 && sfz_take(&w, b->previous, 32);
        bool retain = ok && !clean && tasks == b->p->n;
        for (uint32_t i = 0; ok && i < tasks; i++) {
            sfz_Digest a, r;
            uint32_t g;
            ok = sfz_take(&w, a, 32) && sfz_take(&w, r, 32) && sfz_get32(&w, &g) && g <= groups;
            if (ok && retain) {
                sfz_Task *t = b->tasks + i;
                memcpy(t->old_action, a, 32);
                memcpy(t->old_result, r, 32);
                t->group = map[g];
            }
        }
        free(map);
        if (ok && version == 9) {
            ok = sfz_get32(&w, &count) && count <= 1000000;
            for (uint32_t i = 0; ok && i < count; i++) {
                char *p = sfz_getpath_reuse(&w, &scratch, &capacity);
                sfz_Digest stamp, value;
                ok = p && sfz_relative(p) && sfz_take(&w, stamp, 32) && sfz_take(&w, value, 32);
                if (ok && !clean && b->o.transport_bytes) {
                    size_t id = sfz_find(&b->files, p);
                    if (id && b->files.v[id - 1].transport) {
                        sfz_File *file = b->files.v + id - 1;
                        if (file->candidate)
                            ok = false;
                        else {
                            memcpy(file->stamp, stamp, 32);
                            memcpy(sfz_content(&b->files, file), value, 32);
                            file->candidate = true;
                        }
                    }
                }
            }
        }
        ok = ok && w.at == w.n;
        /* This is an untrusted candidate until the final checksum below. */
        retained = retain;
    }
    ok = sfz_wire_done(&w, ok);
    b->loaded = ok && retained;
    if (ok)
        for (size_t i = 0; i < inventory.n; i++)
            b->files.v[inventory.v[i]].inventory = true;
    if (!ok || !b->loaded)
        for (size_t i = 0; i < b->p->n; i++)
            b->tasks[i].group = 0;
    if (!ok)
        for (size_t i = 0; i < b->files.n; i++)
            b->files.v[i].candidate = false;
    free(scratch);
    free(inventory.v);
    return ok;
}
static bool sfz_save(sfz_Build *b, const sfz_Digest global) {
    char *tmp;
    FILE *f = sfz_stage(b->p->state, &tmp);
    if (!f)
        return false;
    sfz_Writer w = {.f = f, .h = sf_priv_hash_init(), .ok = true};
    bool transport = b->o.transport_bytes && b->o.nbytes;
    sfz_write(&w, transport ? "SF-PROFILE-9" : "SF-PROFILE-8", 13);
    size_t count = 0;
    for (size_t i = 0; i < b->files.n; i++)
        count += b->files.v[i].inventory;
    sfz_write32(&w, count);
    for (size_t i = 0; i < b->files.n; i++)
        if (b->files.v[i].inventory)
            sfz_writepath(&w, b->files.v[i].path);
    /* Phase: Project referenced incidence groups into the checkpoint. */
    /* Persist only groups referenced by the accepted declaration. */
    size_t *map = sf_priv_zero(b->ng + 1, sizeof *map);
    count = 0;
    for (size_t i = 0; i < b->p->n; i++)
        if (b->tasks[i].group)
            map[b->tasks[i].group] = 1;
    for (size_t i = 1; i <= b->ng; i++)
        if (map[i])
            map[i] = ++count;
    sfz_write32(&w, count);
    for (size_t i = 1; i <= b->ng; i++)
        if (map[i]) {
            sfz_Ids *ids = &b->groups[i - 1].ids;
            sfz_write32(&w, ids->n);
            for (size_t j = 0; j < ids->n; j++)
                sfz_writepath(&w, b->files.v[ids->v[j]].path);
        }
    sfz_write32(&w, b->p->n);
    sfz_write(&w, global, 32);
    for (size_t i = 0; i < b->p->n; i++) {
        sfz_Task *r = b->tasks + i;
        bool preserve = !sfz_wanted(b, i) && b->loaded;
        sfz_write(&w, preserve ? r->old_action : r->action, 32);
        sfz_write(&w, preserve ? r->old_result : r->result, 32);
        sfz_write32(&w, map[r->group]);
    }
    free(map);
    if (transport) {
        count = 0;
        for (size_t i = 0; i < b->files.n; i++) {
            sfz_File *file = b->files.v + i;
            count +=
                file->transport && (file->candidate || (file->seen && file->present == SF_REUSED));
        }
        sfz_write32(&w, count);
        for (size_t i = 0; i < b->files.n; i++) {
            sfz_File *file = b->files.v + i;
            if (!file->transport ||
                (!file->candidate && (!file->seen || file->present != SF_REUSED)))
                continue;
            sfz_writepath(&w, file->path);
            sfz_write(&w, file->stamp, 32);
            sfz_write(&w, sfz_content(&b->files, file), 32);
        }
    }
    bool ok = sfz_writer_done(&w);
    return sfz_publish(f, tmp, b->p->state, ok);
}
/* One scope for build and clean. No checkpoint is trusted before its checksum. */
static bool sfz_guard_clear(const char *guard) {
    sf_priv_Stat st;
    if (!guard)
        return true;
    if (sf_priv_lstat(guard, &st) && errno == ENOENT)
        return true;
    return sf_priv_error(
        "remote work may still be active; confirm all workers stopped before removing guard",
        guard);
}
static bool sfz_lock(sfz_Build *b) {
    sf_priv_Stat st;
    if (!b->lock || sfz_product(b->lock, &st) == SF_ERROR || sfz_parent(b->lock, true) == SF_ERROR)
        return false;
    b->fd = sf_priv_lock(b->lock);
    return b->fd >= 0 && sfz_guard_clear(b->guard) && sfz_product(b->p->state, &st) != SF_ERROR;
}

/* === 4.4 — Artifact cache === */
/* Local cache: a checked manifest projects the same action and incidence
   evidence to content-addressed product blobs. Base identity excludes only the
   discovered group; the full action must match after rediscovery of that group.
   Byte-only outputs and deterministic actions are explicit caller contracts. */
static void sfz_hex(const unsigned char *v, char out[65]) {
    static const char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < 32; i++) {
        out[2 * i] = hex[v[i] >> 4];
        out[2 * i + 1] = hex[v[i] & 15];
    }
    out[64] = 0;
}
static char *sfz_cache_name(sfz_Build *b, const unsigned char *v, const char *suffix) {
    char hex[65];
    sfz_hex(v, hex);
    char *name = sfz_cat(hex, suffix, false), *path = sf_path_join(b->cache, name);
    free(name);
    return path;
}
static bool sfz_cache_base(sfz_Build *b, size_t i, sfz_Digest digest) {
    if (!b->cache)
        return false;
    sfz_Task *t = b->tasks + i;
    if (t->out.n > 1000000)
        return false;
    for (size_t j = 0; j < t->out.n; j++)
        if (!b->files.v[t->out.v[j]].bytes)
            return false;
    sf_priv_Hash h = sf_priv_hash_init();
    sfz_text(&h, "cache-base-1");
    sf_priv_hash_add(&h, t->config, 32);
    for (size_t j = 0; j < t->in.n; j++) {
        sfz_File *f = b->files.v + t->in.v[j];
        sf_priv_Stat st;
        if (!sfz_observe(&b->files, f, false) || f->present != SF_REUSED || sf_priv_lstat(f->path, &st) ||
            !sf_priv_isreg(st.st_mode))
            return false;
        sfz_text(&h, f->path);
        sf_priv_hash_add(&h, sfz_value(f), 32);
    }
    sf_priv_hash_end(&h, digest);
    return true;
}
static bool sfz_cache_copy(const char *source, const char *dest, const unsigned char *expected) {
    sf_priv_Stat st, out;
    sfz_Digest read;
    if (sfz_product(source, &st) != SF_REUSED || sfz_product(dest, &out) == SF_ERROR ||
        sfz_parent(dest, true) == SF_ERROR)
        return false;
    char *tmp;
    FILE *f = sfz_stage(dest, &tmp);
    if (!f)
        return false;
    bool ok = sfz_bytes(source, &st, f, read) && sfz_same(read, expected);
#ifndef _WIN32
    if (ok)
        ok = !fchmod(fileno(f), st.st_mode & 0777);
#endif
    return sfz_publish(f, tmp, dest, ok);
}
static bool sfz_cache_blob(sfz_Build *b, sfz_File *file) {
    sf_priv_Stat st;
    sfz_Digest actual, stamp;
    if (sfz_product(file->path, &st) != SF_REUSED)
        return false;
    sfz_stamp(&st, SF_REUSED, stamp);
    if (!sfz_same(stamp, file->stamp))
        return false;
    const unsigned char *value = sfz_value(file);
    char *name = sfz_cache_name(b, value, ".blob");
    bool ok = sfz_product(name, &st) == SF_REUSED && sfz_bytes(name, &st, NULL, actual) &&
              sfz_same(value, actual);
    if (!ok)
        ok = sfz_cache_copy(file->path, name, value);
    free(name);
    return ok;
}
typedef struct {
    sfz_Digest action, result;
    sfz_Digest *values;
    SF_Paths paths;
} sfz_Artifact;
static void sfz_artifact_free(sfz_Artifact *a) {
    free(a->values);
    sf_paths_free(&a->paths);
}
static bool sfz_cache_manifest(sfz_Build *b, const sfz_Digest base, size_t outputs,
                               sfz_Artifact *a) {
    char *name = sfz_cache_name(b, base, ".entry");
    sf_priv_Stat st;
    bool ok =
        sfz_product(name, &st) == SF_REUSED && st.st_size >= 111 && st.st_size <= 64 * 1024 * 1024;
    int fd = ok ? sf_priv_open_read(name) : -1;
    free(name);
    if (fd < 0)
        return false;
    FILE *f = sf_priv_fdopen(fd, "rb");
    if (!f) {
        sf_priv_close(fd);
        return false;
    }
    sfz_Wire w;
    ok = sfz_wire_begin(&w, f, (size_t)st.st_size);
    char magic[11];
    uint32_t n = 0;
    ok = ok && sfz_take(&w, magic, sizeof magic) && !memcmp(magic, "SF-CACHE-1", sizeof magic) &&
         sfz_take(&w, a->action, 32) && sfz_take(&w, a->result, 32) && sfz_get32(&w, &n) &&
         n == outputs && n <= (w.n - w.at) / 32;
    if (ok) {
        a->values = sf_priv_mem(NULL, outputs * sizeof *a->values);
        ok = sfz_take(&w, a->values, outputs * sizeof *a->values);
    }
    ok = ok && sfz_get32(&w, &n) && n <= 1000000 && n <= (w.n - w.at) / 5;
    for (uint32_t j = 0; ok && j < n; j++) {
        char *p = sfz_getpath(&w);
        ok = p && sfz_depname(p) && !sfz_guard_overlap(b, p) && !sfz_under(p, b->cache);
        if (ok)
            SFZ_PUSH(&a->paths, p);
        else
            free(p);
    }
    ok = sfz_wire_done(&w, ok && w.at == w.n);
    if (ok) {
        sf_priv_Hash h = sf_priv_hash_init();
        sfz_Digest result;
        sfz_text(&h, "result-8");
        sfz_num(&h, outputs);
        for (size_t j = 0; j < outputs; j++)
            sf_priv_hash_add(&h, a->values[j], 32);
        sf_priv_hash_end(&h, result);
        ok = sfz_same(result, a->result);
    }
    return ok;
}
/* Miss is not task failure. Any partially installed products are removed by
   ordinary task preparation before fallback. Only a complete verified hit
   refreshes the shared product observations and advances the frontier. */
static SF_Result sfz_cache_restore(sfz_Build *b, size_t i) {
    sfz_Task *t = b->tasks + i;
    const SF_Step *step = b->p->steps + i;
    sfz_Digest base;
    if (!sfz_cache_base(b, i, base))
        return SF_PENDING;
    sfz_Artifact a = {0};
    bool ok = sfz_cache_manifest(b, base, t->out.n, &a);
    size_t previous = t->group;
    sfz_Ids ids = {0};
    if (ok && !step->depfile && a.paths.n)
        ok = false;
    for (size_t j = 0; ok && j < a.paths.n; j++) {
        size_t id = sfz_id(&b->files, a.paths.v[j]);
        sfz_File *f = b->files.v + id;
        sf_priv_Stat st;
        ok = !f->owner && !f->reserved && !sfz_declared(t, id) && sfz_observe(&b->files, f, false) &&
             f->present == SF_REUSED && !sf_priv_lstat(f->path, &st) && sf_priv_isreg(st.st_mode);
        if (ok)
            SFZ_PUSH(&ids, id);
    }
    if (ok) {
        t->group = sfz_group(b, ids);
        ids = (sfz_Ids){0};
        bool complete, stale;
        ok = sfz_fingerprint_project(b, i, true, true, false, &complete, &stale) &&
             sfz_same(t->action, a.action);
        if (ok && t->group)
            ok = b->groups[t->group - 1].complete;
        if (ok && sfz_has_history(b, t) && sfz_same(t->old_action, a.action))
            ok = sfz_same(t->old_result, a.result);
    }
    for (size_t j = 0; ok && j < t->out.n; j++) {
        char *name = sfz_cache_name(b, a.values[j], ".blob");
        ok = sfz_cache_copy(name, b->files.v[t->out.v[j]].path, a.values[j]);
        free(name);
    }
    if (ok && step->depfile) {
        sf_priv_Stat st;
        ok = sfz_product(step->depfile, &st) != SF_ERROR && sfz_remove(step->depfile);
    }
    free(ids.v);
    if (!ok) {
        sfz_artifact_free(&a);
        t->group = previous;
        return SF_PENDING;
    }
    ok = sfz_refresh_products(b, i);
    for (size_t j = 0; ok && j < t->out.n; j++)
        ok = sfz_same(sfz_value(b->files.v + t->out.v[j]), a.values[j]);
    sfz_artifact_free(&a);
    if (!ok)
        return SF_ERROR;
    t->restored = true;
    SFZ_METRIC(cache_hits, 1);
    SFZ_EVENT(.kind = SF_EVENT_CACHE_RESTORE, .task = i, .total = b->total, .result = SF_EXECUTED,
              .path = step->out[0], .exit_code = -1);
    return SF_EXECUTED;
}
static bool sfz_cache_store(sfz_Build *b, size_t i) {
    sfz_Task *t = b->tasks + i;
    sfz_Digest base;
    if (!t->dirty || t->restored || !sfz_cache_base(b, i, base))
        return true;
    if (!sf_mkdirs(b->cache))
        return false;
    for (size_t j = 0; j < t->out.n; j++)
        if (!sfz_cache_blob(b, b->files.v + t->out.v[j]))
            return false;
    char *name = sfz_cache_name(b, base, ".entry"), *tmp = NULL;
    sf_priv_Stat st;
    FILE *f = sfz_product(name, &st) == SF_ERROR ? NULL : sfz_stage(name, &tmp);
    if (!f) {
        free(name);
        return false;
    }
    sfz_Writer w = {.f = f, .h = sf_priv_hash_init(), .ok = true};
    sfz_write(&w, "SF-CACHE-1", 11);
    sfz_write(&w, t->action, 32);
    sfz_write(&w, t->result, 32);
    sfz_write32(&w, t->out.n);
    for (size_t j = 0; j < t->out.n; j++)
        sfz_write(&w, sfz_value(b->files.v + t->out.v[j]), 32);
    sfz_Ids ids = t->group ? b->groups[t->group - 1].ids : (sfz_Ids){0};
    sfz_write32(&w, ids.n);
    for (size_t j = 0; j < ids.n; j++)
        sfz_writepath(&w, b->files.v[ids.v[j]].path);
    bool ok = sfz_writer_done(&w);
    ok = sfz_publish(f, tmp, name, ok);
    free(name);
    if (ok) {
        SFZ_METRIC(cache_stores, 1);
        SFZ_EVENT(.kind = SF_EVENT_CACHE_STORE, .task = i, .total = b->total, .result = SF_EXECUTED,
                  .path = b->p->steps[i].out[0], .exit_code = -1);
    }
    return ok;
}

/* === 4.5 — Distributed execution === */
/* The pool specializes admission, not the dependency scheduler. A durable
   shared ticket fences uncertain remote effects across coordinator sessions. */
static bool sfz_host(const char *s) {
    if (!s || !*s || *s == '-')
        return false;
    for (; *s; s++)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') ||
              strchr("._@:-", *s)))
            return false;
    return true;
}
static bool sfz_distribute_init(sfz_Build *b) {
    const SF_Distributed *d = b->o.distributed;
    if (!d)
        return true;
    if (!d->identity || !*d->identity || !d->workers || !d->n || d->n > 1024 || !b->guard)
        return false;
    bool remote = false;
    for (size_t i = 0; i < d->n; i++) {
        const SF_Worker *w = d->workers + i;
        if (!w->slots || w->slots > 1000000 || b->dist.capacity > 1000000 - w->slots ||
            (w->host && !sfz_host(w->host)))
            return false;
        for (size_t j = 0; j < i; j++) {
            const char *h = d->workers[j].host;
            if ((!h && !w->host) || (h && w->host && !strcmp(h, w->host)))
                return false;
        }
        b->dist.capacity += w->slots;
        remote |= w->host != NULL;
    }
    if (remote) {
#ifdef _WIN32
        return sf_priv_error("SSH shared-workspace workers require a POSIX coordinator", NULL);
#else
        b->dist.ssh = sf_find_tool(d->ssh ? d->ssh : "ssh");
        b->dist.cwd = sf_cwd();
        if (!b->dist.ssh || !b->dist.cwd)
            return sf_priv_error("SSH or workspace unavailable", NULL);
#endif
    } else if (d->ssh || d->ssh_config)
        return false;
    b->dist.active = sf_priv_zero(d->n, sizeof *b->dist.active);
    return true;
}
static char *sfz_remote_script(const char *cwd, const char *ticket, const SF_Step *t) {
    sfz_Script s = {0};
    sfz_script_text(&s, "cd ");
    sfz_script_quote(&s, cwd);
    sfz_script_text(&s, " && test -f ");
    sfz_script_quote(&s, ticket);
    sfz_script_text(&s, " || exit 125; export SOURCE_DATE_EPOCH=");
    sfz_script_quote(&s, sf_env_get("SOURCE_DATE_EPOCH"));
    /* Run in a child shell (no task can exit the wrapper via shell builtin).
       The wrapper acknowledges only after reaping the command. */
    sfz_script_text(&s, "; ( exec ");
    for (size_t i = 0; t->argv[i]; i++) {
        sfz_script_quote(&s, t->argv[i]);
        sfz_script_text(&s, " ");
    }
    sfz_script_text(&s, "); rc=$?; rm -- ");
    sfz_script_quote(&s, ticket);
    sfz_script_text(&s, " || exit 125; exit \"$rc\"");
    return s.v;
}
typedef struct {
    SF_Process p;
    size_t task, worker;
    double started;
    char *ticket;
#ifdef _WIN32
    char *response;
#endif
} sfz_Job;

#ifdef _WIN32
static void sfz_drop_response(sfz_Job *job) {
    if (job->response) {
        if (!sfz_remove(job->response))
            sf_priv_error("cannot remove link response file", job->response);
        free(job->response);
        job->response = NULL;
    }
}

/* Match local GCC/Clang link recipes, not arbitrary commands. Only the object
   prefix is transported via @file. Flags, including any user @files, stay
   on argv. The graph, action hash and observers retain the original argv. */
static bool sfz_long_link(const SF_Step *t, size_t *argc) {
    if (t->depfile || !t->ni || t->no != 1)
        return false;
    const char *name = t->argv[0];
    for (const char *p = name; *p; ++p)
        if (*p == '/' || *p == '\\')
            name = p + 1;
    size_t len = strlen(name);
    if (len >= 4 && !_stricmp(name + len - 4, ".exe"))
        len -= 4;
    const char *const drivers[] = {"gcc", "g++", "cc", "c++", "clang", "clang++"};
    bool match = false;
    for (size_t i = 0; i < sizeof drivers / sizeof *drivers; ++i) {
        size_t k = strlen(drivers[i]);
        if (len >= k && (len == k || name[len - k - 1] == '-') &&
            !_strnicmp(name + len - k, drivers[i], k)) {
            match = true;
            break;
        }
    }
    if (!match)
        return false;
    size_t n = 0;
    while (t->argv[n])
        ++n;
    if (n < 3 || t->ni > n - 3 || strcmp(t->argv[n - 2], "-o") ||
        strcmp(t->argv[n - 1], t->out[0]))
        return false;
    for (size_t i = 0; i < t->ni; ++i)
        if (strcmp(t->argv[i + 1], t->in[i]))
            return false;
    char *line = sf_priv_command_line(t->argv);
    bool use = line && strlen(line) >= 30000;
    free(line);
    *argc = n;
    return use;
}
#endif

static bool sfz_local_start(const SF_Step *t, sfz_Job *job) {
#ifdef _WIN32
    size_t n;
    if (sfz_long_link(t, &n)) {
        char *base = sfz_cat(t->out[0], ".rsp", false);
        FILE *f = sfz_stage(base, &job->response);
        free(base);
        if (!f)
            return sf_priv_error("cannot create link response file", t->out[0]);
        /* Project object paths use forward slashes. Double quotes preserve
           spaces and apostrophes in both GCC and Clang response files. */
        for (size_t i = 0; i < t->ni; ++i)
            fprintf(f, "\"%s\"\n", t->in[i]);
        bool ok = !ferror(f);
        if (fclose(f))
            ok = false;
        if (ok) {
            char **args = sf_priv_zero(n - t->ni + 2, sizeof *args);
            args[0] = t->argv[0];
            args[1] = sfz_cat("@", job->response, false);
            memcpy(args + 2, t->argv + t->ni + 1, (n - t->ni) * sizeof *args);
            ok = sf_process_start(&(SF_Command){.argv = args}, &job->p);
            free(args[1]);
            free(args);
        } else
            sf_priv_error("cannot write link response file", job->response);
        if (!ok)
            sfz_drop_response(job);
        return ok;
    }
#endif
    return sf_process_start(&(SF_Command){.argv = t->argv}, &job->p);
}
static const char *sfz_worker_name(const SF_Worker *w) {
    return w->host ? w->host : "local";
}
static bool sfz_distribute_start(sfz_Build *b, size_t i, const SF_Step *t, sfz_Job *job) {
    const SF_Distributed *d = b->o.distributed;
    sfz_Distribution *x = &b->dist;
    size_t best = SIZE_MAX;
    for (size_t k = 0; k < d->n; k++) {
        size_t j = (x->next + k) % d->n;
        if (x->active[j] >= d->workers[j].slots)
            continue;
        if (best == SIZE_MAX || (uint64_t)x->active[j] * d->workers[best].slots <
                                    (uint64_t)x->active[best] * d->workers[j].slots)
            best = j;
    }
    if (best == SIZE_MAX)
        return false;
    const SF_Worker *w = d->workers + best;
    bool ok;
    if (!w->host)
        ok = sfz_local_start(t, job);
    else {
        if (t->argv[0][0] == '-')
            return false;
        if (!x->guard_created) {
            if (sf_priv_mkdir(b->guard))
                return false;
            x->guard_created = true;
        }
        job->ticket = sf_path_join(b->guard, "ticket-XXXXXX");
        int fd = sf_priv_temp(job->ticket);
        if (fd < 0) {
            free(job->ticket);
            job->ticket = NULL;
            return false;
        }
        sf_priv_close(fd);
        char *script = sfz_remote_script(x->cwd, job->ticket, t);
        char *args[25];
        size_t n = 0;
        args[n++] = x->ssh;
        if (d->ssh_config) {
            args[n++] = "-F";
            args[n++] = (char *)d->ssh_config;
        }
        args[n++] = "-n";
        args[n++] = "-T";
        args[n++] = "-oBatchMode=yes";
        args[n++] = "-oStrictHostKeyChecking=yes";
        args[n++] = "-oConnectTimeout=10";
        args[n++] = "-oServerAliveInterval=10";
        args[n++] = "-oServerAliveCountMax=3";
        args[n++] = "-oClearAllForwardings=yes";
        args[n++] = "-oForwardAgent=no";
        args[n++] = "-oForwardX11=no";
        args[n++] = "--";
        args[n++] = (char *)w->host;
        args[n++] = script;
        args[n] = NULL;
        ok = sf_process_start(&(SF_Command){.argv = args}, &job->p);
        free(script);
        if (!ok) {
            sfz_remove(job->ticket);
            free(job->ticket);
            job->ticket = NULL;
        }
    }
    if (ok) {
        job->worker = best;
        x->active[best]++;
        x->next = (best + 1) % d->n;
        if (w->host)
            SFZ_METRIC(remote_dispatches, 1);
        else
            SFZ_METRIC(local_dispatches, 1);
        SFZ_EVENT(.kind = SF_EVENT_DISPATCH, .task = i, .total = b->total,
                  .workers = x->active[best], .result = SF_PENDING, .path = t->out[0],
                  .related = sfz_worker_name(w), .message = w->host ? "ssh" : "local",
                  .exit_code = -1);
    }
    return ok;
}
static bool sfz_distribute_collect(sfz_Build *b, sfz_Job *job) {
    if (!b->o.distributed)
        return true;
    b->dist.active[job->worker]--;
    if (!job->ticket)
        return true;
    sf_priv_Stat st;
    bool ack = sf_priv_lstat(job->ticket, &st) && errno == ENOENT;
    if (!ack) {
        SFZ_METRIC(remote_uncertain, 1);
        SFZ_EVENT(.kind = SF_EVENT_REMOTE_UNCERTAIN, .task = job->task, .total = b->total,
                  .result = SF_ERROR, .path = job->ticket,
                  .related = sfz_worker_name(b->o.distributed->workers + job->worker),
                  .message = "remote completion unconfirmed; workspace fenced", .exit_code = -1);
        sf_priv_error("remote completion unconfirmed", job->ticket);
    }
    free(job->ticket);
    return ack;
}
static bool sfz_distribute_close(sfz_Build *b) {
    if (!b->dist.guard_created)
        return true;
    /* Never recursively remove outstanding tickets: even a disconnected
       process may be writing shared products. Empty means acknowledged. */
    return sfz_delete_dir(NULL, b->guard) ||
           sf_priv_error("remote guard retained; verify worker termination", b->guard);
}

/* === 4.6 — Scheduling and result collection === */
/* A consumer becomes ready only after its demanded producer occurrences complete.
   Collection validates effects before propagation; remote acknowledgments fence uncertainty. */
static bool sfz_collect(sfz_Build *b, sfz_Job job, bool collected, int code) {
#ifdef _WIN32
    sfz_drop_response(&job);
#endif
    bool ack = sfz_distribute_collect(b, &job),
         ok = ack && collected && sfz_finish(b, job.task, code);
    if (ack && !collected)
        sfz_failed(b->p->steps + job.task);
    SFZ_EVENT(.kind = SF_EVENT_FINISH, .task = job.task, .total = b->partial ? b->total : b->p->n,
              .path = b->p->steps[job.task].out[0], .result = ok ? SF_EXECUTED : SF_ERROR,
              .exit_code = collected ? code : -1, .seconds = sfz_elapsed(job.started));
    if (!ok)
        sfz_diag(SF_DIAG_PROCESS,
                 collected && code ? "command failed" : "could not validate task result",
                 b->p->steps[job.task].out[0], NULL, job.task);
    return ok;
}
static void sfz_advance(sfz_Build *b, size_t i, size_t *tail, bool executed) {
    if (b->phases)
        return;
    for (size_t e = b->tasks[i].head, end = sfz_edge_end(b, i); e < end; e++) {
        sfz_Edge *edge = b->edges + e;
        size_t t = edge->to;
        if (!sfz_wanted(b, t))
            continue;
        bool changed = executed && b->tasks[i].changed;
#if SF_BUILD_REDUCTION_MASK & 1
        if (changed && edge->incidence != UINT32_MAX)
            changed = b->files.v[b->tasks[t].in.v[edge->incidence]].changed;
#endif
        b->tasks[t].invalidated |= changed;
        if (!--b->tasks[t].degree)
            b->queue[(*tail)++] = t;
    }
}
/* Collect exactly one of our active children. Never waitpid(-1) or
   install a process-wide signal handler: the caller can own other children.
   Keep the job intact until its exit status has been collected. */
static bool sfz_wait_any(sfz_Job *jobs, size_t active, size_t *index, int *code) {
    if (!active)
        return false;
    if (active == 1) {
        *index = 0;
        return sf_process_wait(&jobs[0].p, code);
    }
    for (;;) {
#ifdef _WIN32
        /* With more handles than Windows can wait on, probe every group
           before pausing. No group can block collection from another. */
        HANDLE handles[MAXIMUM_WAIT_OBJECTS];
        DWORD timeout = active <= MAXIMUM_WAIT_OBJECTS ? INFINITE : 0;
        for (size_t base = 0; base < active; base += MAXIMUM_WAIT_OBJECTS) {
            size_t left = active - base;
            DWORD n = left > MAXIMUM_WAIT_OBJECTS ? MAXIMUM_WAIT_OBJECTS : (DWORD)left;
            for (DWORD i = 0; i < n; ++i)
                handles[i] = (HANDLE)jobs[base + i].p.handle;
            DWORD result = WaitForMultipleObjects(n, handles, FALSE, timeout);
            if (result == WAIT_TIMEOUT)
                continue;
            if (result - WAIT_OBJECT_0 >= n)
                return false;
            *index = base + (result - WAIT_OBJECT_0);
            return sf_process_wait(&jobs[*index].p, code);
        }
#else
        /* POSIX has no portable blocking wait for a specified set of PIDs. */
        for (size_t i = 0; i < active; ++i) {
            bool done;
            if (!sf_process_poll(&jobs[i].p, &done, code))
                return false;
            if (done) {
                *index = i;
                return true;
            }
        }
#endif
        sfz_pause(1);
    }
}
static bool sfz_execute(sfz_Build *b, bool *ran) {
    size_t n = b->p->n, total = b->partial ? b->total : n,
           cap = b->p->workers < total ? b->p->workers : total;
    if (b->o.distributed && cap > b->dist.capacity)
        cap = b->dist.capacity;
    sfz_Job *jobs = sf_priv_zero(cap, sizeof *jobs);
    size_t active = 0, at = 0, tail = 0, phase = 0, done = 0;
    bool ok = true;
    if (b->phases)
        tail = b->o.temporal.phases[0];
    else
        for (size_t i = 0; i < n; i++)
            if (sfz_wanted(b, i) && !b->tasks[i].degree)
                b->queue[tail++] = i;
    /* Phase: Admit ready tasks and collect completed effects. */
    while (ok && (at < tail || active || done < total)) {
        while (ok && at < tail && active < cap) {
            size_t i = b->queue[at++];
            const SF_Step *t = b->p->steps + i;
            sfz_Task *r = b->tasks + i;
            bool dirty;
            if (!sfz_wanted(b, i))
                continue; /* phase range may contain undemanded tasks */
            if (b->temporal) {
                const unsigned char *pol = b->o.local ? b->o.local[i] : NULL;
                SF_Result k = sfz_query(t, b->o.temporal.nanoseconds, pol);
                ok = k != SF_ERROR;
                dirty = k == SF_PENDING;
                r->reason = dirty ? SF_REASON_TEMPORAL : SF_REASON_MATCH;
            } else {
                dirty = r->dirty;
                /* A missing or altered object can be regenerated with its
                   previously accepted bytes. Recheck the complete consumer
                   identity when its producer finishes. Never cancel forced
                   verification, obsolete discovery or a first build. */
                bool repair = b->o.nbytes && (r->reason == SF_REASON_MISSING ||
                                               r->reason == SF_REASON_CHANGED);
                if (r->invalidated && (!dirty || repair)) {
                    SFZ_METRIC(reinvestigations, 1);
                    bool complete, stale;
                    ok = sfz_fingerprint(b, i, true, &complete, &stale);
                    dirty = ok && (!complete || stale || !sfz_matches(r));
                    r->reason = !complete ? SF_REASON_MISSING
                                : stale   ? SF_REASON_STALE
                                : dirty   ? SF_REASON_CHANGED
                                          : SF_REASON_MATCH;
                }
                r->dirty = dirty;
            }
            if (!ok) {
                sfz_diag(SF_DIAG_OPERATION, "task investigation failed", t->out[0], NULL, i);
                break;
            }
            /* Phase: Reuse, restore or prepare and start an effective transformation. */
            if (!dirty) {
                SFZ_EVENT(.kind = SF_EVENT_REUSE, .task = i, .total = total,
                          .reason = SF_REASON_MATCH, .result = SF_REUSED, .exit_code = -1,
                          .path = t->out[0]);
                done++;
                sfz_advance(b, i, &tail, false);
                continue;
            }
            if (b->cache) {
                SF_Result restored = sfz_cache_restore(b, i);
                if (restored == SF_ERROR) {
                    ok = false;
                    break;
                }
                if (restored == SF_EXECUTED) {
                    *ran = true;
                    done++;
                    sfz_advance(b, i, &tail, true);
                    continue;
                }
            }
            if (!sfz_prepare(b, i)) {
                sfz_diag(SF_DIAG_OPERATION, "task preparation failed", t->out[0], NULL, i);
                ok = false;
                break;
            }
            if (sfz_observer.event != sfz_report)
                sf_priv_status("Build", t->out[0]);
            jobs[active] = (sfz_Job){.task = i, .started = sfz_clock()};
            if (!(b->o.distributed ? sfz_distribute_start(b, i, t, jobs + active)
                  : b->o.executor
                      ? b->o.executor->start(b->o.executor->user, i, t, &jobs[active].p)
                      : sfz_local_start(t, &jobs[active]))) {
                sfz_failed(t);
                sfz_diag(SF_DIAG_PROCESS, "could not start command", t->out[0], t->argv[0], i);
                ok = false;
                break;
            }
            SFZ_EVENT(.kind = SF_EVENT_START, .task = i, .total = total, .reason = r->reason,
                      .result = SF_PENDING, .exit_code = -1, .path = t->out[0], .argv = t->argv);
            active++;
            *ran = true;
        }
        if (!ok)
            break;
        /* Phase: Collect completed effects before differential propagation. */
        if (active) {
            size_t k;
            int code = -1;
            if (!sfz_wait_any(jobs, active, &k, &code)) {
                ok = sf_priv_error("cannot collect a build process", NULL);
                break;
            }
            sfz_Job job = jobs[k];
            jobs[k] = jobs[--active];
            ok = sfz_collect(b, job, true, code);
            if (ok) {
                done++;
                sfz_advance(b, job.task, &tail, true);
            }
        } else if (at == tail && done < total) {
            if (b->phases && ++phase < b->o.temporal.nphases)
                tail = b->o.temporal.phases[phase];
            else
                ok = false;
        }
    }
    /* Phase: Drain outstanding work before releasing worker resources. */
    for (size_t k = 0; k < active; k++) {
        int code = -1;
        bool collected = sf_process_wait(&jobs[k].p, &code);
        sfz_collect(b, jobs[k], collected, code);
    }
    free(jobs);
    bool released = sfz_distribute_close(b);
    return ok && done == total && released;
}

/* === 4.7 — Acceptance: composed stability and completeness (Q, I) === */
/* Reobserve source and context, check physical stamps, then establish
   complete dirty-task results. Publication remains a separate mechanism. */
static bool sfz_accept(sfz_Build *b, sfz_Digest global) {
    sfz_Digest root, common;
    if (!sfz_tree_digest(b, false, NULL, root) || !sfz_same(root, b->root) ||
        !sfz_common(b, common) || !sfz_same(common, b->common))
        return false;
    /* Phase: Revalidate tool resolution and physical observations. */
    sfz_ProductParent parent = {0};
    memset(b->tools, 0, sizeof b->tools); /* independently resolve this epoch */
    for (size_t i = 0; i < b->files.n; i++) {
        sfz_File *f = b->files.v + i;
        if (!f->seen || f->tree)
            continue;
        sf_priv_Stat st;
        sfz_Digest stamp;
        SF_Result k = f->owner ? sfz_product_in_pass(&parent, f->path, &st)
                               : sf_priv_probe(f->path, &st, true);
        if (k == SF_ERROR)
            return false;
        sfz_stamp(&st, k, stamp);
        if (!sfz_same(stamp, f->stamp))
            return sf_priv_error("session changed", f->path);
    }
    /* Phase: Check demanded task results and accumulate accepted identities. */
    sf_priv_Hash h;
    if (!b->partial) {
        h = sf_priv_hash_init();
        sf_priv_hash_add(&h, b->root, 32);
        sf_priv_hash_add(&h, b->common, 32);
        sfz_num(&h, b->p->n);
    }
    for (size_t i = 0; i < b->p->n; i++) {
        if (!sfz_wanted(b, i))
            continue;
        sfz_Task *r = b->tasks + i;
        bool complete, stale;
        if (!sfz_config(b, i, common) || !sfz_same(common, r->config))
            return false;
        /* A reused task was already complete/current at admission. A newly
           executed task may be backdated; stale forbids future temporal reuse,
           not acceptance of the execution under the historical contract. */
        /* A restored action was computed after all declared producers completed.
           External group observations are not refreshed; acceptance independently
           checks physical stamps and configuration before transporting the action. */
        if (r->dirty &&
            (!sfz_fingerprint_project(b, i, true, !r->restored, true, &complete, &stale) ||
             !complete))
            return false;
        if (!b->partial) {
            sf_priv_hash_add(&h, r->action, 32);
            sf_priv_hash_add(&h, r->result, 32);
        }
    }
    /* Phase: Finalize the accepted projection. */
    /* A partial acceptance never claims a whole-profile digest. */
    if (b->partial)
        memset(global, 0, 32);
    else
        sf_priv_hash_end(&h, global);
    return true;
}

/* === 5.1 — Services: clean ===
   Uses graph declaration, session locking and historical inventory. */
bool sf_clean(const SF_Profile *p) {
    if (!p)
        return false;
    double start = sfz_clock();
    sfz_Build b = {.p = p, .temporal = !p->root && !p->state, .fd = -1};
    bool ok = sfz_declare(&b, false) && sfz_order(&b);
    if (ok && !b.temporal)
        ok = sfz_lock(&b) && sfz_load(&b, true);
    if (!ok && p->state)
        sf_priv_error("checkpoint invalid or profile rejected", p->state);
    for (size_t i = 0; ok && i < b.files.n; i++) {
        sfz_File *f = b.files.v + i;
        sf_priv_Stat st;
        if (f->inventory)
            ok = sfz_product_name(&b, f->path) && (!f->input || f->owner) &&
                 sfz_product(f->path, &st) != SF_ERROR;
    }
    for (size_t i = 0; ok && i < b.files.n; i++)
        if (b.files.v[i].inventory)
            ok = sfz_remove(b.files.v[i].path);
    if (ok && !b.temporal)
        ok = sfz_remove(p->state);
    sfz_free(&b);
    if (ok)
        sf_priv_status("Clean completed", p->state);
    if (!ok)
        sfz_diag(SF_DIAG_OPERATION, "clean failed", p->state, NULL, SIZE_MAX);
    SFZ_EVENT(.kind = SF_EVENT_CLEAN, .task = SIZE_MAX, .path = p->state,
              .result = ok ? SF_EXECUTED : SF_ERROR, .exit_code = -1,
              .seconds = sfz_elapsed(start));
    return ok;
}

/* === 5.2 — Services: inspection and structural analysis ===
   Projects graph facts and structural bounds without executing tasks. */
/* Both views project the same interned declarations. Only certified, nonconditional incidences enter the current view. */
static sfz_Ids sfz_current_group(const sfz_Build *b, const sfz_Task *t, bool current) {
    return current && t->incidences_current && b->loaded && t->group ? b->groups[t->group - 1].ids
                                                                     : (sfz_Ids){0};
}
static bool sfz_project_facts(sfz_Build *b, SF_Inspection q, const char *path, SF_FactVisitor visit,
                              void *user, bool current) {
    const SF_Profile *p = b->p;
    bool ok = true;
    if (q == SF_INSPECT_ORPHANS) {
        if (!b->temporal)
            ok = sfz_load(b, true);
        for (size_t i = 0; ok && i < b->files.n; i++) {
            sfz_File *f = b->files.v + i;
            if (f->inventory && !f->product)
                ok = visit(user, &(SF_Fact){SF_FACT_ORPHAN, SIZE_MAX, SIZE_MAX, f->path});
        }
    } else if (q == SF_INSPECT_IMPACT) {
        bool bounds = current && b->o.impact_bounds;
        bool *affected = sf_priv_zero(p->n, sizeof *affected);
        bool *possible = bounds ? sf_priv_zero(p->n, sizeof *possible) : NULL;
        size_t found = sfz_find(&b->files, path), owner = found ? b->files.v[found - 1].owner : 0;
        if (owner) {
            affected[owner - 1] = true;
            if (bounds)
                possible[owner - 1] = true;
        }
        for (size_t k = 0; ok && k < p->n; k++) {
            size_t i = b->queue[k];
            sfz_Task *t = b->tasks + i;
            sfz_Ids groups[] = {t->in, sfz_current_group(b, t, current)};
            /* Generated inputs must be explicit. An unresolved depfile can
               discover any admissible external path, including unseen paths. */
            if (bounds && !owner && p->steps[i].depfile && !t->incidences_current)
                possible[i] = true;
            for (size_t g = 0; g < 2; g++)
                for (size_t j = 0; j < groups[g].n; j++) {
                    size_t id = groups[g].v[j], up = b->files.v[id].owner;
                    affected[i] |= (found && id == found - 1) || (up && affected[up - 1]);
                    if (bounds)
                        possible[i] |= (found && id == found - 1) || (up && possible[up - 1]);
                }
            if (affected[i] || bounds)
                ok = visit(user, &(SF_Fact){affected[i]   ? SF_FACT_IMPACT
                                            : possible[i] ? SF_FACT_IMPACT_POSSIBLE
                                                          : SF_FACT_IMPACT_EXCLUDED,
                                            i, SIZE_MAX, p->steps[i].out[0]});
        }
        free(possible);
        free(affected);
    } else {
        size_t found = q == SF_INSPECT_CONSUMERS ? sfz_find(&b->files, path) : 0;
        if (q == SF_INSPECT_CONSUMERS && !found)
            return true;
        for (size_t i = 0; ok && i < p->n; i++) {
            sfz_Task *t = b->tasks + i;
            if (q != SF_INSPECT_CONSUMERS)
                for (size_t j = 0; ok && j < t->out.n; j++)
                    ok = visit(user,
                               &(SF_Fact){SF_FACT_PRODUCT, i, i, b->files.v[t->out.v[j]].path});
            if (q != SF_INSPECT_TARGETS) {
                sfz_Ids groups[] = {t->in, sfz_current_group(b, t, current)};
                for (size_t g = 0; ok && g < 2; g++)
                    for (size_t j = 0; ok && j < groups[g].n; j++) {
                        sfz_File *f = b->files.v + groups[g].v[j];
                        if (q == SF_INSPECT_CONSUMERS && groups[g].v[j] != found - 1)
                            continue;
                        ok = visit(user, &(SF_Fact){g ? SF_FACT_DISCOVERED : SF_FACT_INPUT, i,
                                                    f->owner ? f->owner - 1 : SIZE_MAX, f->path});
                    }
            }
        }
    }
    return ok;
}
bool sf_inspect(const SF_Profile *p, SF_Inspection q, const char *path, SF_FactVisitor visit,
                void *user) {
    if (!p || !visit || q < SF_INSPECT_TARGETS || q > SF_INSPECT_ORPHANS ||
        ((q == SF_INSPECT_CONSUMERS || q == SF_INSPECT_IMPACT) && (!path || !*path)))
        return false;
    sfz_Build b = {.p = p, .temporal = !p->root && !p->state, .fd = -1};
    bool ok = sfz_declare(&b, false) && sfz_order(&b) &&
              sfz_project_facts(&b, q, path, visit, user, false);
    sfz_free(&b);
    return ok;
}
/* Structure-only analysis is a projection of the same interned incidences.
   Compare normalized command shapes, not semantic equivalence. */
typedef struct {
    sfz_Digest digest;
    sfz_TaskIndex task;
} sfz_Shape;
static int sfz_shape_cmp(const void *a, const void *b) {
    const sfz_Shape *x = a, *y = b;
    int c = memcmp(x->digest, y->digest, 32);
    return c ? c : x->task < y->task ? -1 : x->task > y->task;
}
static void sfz_shape(const SF_Step *t, sfz_Digest digest) {
    sf_priv_Hash h = sf_priv_hash_init();
    sfz_text(&h, "shape-1");
    sfz_num(&h, t->ni);
    for (size_t j = 0; j < t->ni; j++)
        sfz_text(&h, t->in[j]);
    sfz_num(&h, t->no);
    sfz_num(&h, t->depfile != NULL);
    for (size_t j = 0; t->argv[j]; j++) {
        size_t k = 0;
        while (k < t->no && strcmp(t->argv[j], t->out[k]))
            k++;
        if (k < t->no) {
            sfz_num(&h, 1);
            sfz_num(&h, k);
        } else if (t->depfile && !strcmp(t->argv[j], t->depfile))
            sfz_num(&h, 2);
        else {
            sfz_num(&h, 3);
            sfz_text(&h, t->argv[j]);
        }
    }
    sfz_num(&h, 0);
    sf_priv_hash_end(&h, digest);
}
bool sf_analyze(const SF_Profile *p, const char *const *targets, size_t ntargets, bool similarity,
                SF_Analysis *summary, SF_AnalysisVisitor visit, void *user) {
    if (!p || !summary || (ntargets && !targets))
        return false;
    *summary = (SF_Analysis){0};
    sfz_Build b = {.p = p,
                   .o = {.targets = targets, .ntargets = ntargets},
                   .temporal = !p->root && !p->state,
                   .fd = -1};
    bool ok = sfz_declare(&b, similarity) && sfz_order(&b) && sfz_demand(&b);
    if (!ok) {
        sfz_free(&b);
        return false;
    }
    size_t n = p->n, used = 0;
    summary->tasks = b.total;
    sfz_TaskIndex *level = sf_priv_zero(n, sizeof *level),
                  *tail = visit ? sf_priv_zero(n, sizeof *tail) : NULL,
                  *width = sf_priv_zero(n + 1, sizeof *width);
    sfz_TaskIndex *similar = similarity ? sf_priv_mem(NULL, n * sizeof *similar) : NULL;
    sfz_Shape *shapes = similarity ? sf_priv_zero(b.total, sizeof *shapes) : NULL;
    for (size_t k = 0; k < n; k++) {
        size_t i = b.queue[k];
        if (!sfz_wanted(&b, i))
            continue;
        size_t l = 1;
        sfz_Task *t = b.tasks + i;
        for (size_t j = 0; j < t->in.n; j++) {
            size_t owner = b.files.v[t->in.v[j]].owner;
            if (owner) {
                summary->generated_incidences++;
                size_t x = level[owner - 1] + 1;
                if (x > l)
                    l = x;
            }
        }
        level[i] = l;
        if (l > summary->critical_steps)
            summary->critical_steps = l;
        if (++width[l] > summary->widest_level)
            summary->widest_level = width[l];
        if (similarity) {
            similar[i] = UINT32_MAX;
            shapes[used].task = i;
            sfz_shape(p->steps + i, shapes[used++].digest);
        }
    }
    for (size_t k = visit ? n : 0; k; k--) {
        size_t i = b.queue[k - 1];
        if (!sfz_wanted(&b, i))
            continue;
        if (!tail[i])
            tail[i] = 1;
        sfz_Task *t = b.tasks + i;
        for (size_t j = 0; j < t->in.n; j++) {
            size_t owner = b.files.v[t->in.v[j]].owner;
            if (owner && tail[owner - 1] < tail[i] + 1)
                tail[owner - 1] = tail[i] + 1;
        }
    }
    summary->lower_bound_steps = b.total / p->workers + (b.total % p->workers != 0);
    if (summary->critical_steps > summary->lower_bound_steps)
        summary->lower_bound_steps = summary->critical_steps;
    if (similarity && used) {
        qsort(shapes, used, sizeof *shapes, sfz_shape_cmp);
        for (size_t i = 1, first = 0; i < used; i++) {
            if (memcmp(shapes[first].digest, shapes[i].digest, 32))
                first = i;
            else {
                similar[shapes[i].task] = shapes[first].task;
                summary->duplicate_candidates++;
            }
        }
    }
    for (size_t k = 0; ok && visit && k < n; k++) {
        size_t i = b.queue[k];
        if (!sfz_wanted(&b, i))
            continue;
        SF_TaskAnalysis row = {i,
                               level[i],
                               tail[i],
                               similarity && similar[i] != UINT32_MAX ? (size_t)similar[i]
                                                                      : SIZE_MAX,
                               level[i] + tail[i] - 1 == summary->critical_steps,
                               p->steps + i};
        ok = visit(user, &row);
    }
    free(level);
    free(tail);
    free(width);
    free(similar);
    free(shapes);
    sfz_free(&b);
    return ok;
}

/* === 5.3 — Services: plan and build orchestration ===
   Composes investigation, scheduling and acceptance under session scope. */
static SF_Result sfz_plan(sfz_Build *b) {
    bool pending = false;
    for (size_t k = 0; k < b->p->n; k++) {
        size_t i = b->queue[k];
        if (!sfz_wanted(b, i))
            continue;
        sfz_Task *r = b->tasks + i;
        const SF_Step *t = b->p->steps + i;
        bool conditional = false;
        for (size_t j = 0; j < r->in.n; j++) {
            size_t owner = b->files.v[r->in.v[j]].owner;
            if (owner && b->tasks[owner - 1].dirty)
                conditional = true;
        }
        if (conditional) {
            r->dirty = true;
            r->incidences_current = false;
            r->reason = SF_REASON_CONDITIONAL;
        } else if (b->temporal) {
            SF_Result q =
                sfz_query(t, b->o.temporal.nanoseconds, b->o.local ? b->o.local[i] : NULL);
            if (q == SF_ERROR)
                return SF_ERROR;
            r->dirty = q == SF_PENDING;
            r->reason = r->dirty ? SF_REASON_TEMPORAL : SF_REASON_MATCH;
        }
        pending |= r->dirty;
        SFZ_EVENT(.kind = SF_EVENT_PLAN, .task = i, .total = b->total, .reason = r->reason,
                  .result = r->dirty ? SF_PENDING : SF_REUSED, .exit_code = -1, .path = t->out[0]);
        if (b->o.provenance) {
            bool history = sfz_has_history(b, r);
            const char **paths = NULL;
            size_t n = 0;
            if (history && r->group) {
                sfz_Ids *ids = &b->groups[r->group - 1].ids;
                n = ids->n;
                paths = sf_priv_mem(NULL, n * sizeof *paths);
                for (size_t j = 0; j < n; j++)
                    paths[j] = b->files.v[ids->v[j]].path;
            }
            SF_Provenance row = {i,
                                 t,
                                 history,
                                 !r->dirty,
                                 history ? r->old_action : NULL,
                                 history ? r->old_result : NULL,
                                 paths,
                                 n,
                                 (unsigned)r->reason,
                                 r->incidences_current};
            bool ok = b->o.provenance(b->o.provenance_user, &row);
            free(paths);
            if (!ok)
                return SF_ERROR;
        }
    }
    if (b->o.inspect && !sfz_project_facts(b, b->o.inspection, b->o.inspect_path, b->o.inspect,
                                           b->o.inspect_user, true))
        return SF_ERROR;
    return pending ? SF_PENDING : SF_REUSED;
}
static bool sfz_phase(const char *name, double start, bool ok) {
    SFZ_EVENT(.kind = SF_EVENT_PHASE, .task = SIZE_MAX, .message = name,
              .seconds = sfz_elapsed(start), .result = ok ? SF_EXECUTED : SF_ERROR,
              .exit_code = -1);
    return ok;
}
/* Byte reproducibility is a second projection of two accepted executions.
   Compare only stable external context and actual demanded output bytes, never
   result metadata that necessarily changes when products are recreated. */
typedef struct {
    bool second;
    sfz_Digest context, products;
} sfz_Verification;
static bool sfz_verify_snapshot(sfz_Build *b, sfz_Verification *v) {
    sf_priv_Hash c = sf_priv_hash_init(), h = sf_priv_hash_init();
    sfz_Digest context, products;
    sfz_text(&c, "verify-context-1");
    sf_priv_hash_add(&c, b->root, 32);
    sf_priv_hash_add(&c, b->common, 32);
    sfz_text(&h, "verify-products-1");
    sfz_num(&h, b->total);
    for (size_t i = 0; i < b->p->n; i++)
        if (sfz_wanted(b, i)) {
            sfz_Task *t = b->tasks + i;
            sfz_num(&c, i);
            sf_priv_hash_add(&c, t->config, 32);
            for (size_t j = 0; j < t->in.n; j++) {
                sfz_File *f = b->files.v + t->in.v[j];
                if (!f->owner) {
                    sfz_text(&c, f->path);
                    sf_priv_hash_add(&c, f->stamp, 32);
                }
            }
            sfz_Ids ids = t->group ? b->groups[t->group - 1].ids : (sfz_Ids){0};
            sfz_num(&c, ids.n);
            for (size_t j = 0; j < ids.n; j++) {
                sfz_File *f = b->files.v + ids.v[j];
                sfz_text(&c, f->path);
                sf_priv_hash_add(&c, f->stamp, 32);
            }
            sfz_num(&h, i);
            sfz_num(&h, t->out.n);
            for (size_t j = 0; j < t->out.n; j++) {
                sfz_File *f = b->files.v + t->out.v[j];
                sfz_Digest digest, stamp;
                sf_priv_Stat st;
                if (sfz_product(f->path, &st) != SF_REUSED)
                    return false;
                sfz_stamp(&st, SF_REUSED, stamp);
                if (!sfz_same(stamp, f->stamp))
                    return false;
                if (f->bytes)
                    memcpy(digest, sfz_value(f), 32);
                else if (!sfz_bytes(f->path, &st, NULL, digest))
                    return false;
                sfz_text(&h, f->path);
                sf_priv_hash_add(&h, digest, 32);
            }
        }
    sf_priv_hash_end(&c, context);
    sf_priv_hash_end(&h, products);
    if (!v->second) {
        memcpy(v->context, context, 32);
        memcpy(v->products, products, 32);
        return true;
    }
    bool same_context = sfz_same(v->context, context),
         same_products = sfz_same(v->products, products), ok = same_context && same_products;
    SFZ_EVENT(.kind = SF_EVENT_VERIFY, .task = SIZE_MAX, .total = b->total,
              .result = ok ? SF_EXECUTED : SF_ERROR,
              .message = !same_context    ? "verification context changed"
                         : !same_products ? "different product bytes"
                                          : "identical product bytes",
              .exit_code = -1);
    if (!ok)
        sfz_diag(SF_DIAG_ACCEPTANCE,
                 same_context ? "reproducibility mismatch" : "verification context changed",
                 b->p->state, NULL, SIZE_MAX);
    return ok;
}
static SF_Result sfz_build_inner(const SF_Profile *p, SF_Options o, size_t *total,
                                 sfz_Verification *verify) {
    if (!p || !p->steps || !p->n || !p->workers || (o.nbytes && !o.bytes) ||
        (o.ntargets && !o.targets) || (o.temporal.assumptions & ~(unsigned)SF_TEMPORAL_ASSUMPTIONS))
        return SF_ERROR;
    if ((o.inspect &&
         (!o.plan || o.ntargets || o.temporal.assumptions || o.inspection < SF_INSPECT_GRAPH ||
          o.inspection > SF_INSPECT_IMPACT ||
          ((o.inspection != SF_INSPECT_GRAPH) && (!o.inspect_path || !*o.inspect_path)))) ||
        (o.provenance && !o.plan) ||
        (o.executor && (!o.executor->start || !o.executor->identity || !*o.executor->identity ||
                        o.temporal.assumptions)) ||
        (o.cache && (!o.nbytes || o.local || o.temporal.assumptions)) ||
        (o.distributed && (o.executor || o.local || o.temporal.assumptions)))
        return SF_ERROR;
    unsigned base = SF_EXTERNAL_ASSUMPTIONS & ~(unsigned)SF_TRUSTED_TIME;
    sfz_Build b = {
        .p = p, .o = o, .temporal = !o.nbytes && (o.temporal.assumptions & base) == base, .fd = -1};
    for (size_t i = 0; i < o.nbytes; i++)
        if (!sfz_relative(o.bytes[i]))
            return SF_ERROR;
    for (size_t i = 0; i < p->n; i++) {
        if (p->steps[i].ni && !p->steps[i].in)
            return SF_ERROR;
        for (size_t j = 0; j < p->steps[i].ni; j++) {
            unsigned k = sfz_policy(&b, i, j);
            if (k & ~3u)
                return SF_ERROR;
            if (!k)
                b.temporal = false;
        }
        if (p->steps[i].depfile && b.temporal) {
            if (!o.local &&
                (o.temporal.assumptions & SF_EXTERNAL_ASSUMPTIONS) == SF_EXTERNAL_ASSUMPTIONS)
                return SF_ERROR;
            b.temporal = false;
        }
    }
    b.phases = b.temporal && !o.local && (o.temporal.assumptions & SF_VALID_PHASES);
    if (!b.temporal && !o.local && !o.nbytes)
        b.o.temporal = (SF_Temporal){0};
    /* Phase: Establish geometry, order and demanded scope. */
    double phase = sfz_clock();
    bool ok = sfz_declare(&b, true), ran = false, epoch = false;
    SF_Result result = SF_ERROR;
    if (!ok)
        sfz_diag(SF_DIAG_DECLARATION, "invalid task declarations", NULL, NULL, SIZE_MAX);
    else if (!(ok = sfz_order(&b)))
        sfz_diag(SF_DIAG_ORDER, "dependency cycle or invalid phase order", NULL, NULL, SIZE_MAX);
    if (ok)
        ok = sfz_demand(&b);
    if (ok && !sfz_distribute_init(&b)) {
        sfz_diag(SF_DIAG_DECLARATION, "invalid distributed worker configuration", NULL, NULL,
                 SIZE_MAX);
        ok = false;
    }
    if (ok)
        *total = b.total;
    if (ok && (o.ntargets || o.plan))
        SFZ_EVENT(.kind = SF_EVENT_DEMAND, .task = SIZE_MAX, .total = b.total, .result = SF_PENDING,
                  .exit_code = -1);
    /* Phase: Complete graph investigation. */
    sfz_phase("graph", phase, ok);
    /* Phase: Select the temporal or historical investigation. */
    if (ok && b.temporal) {
        phase = sfz_clock();
        char *guard = p->state ? sfz_cat(p->state, ".remote-pending", false) : NULL;
        ok = sfz_guard_clear(guard);
        free(guard);
        ok = sfz_phase("preflight", phase, ok && sfz_products_ok(&b));
        if (ok) {
            if (o.plan)
                result = sfz_plan(&b);
            else {
                phase = sfz_clock();
                if (sfz_phase("execute", phase, sfz_execute(&b, &ran)))
                    result = ran ? SF_EXECUTED : SF_REUSED;
            }
        }
    } else if (ok) {
        const char *e = sf_env_get("SOURCE_DATE_EPOCH");
        if (!e) {
            epoch = sf_env_set("SOURCE_DATE_EPOCH", "946684800");
            ok = epoch;
        } else
            ok = (*e && strspn(e, "0123456789") == strlen(e)) ||
                 sf_priv_error("expected a fixed numeric environment value", "SOURCE_DATE_EPOCH");
        /* Phase: Open the historical session and load admissible evidence. */
        if (ok) {
            phase = sfz_clock();
            ok = o.plan ? sfz_guard_clear(b.guard) : sfz_lock(&b);
            if (!ok)
                sfz_diag(SF_DIAG_CHECKPOINT, "cannot lock or access checkpoint", p->state, NULL,
                         SIZE_MAX);
            if (ok) {
                /* A damaged history can never justify reuse or ownership. */
                if (!sfz_load(&b, false))
                    sf_priv_status("Previous product inventory unavailable", p->state);
                for (size_t i = 0; ok && i < b.files.n; i++)
                    if (b.files.v[i].inventory &&
                        (sfz_guard_overlap(&b, b.files.v[i].path) ||
                         (b.cache && (sfz_under(b.files.v[i].path, b.cache) ||
                                      sfz_under(b.cache, b.files.v[i].path)))))
                        ok = false;
            }
            sfz_phase("history", phase, ok);
        }
        /* Phase: Investigate current products, inputs and context. */
        if (ok) {
            phase = sfz_clock();
            ok = sfz_phase("observe", phase, sfz_products_ok(&b) && sfz_initial(&b));
        }
        /* Phase: Project a plan without executing or persisting. */
        if (ok && o.plan) {
            result = sfz_plan(&b);
            ok = false;
        } /* no effects, acceptance or persistence */
        /* Phase: Force demanded work when investigating reproducibility. */
        if (ok && verify)
            for (size_t i = 0; i < p->n; i++)
                if (sfz_wanted(&b, i)) {
                    b.tasks[i].dirty = true;
                    b.tasks[i].reason = SF_REASON_FORCED;
                }
        if (ok) {
            phase = sfz_clock();
            ok = sfz_phase("execute", phase, sfz_execute(&b, &ran));
        }
        /* Phase: Accept and publish only a complete, stable result. */
        if (ok) {
            sfz_Digest global;
            phase = sfz_clock();
            ok = sfz_phase("accept", phase, sfz_accept(&b, global));
            if (ok) {
                SFZ_EVENT(.kind = SF_EVENT_ACCEPT, .task = SIZE_MAX, .total = b.total,
                          .result = SF_EXECUTED, .exit_code = -1);
                bool verified = !verify || sfz_verify_snapshot(&b, verify);
                if (!verified)
                    result = SF_ERROR;
                else if (verify && !verify->second)
                    result = SF_EXECUTED;
                else {
                    bool evidence_dirty = false;
                    if (o.transport_bytes)
                        for (size_t i = 0; i < b.files.n; i++)
                            evidence_dirty |= b.files.v[i].evidence_dirty;
                    if (!ran && !evidence_dirty && b.loaded &&
                        (b.partial || sfz_same(global, b.previous)))
                        result = SF_REUSED;
                    else {
                        phase = sfz_clock();
                        if (sfz_phase("persist", phase, sfz_save(&b, global))) {
                            result = SF_EXECUTED;
                            SFZ_EVENT(.kind = SF_EVENT_CHECKPOINT, .task = SIZE_MAX,
                                      .path = p->state, .result = SF_EXECUTED, .exit_code = -1);
                            if (b.cache)
                                for (size_t i = 0; i < p->n; i++)
                                    if (sfz_wanted(&b, i) && !sfz_cache_store(&b, i))
                                        SFZ_EVENT(.kind = SF_EVENT_CACHE_STORE, .task = i,
                                                  .total = b.total, .result = SF_ERROR,
                                                  .path = p->steps[i].out[0], .exit_code = -1);
                        } else
                            sfz_diag(SF_DIAG_CHECKPOINT, "checkpoint publication failed", p->state,
                                     NULL, SIZE_MAX);
                    }
                }
            } else
                sfz_diag(SF_DIAG_ACCEPTANCE, "build evidence changed or incomplete", p->root, NULL,
                         SIZE_MAX);
        }
    }
    /* Phase: Release the session and restore the caller environment. */
    sfz_free(&b);
    if (epoch && !sf_env_set("SOURCE_DATE_EPOCH", NULL))
        result = SF_ERROR;
    if (o.plan)
        return result;
    if (result == SF_REUSED)
        sf_priv_status("Already up to date", NULL);
    else if (result == SF_EXECUTED)
        sf_priv_status("Build completed", NULL);
    else
        sf_priv_status("Build failed", NULL);
    return result;
}
static SF_Result sfz_build_call(const SF_Profile *p, SF_Options o, sfz_Verification *verify) {
    double start = sfz_clock();
    SFZ_EVENT(.kind = SF_EVENT_BEGIN, .task = SIZE_MAX, .total = p ? p->n : 0,
              .workers = p ? p->workers : 0, .path = p ? p->root : NULL, .result = SF_PENDING,
              .exit_code = -1);
    size_t total = p ? p->n : 0;
    SF_Result r = sfz_build_inner(p, o, &total, verify);
    SFZ_EVENT(.kind = SF_EVENT_END, .task = SIZE_MAX, .total = total, .result = r, .exit_code = -1,
              .seconds = sfz_elapsed(start));
    return r;
}
SF_Result sf_build(const SF_Profile *p, SF_Options o) {
    return sfz_build_call(p, o, NULL);
}
bool sf_inspect_current(const SF_Profile *p, SF_Options o, SF_Inspection q, const char *path,
                        SF_FactVisitor visit, void *user) {
    if (!visit)
        return false;
    o.plan = true;
    o.inspect = visit;
    o.inspect_user = user;
    o.inspection = q;
    o.inspect_path = path;
    return sf_build(p, o) != SF_ERROR;
}
bool sf_inspect_impact_bounds(const SF_Profile *p, SF_Options o, const char *path,
                              SF_FactVisitor visit, void *user) {
    o.impact_bounds = true;
    return sf_inspect_current(p, o, SF_INSPECT_IMPACT, path, visit, user);
}

/* === 5.4 — Services: verification === */
SF_Result sf_verify(const SF_Profile *p, SF_Options o) {
    if (!p || !p->root || !p->state || o.plan || o.provenance || o.local || o.temporal.assumptions)
        return SF_ERROR;
    o.cache = false;
    o.transport_bytes = false;
    sfz_Verification v = {0};
    if (sfz_build_call(p, o, &v) != SF_EXECUTED)
        return SF_ERROR;
    v.second = true;
    return sfz_build_call(p, o, &v);
}
SF_Result sf_profile(const SF_Profile *p) {
    return sf_build(p, (SF_Options){0});
}

/* === 5.5 — Services: watch === */
typedef SF_Result (*sfz_Maintenance)(void *);
static SF_Result sfz_watch_loop(sfz_Maintenance maintain, void *ctx, unsigned ms, size_t rounds,
                                SF_WatchContinue check, void *user) {
    if (!ms)
        return SF_ERROR;
    SF_Result last = SF_ERROR;
    for (size_t i = 0; !rounds || i < rounds;) {
        last = maintain(ctx);
        i++;
        if ((check && !check(user, last, i)) || (rounds && i == rounds))
            break;
        sfz_pause(ms);
    }
    return last;
}
typedef struct {
    const SF_Profile *p;
    SF_Options options;
} sfz_Watch;
static SF_Result sfz_watch_profile(void *v) {
    sfz_Watch *w = v;
    return sf_build(w->p, w->options);
}
SF_Result sf_watch(const SF_Profile *p, SF_Options o, unsigned ms, size_t rounds,
                   SF_WatchContinue check, void *user) {
    if (!p || o.plan)
        return SF_ERROR;
    sfz_Watch w = {p, o};
    return sfz_watch_loop(sfz_watch_profile, &w, ms, rounds, check, user);
}

/* === 5.6 — Services: derived recipes and projects ===
   Expand declarations, then build or project inventory. */
static size_t sfz_argc(const char *const *v) {
    size_t n = 0;
    if (v)
        while (v[n])
            n++;
    return n;
}
static char **sfz_make_args(sfz_Arena *arena, const void *a, size_t na, const void *b,
                            size_t nb, const void *c, size_t nc) {
    size_t limit = SIZE_MAX / sizeof(char *) - 1;
    if (na > limit || nb > limit - na || nc > limit - na - nb)
        sf_priv_oom();
    size_t bytes = (na + nb + nc + 1) * sizeof(char *);
    char **v = arena ? sfz_alloc(arena, bytes, _Alignof(char *)) : sf_priv_mem(NULL, bytes);
    if (na)
        memcpy(v, a, na * sizeof *v);
    if (nb)
        memcpy(v + na, b, nb * sizeof *v);
    if (nc)
        memcpy(v + na + nb, c, nc * sizeof *v);
    v[na + nb + nc] = NULL;
    return v;
}
static char **sfz_args(const void *a, size_t na, const void *b, size_t nb, const void *c,
                       size_t nc) {
    return sfz_make_args(NULL, a, na, b, nb, c, nc);
}
/* Share one object policy across build, plan, watch and current inspection.
   Keep source and executable stamps. A new object is always hashed; an
   unchanged object can borrow its digest from a validated checkpoint. */
static const char **sfz_c_object_policy(const SF_Profile *p, SF_Options *o, bool cache) {
    if (!cache) {
#ifdef SF_BUILD_OBJECT_STAMPS
        return NULL;
#endif
        if (o->bytes || o->nbytes || o->local || o->temporal.assumptions || o->cache)
            return NULL;
    }
    const char **paths = sf_priv_zero(p->n, sizeof *paths);
    size_t count = 0;
    for (size_t i = 0; i < p->n; ++i)
        if (p->steps[i].depfile)
            paths[count++] = p->steps[i].out[0];
    o->bytes = paths;
    o->nbytes = count;
    o->cache = cache;
    o->transport_bytes = !cache;
    return paths;
}

static SF_Result sfz_c_build(const SF_Profile *p, SF_Options o, bool cache, bool verify) {
    const char **paths = sfz_c_object_policy(p, &o, cache);
    SF_Result result = verify ? sf_verify(p, o) : sf_build(p, o);
    free(paths);
    return result;
}

typedef bool (*sfz_ProfileView)(const SF_Profile *, void *);
static SF_Result sfz_c(const char *root, const char *state, const char *cc, const SF_Unit *u,
                       size_t n, const char *output, size_t workers, bool clean,
                       const char *const *flags, sfz_ProfileView view, void *user) {
    if ((n && !u) || !output || (!clean && (!cc || !n)) || n > 1000000)
        return SF_ERROR;
    for (size_t i = 0; i < n; i++)
        if (!u[i].source || !u[i].object || (!clean && u[i].nflags && !u[i].flags))
            return SF_ERROR;
    sfz_Arena recipe = {0};
    SF_Step *t = sf_priv_zero(n + 1, sizeof *t);
    const char **objects = sf_priv_zero(n + 1, sizeof *objects);
    objects[0] = cc;
    for (size_t i = 0; i < n; i++) {
        objects[i + 1] = u[i].object;
        char *dep = sfz_arena_string(&recipe, u[i].object, ".sf-tmp.d");
        t[i] = (SF_Step){.in = &u[i].source, .ni = 1, .out = &u[i].object, .no = 1, .depfile = dep};
        if (!clean) {
            const char *tail[] = {"-c",  u[i].source, "-o",  u[i].object, "-MD",
                                  "-MF", dep,         "-MT", "sf"};
            t[i].argv = sfz_make_args(&recipe, &cc, 1, u[i].flags, u[i].nflags, tail, 9);
        }
    }
    const char *tail[] = {"-o", output};
    t[n] = (SF_Step){.in = objects + 1, .ni = n, .out = &output, .no = 1};
    if (!clean)
        t[n].argv = sfz_make_args(&recipe, objects, n + 1, flags, sfz_argc(flags), tail, 2);
    SF_Profile p = {root, state, t, n + 1, workers};
    SF_Result r = view    ? (view(&p, user) ? SF_REUSED : SF_ERROR)
                  : clean ? (sf_clean(&p) ? SF_EXECUTED : SF_ERROR)
                          : sfz_c_build(&p, (SF_Options){0}, false, false);
    sfz_release_arena(&recipe);
    free(t);
    free(objects);
    return r;
}
SF_Result sf_profile_c(const char *root, const char *state, const char *cc, const SF_Unit *u,
                       size_t n, const char *output, size_t workers) {
    char *found = NULL;
    if (!cc)
        cc = found = sf_find_cc();
    SF_Result r = sfz_c(root, state, cc, u, n, output, workers, false, NULL, NULL, NULL);
    free(found);
    return r;
}
bool sf_clean_c(const char *root, const char *state, const SF_Unit *u, size_t n,
                const char *output) {
    return sfz_c(root, state, NULL, u, n, output, 1, true, NULL, NULL, NULL) != SF_ERROR;
}
static void sfz_project_defaults(SF_Project *p, char **objects, char **state) {
    if (!p->sources)
        p->sources = "src";
#ifdef _WIN32
    if (!p->output)
        p->output = "app.exe";
#else
    if (!p->output)
        p->output = "app";
#endif
    if (!p->objects || !p->state) {
        char *base = sf_path_join(".sf-build", p->output);
        if (!p->objects)
            p->objects = *objects = sfz_cat(base, ".objects", false);
        if (!p->state)
            p->state = *state = sfz_cat(base, ".state", false);
        free(base);
    }
    if (!p->workers)
        p->workers = sf_cpu_count();
}
static SF_Result sfz_project(SF_Project p, bool clean, sfz_ProfileView view, void *user) {
    char *objects = NULL, *state = NULL, *cc = NULL;
    sfz_project_defaults(&p, &objects, &state);
    if (!clean && !p.cc)
        p.cc = cc = sf_find_cc();
    SF_Paths sources = {0};
    SF_Unit *units = NULL;
    SF_Result result = SF_ERROR;
    if (!sfz_relative(p.sources) || !sfz_relative(p.output) || !sfz_relative(p.objects) ||
        !sfz_relative(p.state) || sfz_under(p.objects, p.sources) ||
        sfz_under(p.state, p.sources) || sfz_under(p.output, p.sources)) {
        sf_priv_error("invalid project paths", p.output);
        goto end;
    }
    if (!clean && !p.cc) {
        sf_priv_error("C compiler not found", "CC");
        goto end;
    }
    sf_priv_Stat st;
    SF_Result k = sf_priv_probe(p.sources, &st, false);
    if (!(clean && k == SF_PENDING) && !sf_sources(p.sources, ".c", true, &sources)) {
        sf_priv_error("cannot enumerate sources", p.sources);
        goto end;
    }
    if (!clean && !sources.n) {
        sf_priv_error("no C sources found", p.sources);
        goto end;
    }
    units = sf_priv_zero(sources.n, sizeof *units);
    for (size_t i = 0; i < sources.n; i++) {
        char *path = sf_path_join(p.objects, sources.v[i] + strlen(p.sources) + 1);
        units[i] = (SF_Unit){sources.v[i], sfz_cat(path, ".o", false), p.flags,
                             clean ? 0 : sfz_argc(p.flags)};
        free(path);
    }
    result = sfz_c(p.sources, p.state, p.cc, units, sources.n, p.output, p.workers, clean,
                   p.link_flags, view, user);
end:
    if (units)
        for (size_t i = 0; i < sources.n; i++)
            free((void *)units[i].object);
    free(units);
    sf_paths_free(&sources);
    free(objects);
    free(state);
    free(cc);
    return result;
}
typedef struct {
    SF_Options options;
    SF_Result result;
    bool verify, cache_objects;
} sfz_ProjectDemand;
static bool sfz_project_demand(const SF_Profile *p, void *user) {
    sfz_ProjectDemand *d = user;
    d->result = sfz_c_build(p, d->options, d->cache_objects, d->verify);
    return d->result != SF_ERROR;
}
SF_Result sf_project_build(SF_Project p, SF_Options o) {
    sfz_ProjectDemand d = {.options = o, .result = SF_ERROR};
    return sfz_project(p, false, sfz_project_demand, &d) == SF_ERROR ? SF_ERROR : d.result;
}
SF_Result sf_project_verify(SF_Project p, SF_Options o) {
    sfz_ProjectDemand d = {.options = o, .result = SF_ERROR, .verify = true};
    return sfz_project(p, false, sfz_project_demand, &d) == SF_ERROR ? SF_ERROR : d.result;
}
SF_Result sf_project(SF_Project p) {
    return sfz_project(p, false, NULL, NULL);
}
bool sf_project_clean(SF_Project p) {
    return sfz_project(p, true, NULL, NULL) != SF_ERROR;
}

/* === 5.7 — Services: self-rebuild ===
   Compare immutable input evidence before/after, then publish. */
static SF_Result sfz_self_state(const char *product, const char *const *in, size_t n,
                                sfz_Digest digest) {
    sf_priv_Stat s, t;
    if (sf_priv_stat(product, &s) || !sf_priv_isreg(s.st_mode) || s.st_size <= 0)
        return SF_ERROR;
#ifndef _WIN32
    if (access(product, X_OK))
        return SF_ERROR;
#endif
    sf_priv_Hash h = sf_priv_hash_init();
    bool newer = false;
    for (size_t i = 0; i < n; i++) {
        if (!in[i] || sf_priv_stat(in[i], &t) || !sf_priv_isreg(t.st_mode))
            return SF_ERROR;
        sfz_stat_hash(&h, &t);
        newer |= sfz_newer(t.st_mtim, s.st_mtim, true);
    }
    sf_priv_hash_end(&h, digest);
    return newer ? SF_PENDING : SF_REUSED;
}
bool sf_rebuild_self(int argc, char **argv, const char *const *in, size_t n, char *const *cc) {
    if (argc < 1 || !argv || !argv[0] || !in || !n || !cc || !cc[0])
        return false;
    char *exe = sf_priv_executable(argv[0]);
    if (!exe)
        return false;
    sfz_Digest before, after;
    SF_Result k = sfz_self_state(exe, in, n, before);
    if (k != SF_PENDING) {
        free(exe);
        return k == SF_REUSED;
    }
    sf_priv_status("Rebuild recipe", exe);
    char *tmp = sfz_cat(exe, ".sf-tmp.XXXXXX", false);
    int fd = sf_priv_temp(tmp);
    if (fd < 0) {
        free(exe);
        free(tmp);
        return false;
    }
    sf_priv_close(fd);
#ifdef _WIN32
    char *ext = sfz_cat(tmp, ".exe", false);
    sfz_remove(tmp);
    free(tmp);
    tmp = ext;
#endif
    const char *tail[] = {in[0], "-o", tmp};
    char **args = sfz_args(cc, sfz_argc((const char *const *)cc), tail, 3, NULL, 0);
    bool ok = sf_run(&(SF_Command){.argv = args}) &&
              sfz_self_state(tmp, in, n, after) == SF_REUSED && sfz_same(before, after);
    free(args);
#ifdef _WIN32
    char *backup = sfz_cat(exe, ".sf-old", false);
    if (ok) {
        sfz_remove(backup);
        ok = MoveFileExA(exe, backup, MOVEFILE_WRITE_THROUGH) != 0;
        if (ok && !sf_priv_replace(tmp, exe)) {
            MoveFileExA(backup, exe, MOVEFILE_WRITE_THROUGH);
            ok = false;
        }
    }
    if (ok) {
        args = sfz_args(&exe, 1, argv + 1, (size_t)argc - 1, NULL, 0);
        SF_Process child = {0};
        int code;
        if (sf_process_start(&(SF_Command){.argv = args}, &child)) {
            bool waited = sf_process_wait(&child, &code);
            free(args);
            free(backup);
            free(exe);
            free(tmp);
            exit(waited ? code : 1);
        }
        free(args);
        if (sf_priv_replace(exe, tmp))
            MoveFileExA(backup, exe, MOVEFILE_WRITE_THROUGH);
    }
    free(backup);
#else
    if (ok && sf_priv_replace(tmp, exe))
        execv(exe, argv);
#endif
    sfz_remove(tmp);
    free(tmp);
    free(exe);
    return false;
}
bool sf_self_at(int argc, char **argv, const char *source) {
    char *cc = sf_find_cc(), *dir = sf_path_parent(__FILE__);
    const char *in[] = {source, __FILE__};
    char *args[] = {cc, "-std=c11", "-O2", "-I", dir, NULL};
    bool ok = cc && dir && sf_rebuild_self(argc, argv, in, 2, args);
    free(cc);
    free(dir);
    return ok;
}

/* === 5.8 — Services: CLI ===
   Presentation is a consumer of semantic events. */
static const char *sfz_reason_name(SF_Reason r) {
    static const char *const names[] = {"none",
                                        "no history",
                                        "missing input or product",
                                        "newer input",
                                        "fingerprint changed",
                                        "previous dependencies incompatible",
                                        "evidence matches",
                                        "temporal predicate",
                                        "predecessor result not yet known",
                                        "forced verification"};
    return (unsigned)r < sizeof names / sizeof *names ? names[r] : "unknown";
}
static const char *sfz_event_name(SF_EventKind k) {
    static const char *const names[] = {
        "begin",      "phase",         "reuse",       "start",  "finish",   "accept",
        "checkpoint", "end",           "diagnostic",  "clean",  "run",      "demand",
        "plan",       "cache_restore", "cache_store", "verify", "dispatch", "remote_uncertain"};
    return (unsigned)k < sizeof names / sizeof *names ? names[k] : "unknown";
}
/* Preserve valid UTF-8, escape controls and isolated invalid bytes. */
static unsigned sfz_utf8_width(const unsigned char *p) {
    unsigned c = *p, n = c >= 0xc2 && c <= 0xdf   ? 2
                         : c >= 0xe0 && c <= 0xef ? 3
                         : c >= 0xf0 && c <= 0xf4 ? 4
                                                  : 0;
    if (!n)
        return 0;
    for (unsigned i = 1; i < n; i++)
        if ((p[i] & 0xc0) != 0x80)
            return 0;
    if ((c == 0xe0 && p[1] < 0xa0) || (c == 0xed && p[1] >= 0xa0) || (c == 0xf0 && p[1] < 0x90) ||
        (c == 0xf4 && p[1] >= 0x90))
        return 0;
    return n;
}
static void sfz_json_string(FILE *f, const char *s) {
    if (!s) {
        fputs("null", f);
        return;
    }
    fputc('"', f);
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p == '"' || *p == '\\') {
            fputc('\\', f);
            fputc(*p, f);
        } else if (*p < 32 || *p == 127)
            fprintf(f, "\\u%04x", (unsigned)*p);
        else if (*p >= 128) {
            unsigned n = sfz_utf8_width(p);
            if (n) {
                fwrite(p, 1, n, f);
                p += n - 1;
            } else
                fprintf(f, "\\u%04x", (unsigned)*p);
        } else
            fputc(*p, f);
    }
    fputc('"', f);
}
typedef struct {
    SF_Inspection q;
    const char *path;
    bool compdb, current, cache_objects, bounds;
} sfz_QueryView;
static bool sfz_fact_json(void *user, const SF_Fact *f) {
    (void)user;
    static const char *const kinds[] = {"product",    "input",           "impact",         "orphan",
                                        "discovered", "impact_possible", "impact_excluded"};
    fputs("{\"kind\":", stdout);
    sfz_json_string(stdout, kinds[f->kind]);
    fputs(",\"task\":", stdout);
    if (f->task == SIZE_MAX)
        fputs("null", stdout);
    else
        printf("%zu", f->task);
    fputs(",\"producer\":", stdout);
    if (f->producer == SIZE_MAX)
        fputs("null", stdout);
    else
        printf("%zu", f->producer);
    fputs(",\"path\":", stdout);
    sfz_json_string(stdout, f->path);
    puts("}");
    return !ferror(stdout);
}
static bool sfz_project_view(const SF_Profile *p, void *user) {
    sfz_QueryView *v = user;
    if (v->current) {
        SF_Options o = {.impact_bounds = v->bounds, .discovery_output_independent = true};
        const char **bytes = sfz_c_object_policy(p, &o, v->cache_objects);
        bool ok = sf_inspect_current(p, o, v->q, v->path, sfz_fact_json, NULL);
        free(bytes);
        return ok;
    }

    if (!v->compdb)
        return sf_inspect(p, v->q, v->path, sfz_fact_json, NULL);
    /* This view is only used for the C recipe constructor: depfile steps
       are its compile units, not arbitrary commands guessed from strings. */
    char *cwd = sf_cwd();
    if (!cwd)
        return false;
    bool first = true;
    puts("[");
    for (size_t i = 0; i < p->n; i++) {
        const SF_Step *t = p->steps + i;
        if (!t->depfile)
            continue;
        if (!first)
            puts(",");
        first = false;
        fputs("{\"directory\":", stdout);
        sfz_json_string(stdout, cwd);
        fputs(",\"file\":", stdout);
        sfz_json_string(stdout, t->in[0]);
        fputs(",\"output\":", stdout);
        sfz_json_string(stdout, t->out[0]);
        fputs(",\"arguments\":[", stdout);
        for (size_t j = 0; t->argv[j]; j++) {
            if (j)
                putchar(',');
            sfz_json_string(stdout, t->argv[j]);
        }
        fputs("]}", stdout);
    }
    puts("\n]");
    free(cwd);
    return !ferror(stdout);
}
typedef struct {
    const char *const *targets;
    size_t n;
    bool similarity;
} sfz_AnalysisView;
static bool sfz_analysis_row(void *v, const SF_TaskAnalysis *r) {
    sfz_AnalysisView *a = v;
    if (a->similarity && r->similar_to == SIZE_MAX)
        return true;
    printf("{\"task\":%zu,\"product\":", r->task);
    sfz_json_string(stdout, r->step->out[0]);
    printf(",\"level\":%zu,\"tail\":%zu,\"critical\":%s,\"similar_to\":", r->level, r->tail,
           r->critical ? "true" : "false");
    if (r->similar_to == SIZE_MAX)
        fputs("null", stdout);
    else
        printf("%zu", r->similar_to);
    puts("}");
    return !ferror(stdout);
}
static bool sfz_analysis_view(const SF_Profile *p, void *v) {
    sfz_AnalysisView *a = v;
    SF_Analysis r;
    if (!sf_analyze(p, a->targets, a->n, a->similarity, &r, sfz_analysis_row, a))
        return false;
    printf(
        "{\"summary\":true,\"tasks\":%zu,\"generated_incidences\":%zu,\"critical_steps\":%zu,\"widest_level\":%zu,\"lower_bound_steps\":%zu,\"duplicate_candidates\":%zu}\n",
        r.tasks, r.generated_incidences, r.critical_steps, r.widest_level, r.lower_bound_steps,
        r.duplicate_candidates);
    return !ferror(stdout);
}
static void sfz_json_paths(const char *const *paths, size_t n) {
    putchar('[');
    for (size_t j = 0; j < n; j++) {
        if (j)
            putchar(',');
        sfz_json_string(stdout, paths[j]);
    }
    putchar(']');
}
static void sfz_json_digest(const unsigned char *digest) {
    char hex[65];
    if (digest) {
        sfz_hex(digest, hex);
        sfz_json_string(stdout, hex);
    } else
        fputs("null", stdout);
}
static bool sfz_provenance_json(void *v, const SF_Provenance *r) {
    (void)v;
    const SF_Step *t = r->step;
    printf("{\"task\":%zu,\"history\":%s,\"predicted_current\":%s,\"reason\":", r->task,
           r->history ? "true" : "false", r->predicted_current ? "true" : "false");
    sfz_json_string(stdout, sfz_reason_name((SF_Reason)r->reason));
    fputs(",\"historical_action\":", stdout);
    sfz_json_digest(r->action);
    fputs(",\"historical_result\":", stdout);
    sfz_json_digest(r->result);
    fputs(",\"inputs\":", stdout);
    sfz_json_paths(t->in, t->ni);
    fputs(",\"outputs\":", stdout);
    sfz_json_paths(t->out, t->no);
    fputs(",\"argv\":", stdout);
    sfz_json_paths((const char *const *)t->argv, sfz_argc((const char *const *)t->argv));
    fputs(",\"historical_discovered\":", stdout);
    sfz_json_paths(r->discovered, r->ndiscovered);
    printf(",\"incidences_current\":%s", r->incidences_current ? "true" : "false");
    fputs(",\"discovered_current\":", stdout);
    sfz_json_paths(r->discovered, r->incidences_current ? r->ndiscovered : 0);
    puts("}");
    return !ferror(stdout);
}
typedef struct {
    SF_Project project;
    sfz_ProjectDemand demand;
} sfz_ProjectWatch;
static SF_Result sfz_watch_project(void *v) {
    sfz_ProjectWatch *w = v;
    return sfz_project(w->project, false, sfz_project_demand, &w->demand) == SF_ERROR
               ? SF_ERROR
               : w->demand.result;
}
static bool sfz_proxy_start(void *v, size_t i, const SF_Step *step, SF_Process *process) {
    (void)i;
    const char *path = v;
    char **args =
        sfz_args(&path, 1, step->argv, sfz_argc((const char *const *)step->argv), NULL, 0);
    bool ok = sf_process_start(&(SF_Command){.argv = args}, process);
    free(args);
    return ok;
}
static void sfz_json_event(FILE *f, const SF_Event *e) {
    fputs("{\"schema\":1,\"event\":", f);
    sfz_json_string(f, sfz_event_name(e->kind));
    fputs(",\"task\":", f);
    if (e->task == SIZE_MAX)
        fputs("null", f);
    else
        fprintf(f, "%zu", e->task);
    fprintf(
        f,
        ",\"total\":%zu,\"workers\":%zu,\"related_task\":%zu,\"result\":%d,\"exit_code\":%d,\"diagnostic\":%d,\"duration_us\":%llu",
        e->total, e->workers, e->related_task, (int)e->result, e->exit_code, (int)e->diagnostic,
        (unsigned long long)(e->seconds * 1e6));
    /* Preserve schema 1 related_task (owner slot) for existing readers. */
    fputs(",\"related_task_id\":", f);
    if (e->related_task)
        fprintf(f, "%zu", e->related_task - 1);
    else
        fputs("null", f);
    fputs(",\"reason\":", f);
    sfz_json_string(f, sfz_reason_name(e->reason));
    fputs(",\"path\":", f);
    sfz_json_string(f, e->path);
    fputs(",\"message\":", f);
    sfz_json_string(f, e->message);
    fputs(",\"related\":", f);
    sfz_json_string(f, e->related);
    fputs("}\n", f);
}
typedef struct {
    SF_Observer previous;
    FILE *json;
    const char *output;
    bool stats, progress, color, explain, plan, provenance;
    size_t reused, started, finished, failed, total, planned, conditional, restored;
    double elapsed;
    SF_Metrics metrics;
} sfz_Report;
/* Count tasks admitted, reused or restored, independent of graph IDs. */
static void sfz_progress_line(const sfz_Report *r, const SF_Event *e, const char *action,
                              const char *path) {
    fprintf(stderr, "[%zu/%zu] %-5s %s", r->started + r->reused + r->restored,
            r->total, action, path);
    if (r->explain) {
        fprintf(stderr, " [task %zu]", e->task);
        if (e->reason != SF_REASON_NONE)
            fprintf(stderr, " (%s)", sfz_reason_name(e->reason));
    }
    fputc('\n', stderr);
}
static void sfz_report(void *v, const SF_Event *e) {
    sfz_Report *r = v;
    if (r->previous.event)
        r->previous.event(r->previous.user, e);
    if (r->json)
        sfz_json_event(r->json, e);
    bool show = sf_priv_log != SF_LOG_QUIET;
    switch (e->kind) {
        case SF_EVENT_BEGIN:
            r->reused = r->started = r->finished = r->failed = r->planned = r->conditional =
                r->restored = 0;
            r->total = e->total;
            if (show && r->progress)
                fprintf(stderr, "[SF] %zu tasks | up to %zu workers\n", e->total, e->workers);
            break;
        case SF_EVENT_DEMAND:
            r->total = e->total;
            break;
        case SF_EVENT_PLAN:
            if (e->reason == SF_REASON_CONDITIONAL)
                r->conditional++;
            else if (e->result == SF_REUSED)
                r->reused++;
            else
                r->planned++;
            if (!r->provenance)
                printf("%s %s (%s)\n",
                       e->reason == SF_REASON_CONDITIONAL ? "conditional"
                       : e->result == SF_REUSED           ? "reuse"
                                                          : "execute",
                       e->path, sfz_reason_name(e->reason));
            break;
        case SF_EVENT_START:
            r->started++;
            if (show) {
                /* sf_profile_c appends a fixed nine-argument compilation tail. */
                size_t n = sfz_argc((const char *const *)e->argv);
                if (r->output && !strcmp(e->path, r->output))
                    sfz_progress_line(r, e, "LINK", e->path);
                else if (n >= 9 && !strcmp(e->argv[n - 9], "-c"))
                    sfz_progress_line(r, e, "CC", e->argv[n - 8]);
                else
                    sfz_progress_line(r, e, "BUILD", e->path);
            }
            break;
        case SF_EVENT_REUSE:
            r->reused++;
            if (show && r->explain)
                sfz_progress_line(r, e, "REUSE", e->path);
            break;
        case SF_EVENT_FINISH:
            r->finished++;
            r->failed += e->result == SF_ERROR;
            if (sf_priv_log == SF_LOG_VERBOSE)
                fprintf(stderr, "[SF] %s [task %zu] %s (%.1f ms)\n",
                        e->result == SF_ERROR ? "FAIL" : "OK", e->task, e->path,
                        e->seconds * 1000);
            break;
        case SF_EVENT_DISPATCH:
            if (show && (r->progress || r->explain))
                fprintf(stderr, "[SF] %s -> %s\n", e->path, e->related);
            break;
        case SF_EVENT_REMOTE_UNCERTAIN:
            fprintf(stderr, "[SF] %s: %s (%s)\n", e->message, e->path, e->related);
            break;
        case SF_EVENT_CACHE_RESTORE:
            r->restored++;
            if (show)
                sfz_progress_line(r, e, "CACHE", e->path);
            break;
        case SF_EVENT_CACHE_STORE:
            if (show && e->result == SF_ERROR)
                fprintf(stderr, "[SF] optional cache store failed: %s\n", e->path);
            break;
        case SF_EVENT_VERIFY:
            fprintf(stderr, "[SF] verify: %s\n", e->message);
            break;
        case SF_EVENT_PHASE:
            if (r->stats)
                fprintf(stderr, "[SF] %-10s %9.3f ms%s\n", e->message, e->seconds * 1000,
                        e->result == SF_ERROR ? " (failed)" : "");
            break;
        case SF_EVENT_DIAGNOSTIC:
            fprintf(stderr, "%sSF%03d: %s%s%s%s", r->color ? "\033[31m" : "", (int)e->diagnostic,
                    e->message, e->path ? ": " : "", e->path ? e->path : "",
                    r->color ? "\033[0m" : "");
            if (e->task != SIZE_MAX)
                fprintf(stderr, " [task %zu]", e->task);
            if (e->related_task)
                fprintf(stderr, " [conflicts with task %zu]", e->related_task - 1);
            if (e->related)
                fprintf(stderr, " (related: %s)", e->related);
            fputc('\n', stderr);
            if (!strcmp(e->message, "cannot enumerate sources"))
                fputs("  Check that the source directory exists and is readable, or set SF_Project.sources.\n", stderr);
            else if (!strcmp(e->message, "no C sources found"))
                fputs("  Add a .c file to the source directory or set SF_Project.sources.\n", stderr);
            else if (!strcmp(e->message, "unknown build target"))
                fputs("  Run 'build targets' with the same profile and use the exact product path after --.\n", stderr);
            break;
        case SF_EVENT_END:
            r->elapsed = e->seconds;
            if (r->plan) {
                if (show || r->stats)
                    fprintf(
                        stderr,
                        "[SF] %s | %zu execute, %zu conditional, %zu predicted reuse | %.3f ms\n",
                        e->result == SF_ERROR ? "PLAN FAILED" : "PLAN", r->planned, r->conditional,
                        r->reused, r->elapsed * 1000);
                break;
            }
            if ((show && r->progress) || r->stats)
                fprintf(
                    stderr,
                    "[SF] %s%s%s | %zu started, %zu reused, %zu restored, %zu failed, %zu not admitted | %.3f ms\n",
                    r->color ? (e->result == SF_ERROR ? "\033[31m" : "\033[32m") : "",
                    e->result == SF_ERROR     ? "FAILED"
                    : e->result == SF_REUSED  ? "UP TO DATE"
                    : e->result == SF_PENDING ? "PLAN"
                                              : "SUCCESS",
                    r->color ? "\033[0m" : "", r->started, r->reused, r->restored, r->failed,
                    r->total - r->started - r->reused - r->restored, r->elapsed * 1000);
            break;
        case SF_EVENT_CLEAN:
        case SF_EVENT_RUN:
            if (r->stats)
                fprintf(stderr, "[SF] %-10s %9.3f ms%s\n", sfz_event_name(e->kind),
                        e->seconds * 1000, e->result == SF_ERROR ? " (failed)" : "");
            break;
        default:
            break;
    }
}
static bool sfz_terminal(void) {
#ifdef _WIN32
    DWORD mode;
    return GetConsoleMode(GetStdHandle(STD_ERROR_HANDLE), &mode) != 0;
#else
    return isatty(STDERR_FILENO) != 0;
#endif
}
static bool sfz_color_auto(void) {
    if (sf_env_get("NO_COLOR") || !sfz_terminal())
        return false;
#ifdef _WIN32
    DWORD mode;
    return GetConsoleMode(GetStdHandle(STD_ERROR_HANDLE), &mode) != 0 && (mode & 4) != 0;
#else
    const char *term = sf_env_get("TERM");
    return !term || strcmp(term, "dumb");
#endif
}
static bool sfz_jobs(const char *s, size_t *out) {
    if (!s || !*s)
        return false;
    size_t n = 0;
    for (; *s; s++) {
        if (*s < '0' || *s > '9' || n > 100000)
            return false;
        n = n * 10 + (size_t)(*s - '0');
    }
    if (!n || n > 1000000)
        return false;
    *out = n;
    return true;
}
static const char *sfz_opt_name(void) {
    static const char *const names[] = {"baseline", "speed", "memory", "balanced"};
    return names[SF_BUILD_OPTIMIZATION];
}
/* Bounded edit distance with adjacent transpositions. Ignore ambiguous matches. */
static size_t sfz_command_distance(const char *a, const char *b) {
    size_t n = strlen(a), m = strlen(b);
    if (n > 16 || m > 16)
        return 3;
    unsigned char d[17][17];
    for (size_t i = 0; i <= n; i++)
        d[i][0] = (unsigned char)i;
    for (size_t j = 0; j <= m; j++)
        d[0][j] = (unsigned char)j;
    for (size_t i = 1; i <= n; i++)
        for (size_t j = 1; j <= m; j++) {
            int v = d[i - 1][j - 1] + (a[i - 1] != b[j - 1]);
            if (d[i - 1][j] + 1 < v)
                v = d[i - 1][j] + 1;
            if (d[i][j - 1] + 1 < v)
                v = d[i][j - 1] + 1;
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1] &&
                d[i - 2][j - 2] + 1 < v)
                v = d[i - 2][j - 2] + 1;
            d[i][j] = (unsigned char)v;
        }
    return d[n][m];
}
static void sfz_suggest_command(const char *arg, const char *const *commands, size_t count) {
    size_t n = strlen(arg);
    if (n < 2 || n > 16)
        return;
    size_t best = n >= 6 ? 3 : 2;
    const char *match = NULL;
    for (size_t i = 0; i < count; i++) {
        size_t d = sfz_command_distance(arg, commands[i]);
        if (d < best) {
            best = d;
            match = commands[i];
        } else if (d == best)
            match = NULL;
    }
    if (match)
        fprintf(stderr, "  Did you mean '%s'?\n", match);
}
static void sfz_help(void) {
    puts("SF Build " SF_BUILD_VERSION
         "\nUsage: build [command] [options] [-- targets or program arguments]"
         "\n"
         "\nBuild and run"
         "\n  build [-- TARGET...]  Build the project (default) or selected products and dependencies"
         "\n  run [-- ARG...]       Build and run without a shell, returning the program exit code"
         "\n  clean                 Remove products for the selected profile"
         "\n  rebuild               Clean the selected profile, then build"
         "\n  watch [-- TARGET...]  Repeat builds until Ctrl-C"
         "\n    --interval-ms=N     Poll interval in milliseconds (default 500)"
         "\n    --rounds=N          Stop after N rounds"
         "\n"
         "\nInspect and verify"
         "\n  info                  Show compiler, profile and project paths"
         "\n  plan [-- TARGET...]   Preview reuse and execution without running commands"
         "\n  verify [-- TARGET...] Build twice and compare product bytes"
         "\n  compdb                Print the compilation database as JSON"
         "\n"
         "\nQuery the project (JSON Lines)"
         "\n  targets               List product paths for use after --"
         "\n  graph                 Show the dependency graph"
         "\n  orphans               Find orphaned products"
         "\n  consumers -- PATH     List consumers of a path"
         "\n  impact -- PATH        Show affected tasks"
         "\n    --current           Include validated discoveries for consumers or impact"
         "\n    --bounds            Classify definite, possible and excluded tasks for impact"
         "\n  parallel [-- TARGET...]    Analyze unit-cost parallelism"
         "\n  redundant [-- TARGET...]   Find similar recipes"
         "\n  provenance [-- TARGET...]  Show declarations and historical evidence"
         "\n"
         "\nOptions"
         "\n  -jN, -j N, --jobs=N   Limit parallel processes"
         "\n  --profile=NAME        default, debug, release, size or sanitize"
         "\n  -q, --quiet           Suppress normal build messages"
         "\n  -v, --verbose         Show command arguments"
         "\n  --color=MODE          auto, always or never"
         "\n  --explain             Show zero-based task IDs and reasons"
         "\n  --stats               Show phase timings and operation counters"
         "\n  --json=FILE           Create a new JSON Lines event file outside sources and products"
         "\n  --cache-objects       Cache deterministic C objects by bytes"
         "\n  help, -h, --help      Show this help"
         "\n  version, --version    Show the version"
         "\n"
         "\nDistributed builds (shared workspace)"
         "\n  distributed --worker=HOST,SLOTS --executor-id=ID"
         "\n  --worker=local,SLOTS  Add local slots. Repeat --worker for more hosts"
         "\n  --ssh-config=FILE     Use a custom OpenSSH configuration"
         "\n  --ssh=PATH            Select the SSH client"
         "\n  --launcher=PATH --executor-id=ID  Use a trusted native execution proxy"
         "\n"
         "\nExamples"
         "\n  build"
         "\n  build --profile=release -j4"
         "\n  build run -- hello"
         "\n  build plan"
         "\n  build --explain --stats"
         "\n  build impact --current -- src/main.c");
}
static char *sfz_variant(const char *p, const char *profile, bool executable) {
    size_t n = strlen(p);
    bool ext = executable && n >= 4 && !strcmp(p + n - 4, ".exe");
    char *base = sfz_slice(p, n - (ext ? 4 : 0)), *suffix = sfz_cat(".", profile, false),
         *r = sfz_cat(base, suffix, false);
    free(base);
    free(suffix);
    if (ext) {
        char *q = sfz_cat(r, ".exe", false);
        free(r);
        r = q;
    }
    return r;
}
int sf_project_main(int argc, char **argv, SF_Project p) {
    enum {
        BUILD,
        CLEAN,
        REBUILD,
        RUN,
        INFO,
        HELP,
        VERSION,
        TARGETS,
        GRAPH,
        CONSUMERS,
        IMPACT,
        ORPHANS,
        COMPDB,
        PLAN,
        PARALLEL,
        REDUNDANT,
        PROVENANCE,
        VERIFY,
        WATCH
    } cmd = BUILD;
    const char *const commands[] = {"build",     "clean",      "rebuild", "run",   "info",
                                    "help",      "version",    "targets", "graph", "consumers",
                                    "impact",    "orphans",    "compdb",  "plan",  "parallel",
                                    "redundant", "provenance", "verify",  "watch", "distributed"};
    const char *profile = "default", *json_path = NULL, *color = "auto";
    bool selected = false, stats = false, explain = false, cache_objects = false,
         watch_args = false, current = false, bounds = false;
    size_t interval = 500, rounds = 0, nworkers = 0;
    const char *launcher = NULL, *executor_id = NULL, *ssh = NULL, *ssh_config = NULL,
               *worker_specs[1024];
    bool distributed_command = false;
    SF_Log old_log = sf_priv_log, log = old_log;
    int argi = argc;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        bool known = true;
        if (!strcmp(a, "--")) {
            argi = i + 1;
            break;
        }
        if (!strcmp(a, "--quiet") || !strcmp(a, "-q"))
            log = SF_LOG_QUIET;
        else if (!strcmp(a, "--verbose") || !strcmp(a, "-v"))
            log = SF_LOG_VERBOSE;
        else if (!strcmp(a, "--current"))
            current = true;
        else if (!strcmp(a, "--bounds")) {
            bounds = true;
            current = true;
        } else if (!strcmp(a, "--stats"))
            stats = true;
        else if (!strcmp(a, "--cache-objects"))
            cache_objects = true;
        else if (!strncmp(a, "--launcher=", 11))
            launcher = a + 11;
        else if (!strncmp(a, "--executor-id=", 14))
            executor_id = a + 14;
        else if (!strncmp(a, "--worker=", 9)) {
            if (nworkers == 1024) {
                sf_priv_error("too many workers", NULL);
                return 1;
            }
            worker_specs[nworkers++] = a + 9;
        } else if (!strncmp(a, "--ssh=", 6))
            ssh = a + 6;
        else if (!strncmp(a, "--ssh-config=", 13))
            ssh_config = a + 13;
        else if (!strncmp(a, "--interval-ms=", 14) || !strncmp(a, "--rounds=", 9)) {
            bool is_interval = !strncmp(a, "--interval-ms=", 14);
            watch_args = true;
            if (!sfz_jobs(a + (is_interval ? 14 : 9), is_interval ? &interval : &rounds)) {
                sf_priv_error("invalid watch option", a);
                return 1;
            }
        } else if (!strcmp(a, "--explain"))
            explain = true;
        else if (!strncmp(a, "--json=", 7))
            json_path = a + 7;
        else if (!strncmp(a, "--profile=", 10))
            profile = a + 10;
        else if (!strncmp(a, "--color=", 8))
            color = a + 8;
        else if (!strcmp(a, "--help") || !strcmp(a, "-h")) {
            sfz_help();
            return 0;
        } else if (!strcmp(a, "--version")) {
            puts("SF Build " SF_BUILD_VERSION);
            return 0;
        } else if (!strncmp(a, "-j", 2) || !strncmp(a, "--jobs=", 7) || !strcmp(a, "--jobs")) {
            const char *n = !strncmp(a, "--jobs=", 7)      ? a + 7
                            : !strncmp(a, "-j", 2) && a[2] ? a + 2
                            : ++i < argc                   ? argv[i]
                                                           : NULL;
            if (!sfz_jobs(n, &p.workers)) {
                sf_priv_error("expected a worker count from 1 to 1000000 (e.g. -j4)", n);
                return 1;
            }
        } else {
            known = false;
            if (!selected && !strcmp(a, "distributed")) {
                selected = known = distributed_command = true;
                cmd = BUILD;
            }
            for (size_t j = 0; !selected && j < sizeof commands / sizeof *commands; j++)
                if (!strcmp(a, commands[j])) {
                    cmd = (int)j;
                    selected = known = true;
                    break;
                }
        }
        if (!known) {
            sf_priv_error(!selected && *a != '-' ? "unknown command" : "unknown argument", a);
            if (!selected && *a != '-')
                sfz_suggest_command(a, commands, sizeof commands / sizeof *commands);
            if (cmd == RUN)
                fputs("  Pass program arguments after --, e.g. build run -- hello\n", stderr);
            else if (cmd == IMPACT || cmd == CONSUMERS)
                fprintf(stderr, "  Usage: build %s -- PATH\n", commands[cmd]);
            else
                fputs("  Run 'build --help' for commands and examples.\n", stderr);
            return 1;
        }
    }
    if (bounds && cmd != IMPACT) {
        sf_priv_error("--bounds requires impact", NULL);
        return 1;
    }
    if (current && (cmd < GRAPH || cmd > IMPACT)) {
        sf_priv_error("--current requires graph, consumers or impact", NULL);
        return 1;
    }
    if ((cmd == CONSUMERS || cmd == IMPACT) && argc - argi != 1) {
        sf_priv_error("expected exactly one path after --", NULL);
        return 1;
    }
    if (cmd != RUN && cmd != BUILD && cmd < PLAN && cmd != CONSUMERS && cmd != IMPACT &&
        argi < argc) {
        sf_priv_error("program arguments require run", argv[argi]);
        return 1;
    }
    if ((watch_args && cmd != WATCH) ||
        ((launcher != NULL || nworkers != 0) != (executor_id != NULL)) ||
        (executor_id && !*executor_id) || (launcher && nworkers) ||
        (distributed_command && !nworkers) || ((ssh || ssh_config) && !nworkers) ||
        (ssh && !*ssh) || (ssh_config && !*ssh_config)) {
        sf_priv_error("invalid watch or executor options", NULL);
        return 1;
    }
    if (((cache_objects && !current) || launcher || nworkers) && cmd != BUILD && cmd != REBUILD &&
        cmd != RUN && cmd != PLAN && cmd != PROVENANCE && cmd != VERIFY && cmd != WATCH) {
        sf_priv_error("execution options require a build or evidence command", NULL);
        return 1;
    }
    if (cmd == HELP) {
        sfz_help();
        return 0;
    }
    if (cmd == VERSION) {
        puts("SF Build " SF_BUILD_VERSION);
        return 0;
    }
    if (strcmp(color, "auto") && strcmp(color, "always") && strcmp(color, "never")) {
        sf_priv_error("invalid color policy (choose auto, always or never)", color);
        return 1;
    }
    static const char *const debug[] = {"-O0", "-g", NULL},
                             *const release[] = {"-O2", "-DNDEBUG", NULL},
                             *const size[] = {"-Os", "-DNDEBUG", NULL},
                             *const sanitize[] = {"-O1", "-g", "-fsanitize=address,undefined",
                                                  "-fno-omit-frame-pointer", NULL},
                             *const sanlink[] = {"-fsanitize=address,undefined", NULL};
    const char *const *extra = NULL, *const *link = NULL;
    if (!strcmp(profile, "debug"))
        extra = debug;
    else if (!strcmp(profile, "release"))
        extra = release;
    else if (!strcmp(profile, "size"))
        extra = size;
    else if (!strcmp(profile, "sanitize")) {
        extra = sanitize;
        link = sanlink;
    } else if (strcmp(profile, "default")) {
        sf_priv_error("unknown profile (choose default, debug, release, size or sanitize)", profile);
        return 1;
    }
    char *objects = NULL, *state = NULL, *out_variant = NULL, *obj_variant = NULL,
         *state_variant = NULL, *cc = NULL, *proxy = NULL;
    char **flags = NULL, **links = NULL;
    SF_Worker pool[1024] = {0};
    size_t worker_total = 0, parsed_workers = 0;
    int status = 1;
    for (size_t i = 0; i < nworkers; i++) {
        const char *arg = worker_specs[i], *comma = strrchr(arg, ',');
        size_t slots;
        if (!comma || comma == arg || !sfz_jobs(comma + 1, &slots) ||
            worker_total > 1000000 - slots) {
            sf_priv_error("expected --worker=HOST,SLOTS", arg);
            goto end;
        }
        char *host = sfz_slice(arg, (size_t)(comma - arg));
        if (!strcmp(host, "local")) {
            free(host);
            host = NULL;
        } else if (!sfz_host(host)) {
            sf_priv_error("invalid worker host", host);
            free(host);
            goto end;
        }
        for (size_t j = 0; j < parsed_workers; j++)
            if ((!host && !pool[j].host) || (host && pool[j].host && !strcmp(host, pool[j].host))) {
                sf_priv_error("duplicate worker", host);
                free(host);
                goto end;
            }
        pool[parsed_workers++] = (SF_Worker){host, slots};
        worker_total += slots;
    }
    if (nworkers && !p.workers)
        p.workers = worker_total;
    SF_Distributed distributed = {pool, nworkers, executor_id, ssh, ssh_config};
    if (!p.sources)
        p.sources = "src";
#ifdef _WIN32
    if (!p.output)
        p.output = "app.exe";
#else
    if (!p.output)
        p.output = "app";
#endif
    if (extra) {
        p.output = out_variant = sfz_variant(p.output, profile, true);
        if (p.objects)
            p.objects = obj_variant = sfz_variant(p.objects, profile, false);
        if (p.state)
            p.state = state_variant = sfz_variant(p.state, profile, false);
        flags = sfz_args(p.flags, sfz_argc(p.flags), extra, sfz_argc(extra), NULL, 0);
        p.flags = (const char *const *)flags;
        if (link) {
            links = sfz_args(p.link_flags, sfz_argc(p.link_flags), link, sfz_argc(link), NULL, 0);
            p.link_flags = (const char *const *)links;
        }
    }
    sfz_project_defaults(&p, &objects, &state);
    if (!sfz_relative(p.sources) || !sfz_relative(p.output) || !sfz_relative(p.objects) ||
        !sfz_relative(p.state)) {
        sf_priv_error("invalid project paths", p.output);
        goto end;
    }
    if (!p.cc && cmd != CLEAN)
        p.cc = cc = sf_find_cc();
    if (cmd == INFO) {
        printf(
            "SF Build %s\nProfile: %s\nMaintenance: historical\nOptimization: %s\nWorkers: %zu\nCompiler: %s\nSources: %s\nOutput: %s\nObjects: %s\nState: %s\n",
            SF_BUILD_VERSION, profile, sfz_opt_name(), p.workers, p.cc ? p.cc : "(not found)",
            p.sources, p.output, p.objects, p.state);
        const char *epoch = sf_env_get("SOURCE_DATE_EPOCH");
        printf("SOURCE_DATE_EPOCH: %s\n", epoch ? epoch : "946684800 (default)");
        const char *const *args[] = {p.flags, p.link_flags};
        for (size_t j = 0; j < 2; j++) {
            printf("%s:", j ? "Link flags" : "C flags");
            for (size_t i = 0; args[j] && args[j][i]; i++)
                printf(" [%s]", args[j][i]);
            putchar('\n');
        }
        status = 0;
        goto end;
    }
    if (cmd >= TARGETS && cmd <= COMPDB) {
        if (json_path) {
            sf_priv_error("event file not supported for structural query", json_path);
            goto end;
        }
        sfz_QueryView view = {.q = cmd == COMPDB ? SF_INSPECT_TARGETS
                                                 : (SF_Inspection)(cmd - TARGETS),
                              .path = argi < argc ? argv[argi] : NULL,
                              .compdb = cmd == COMPDB,
                              .current = current,
                              .cache_objects = cache_objects,
                              .bounds = bounds};
        /* All non-compdb views only require the declared paths, not a compiler. */
        status = sfz_project(p, cmd != COMPDB && !current, sfz_project_view, &view) == SF_ERROR;
        goto end;
    }
    if (cmd == PARALLEL || cmd == REDUNDANT) {
        if (json_path) {
            sf_priv_error("event file not supported for structural query", json_path);
            goto end;
        }
        sfz_AnalysisView view = {(const char *const *)(argv + argi), (size_t)(argc - argi),
                                 cmd == REDUNDANT};
        status = sfz_project(p, cmd == PARALLEL, sfz_analysis_view, &view) == SF_ERROR;
        goto end;
    }
    SF_Executor executor = {0};
    char identity[65];
    if (launcher) {
        sf_priv_Stat st;
        proxy = sf_find_tool(launcher);
        if (!proxy || sf_priv_stat(proxy, &st) || !sf_priv_isreg(st.st_mode)) {
            sf_priv_error("invalid execution launcher", launcher);
            goto end;
        }
        sf_priv_Hash h = sf_priv_hash_init();
        sfz_Digest digest;
        sfz_text(&h, executor_id);
        sfz_text(&h, proxy);
        sfz_stat_hash(&h, &st);
        sf_priv_hash_end(&h, digest);
        sfz_hex(digest, identity);
        executor = (SF_Executor){identity, proxy, sfz_proxy_start};
    }
    sfz_Report r = {.output = p.output, .plan = cmd == PLAN || cmd == PROVENANCE,
                    .provenance = cmd == PROVENANCE,
                    .stats = stats,
                    .explain = explain,
                    .progress = sfz_terminal(),
                    .color =
                        !strcmp(color, "always") || (!strcmp(color, "auto") && sfz_color_auto())};
    if (json_path) {
        size_t sn = strlen(p.state);
        bool lock_path = !strncmp(json_path, p.state, sn) && !strcmp(json_path + sn, ".lock");
        char *cache_dir = sfz_cat(p.state, ".artifacts", false);
        bool cache_path = sfz_under(json_path, cache_dir) || sfz_under(cache_dir, json_path);
        free(cache_dir);
        char *guard = sfz_cat(p.state, ".remote-pending", false);
        bool guard_path = sfz_under(json_path, guard) || sfz_under(guard, json_path);
        free(guard);
        if (guard_path || cache_path || !sfz_relative(json_path) ||
            sfz_under(json_path, p.sources) || sfz_under(json_path, p.objects) ||
            !strcmp(json_path, p.output) || !strcmp(json_path, p.state) || lock_path ||
            sfz_parent(json_path, false) != SF_REUSED) {
            sf_priv_error("unsafe event file path (use a relative path outside sources and products)", json_path);
            goto end;
        }
        r.json = fopen(json_path, "wx");
        if (!r.json) {
            int err = errno;
            if (err == EEXIST)
                sf_priv_error("event file already exists; choose a new --json=FILE", json_path);
            else {
                sf_priv_error("cannot create event file", json_path);
                fprintf(stderr, "  %s\n", strerror(err));
            }
            goto end;
        }
#ifndef _WIN32
        if (fcntl(fileno(r.json), F_SETFD, FD_CLOEXEC) < 0) {
            fclose(r.json);
            sf_priv_error("cannot protect event descriptor", json_path);
            goto end;
        }
#endif
    }
    r.previous = sfz_observer;
    bool old_pretty = sfz_pretty;
    sfz_pretty = r.progress;
    sf_set_log(log);
    sf_set_observer((SF_Observer){.event = sfz_report,
                                  .user = &r,
                                  .metrics = stats ? &r.metrics : r.previous.metrics,
                                  .no_timing = !(r.progress || stats || r.json ||
                                                 (r.previous.event && !r.previous.no_timing))});
    if (cmd == CLEAN)
        status = !sf_project_clean(p);
    else if (cmd != REBUILD || sf_project_clean(p)) {
        SF_Options o = {.targets = (const char *const *)(argv + argi),
                        .ntargets = cmd == RUN ? 0 : (size_t)(argc - argi),
                        .plan = cmd == PLAN || cmd == PROVENANCE,
                        .discovery_output_independent = true,
                        .executor = launcher ? &executor : NULL,
                        .provenance = cmd == PROVENANCE ? sfz_provenance_json : NULL,
                        .distributed = nworkers ? &distributed : NULL};
        sfz_ProjectWatch w = {p,
                              {.options = o,
                               .result = SF_ERROR,
                               .verify = cmd == VERIFY,
                               .cache_objects = cache_objects}};
        SF_Result build = cmd == WATCH ? sfz_watch_loop(sfz_watch_project, &w, (unsigned)interval,
                                                        rounds, NULL, NULL)
                                       : sfz_watch_project(&w);
        if (build != SF_ERROR) {
            status = 0;
            if (cmd == RUN) {
                char *exe = sf_path_join(".", p.output);
                char **args = sfz_args(&exe, 1, argv + argi, (size_t)(argc - argi), NULL, 0);
                SF_Process child = {0};
                int code;
                double start = sfz_clock();
                bool ok = sf_process_start(&(SF_Command){.argv = args}, &child) &&
                          sf_process_wait(&child, &code);
                status = ok ? code : 1;
                SFZ_EVENT(.kind = SF_EVENT_RUN, .task = SIZE_MAX, .path = p.output,
                          .result = ok && code == 0 ? SF_EXECUTED : SF_ERROR,
                          .exit_code = ok ? code : -1, .seconds = sfz_elapsed(start));
                free(args);
                free(exe);
            }
        }
    }
    if (stats) {
        if (r.json)
            fprintf(
                r.json,
                "{\"schema\":1,\"event\":\"metrics\",\"allocation_requests\":%llu,\"file_probes\":%llu,\"tree_entries\":%llu,\"transfer_bytes\":%llu,\"fingerprints\":%llu,\"evidence_hits\":%llu,\"evidence_reads\":%llu,\"changed_products\":%llu,\"reinvestigations\":%llu,\"cache_hits\":%llu,\"cache_stores\":%llu,\"local_dispatches\":%llu,\"remote_dispatches\":%llu,\"remote_uncertain\":%llu}\n",
                (unsigned long long)r.metrics.allocation_requests,
                (unsigned long long)r.metrics.file_probes,
                (unsigned long long)r.metrics.tree_entries,
                (unsigned long long)r.metrics.transfer_bytes,
                (unsigned long long)r.metrics.fingerprints,
                (unsigned long long)r.metrics.evidence_hits,
                (unsigned long long)r.metrics.evidence_reads,
                (unsigned long long)r.metrics.changed_products,
                (unsigned long long)r.metrics.reinvestigations,
                (unsigned long long)r.metrics.cache_hits,
                (unsigned long long)r.metrics.cache_stores,
                (unsigned long long)r.metrics.local_dispatches,
                (unsigned long long)r.metrics.remote_dispatches,
                (unsigned long long)r.metrics.remote_uncertain);
        fprintf(
            stderr,
            "[SF] metrics: %llu allocation requests | %llu probes | %llu tree entries | %llu transfer bytes | %llu fingerprints | %llu transported digests | %llu byte reads | %llu changed products | %llu reinvestigations | %llu cache hits | %llu cache stores | %llu local dispatches | %llu SSH dispatches | %llu unconfirmed\n",
            (unsigned long long)r.metrics.allocation_requests,
            (unsigned long long)r.metrics.file_probes, (unsigned long long)r.metrics.tree_entries,
            (unsigned long long)r.metrics.transfer_bytes,
            (unsigned long long)r.metrics.fingerprints, (unsigned long long)r.metrics.evidence_hits,
            (unsigned long long)r.metrics.evidence_reads,
            (unsigned long long)r.metrics.changed_products,
            (unsigned long long)r.metrics.reinvestigations,
            (unsigned long long)r.metrics.cache_hits, (unsigned long long)r.metrics.cache_stores,
            (unsigned long long)r.metrics.local_dispatches,
            (unsigned long long)r.metrics.remote_dispatches,
            (unsigned long long)r.metrics.remote_uncertain);
        if (r.previous.metrics) {
            r.previous.metrics->allocation_requests += r.metrics.allocation_requests;
            r.previous.metrics->file_probes += r.metrics.file_probes;
            r.previous.metrics->tree_entries += r.metrics.tree_entries;
            r.previous.metrics->transfer_bytes += r.metrics.transfer_bytes;
            r.previous.metrics->fingerprints += r.metrics.fingerprints;
            r.previous.metrics->evidence_hits += r.metrics.evidence_hits;
            r.previous.metrics->evidence_reads += r.metrics.evidence_reads;
            r.previous.metrics->changed_products += r.metrics.changed_products;
            r.previous.metrics->reinvestigations += r.metrics.reinvestigations;
            r.previous.metrics->cache_hits += r.metrics.cache_hits;
            r.previous.metrics->cache_stores += r.metrics.cache_stores;
            r.previous.metrics->local_dispatches += r.metrics.local_dispatches;
            r.previous.metrics->remote_dispatches += r.metrics.remote_dispatches;
            r.previous.metrics->remote_uncertain += r.metrics.remote_uncertain;
        }
    }
    sf_set_observer(r.previous);
    sf_set_log(old_log);
    sfz_pretty = old_pretty;
    if (r.json) {
        bool failed = ferror(r.json) != 0;
        if (fclose(r.json))
            failed = true;
        if (failed) {
            sf_priv_error("event file write failed", json_path);
            status = 1;
        }
    }
end:
    for (size_t i = 0; i < parsed_workers; i++)
        free((void *)pool[i].host);
    free(objects);
    free(state);
    free(out_variant);
    free(obj_variant);
    free(state_variant);
    free(cc);
    free(proxy);
    free(flags);
    free(links);
    return status;
}
int sf_main_at(int argc, char **argv, SF_Project p, const char *source) {
    if (argc == 2 &&
        (!strcmp(argv[1], "help") || !strcmp(argv[1], "--help") || !strcmp(argv[1], "-h") ||
         !strcmp(argv[1], "version") || !strcmp(argv[1], "--version")))
        return sf_project_main(argc, argv, p);
    for (int i = 1; i < argc && strcmp(argv[i], "--"); i++)
        if (!strcmp(argv[i], "plan") || !strcmp(argv[i], "provenance") ||
            !strcmp(argv[i], "parallel") || !strcmp(argv[i], "redundant"))
            return sf_project_main(argc, argv, p);
    return sf_self_at(argc, argv, source) ? sf_project_main(argc, argv, p) : 1;
}
#undef SFZ_METRIC
#undef SFZ_EVENT
#undef SFZ_TASK_LIMIT
#undef SFZ_PUSH
#ifndef _WIN32
#undef sf_priv_lstat
#undef sf_priv_stat
#undef sf_priv_fstat
#undef sf_priv_isreg
#undef sf_priv_isdir
#undef sf_priv_close
#undef sf_priv_read
#undef sf_priv_fdopen
#undef sf_priv_unlink
#undef sf_priv_temp
#endif
#undef SF_BUILD_PRIV_NO_STREAM
#endif /* SF_BUILD_IMPLEMENTATION */
