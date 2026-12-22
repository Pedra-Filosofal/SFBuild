#define SF_BUILD_IMPLEMENTATION
#include "sf_build_v2.h"
#include <assert.h>

/* Exhaust the small contract model and compare direct and split maintenance. */
typedef struct {
    SF_Truth inputs, complete, reuse, stable, terminal;
    bool ran, success;
} Model;
static int live;
static bool observe(void *s, void **out) {
    Model *r = malloc(sizeof *r);
    assert(r);
    *r = *(Model *)s;
    *out = r;
    live++;
    return true;
}
static void release(void *r) {
    live--;
    free(r);
}
static SF_Verdict contract(const void *v, SF_Contract k) {
    const Model *r = v;
    return (SF_Verdict){k == SF_INPUTS ? r->inputs : r->ran ? r->terminal : r->complete, 7, 3};
}
static SF_Verdict relation(const void *a, const void *b, SF_Relation k) {
    const Model *x = a, *y = b;
    if (k == SF_RESULT_EQ)
        return (SF_Verdict){x->terminal == y->terminal ? SF_TRUE : SF_FALSE, 0, 0};
    if (k == SF_STABLE)
        assert(!x->ran && y->ran);
    return (SF_Verdict){k == SF_STABLE ? x->stable : x->reuse, 9, 1};
}
static bool transform(void *s) {
    Model *m = s;
    assert(!m->ran);
    m->ran = true;
    return m->success;
}
static void core(void) {
    for (unsigned i = 0; i < 4096; i++) {
        Model m = {i&3, (i>>2)&3, (i>>4)&3, (i>>6)&3, (i>>8)&3, false, (i&1024)!=0};
        const Model *old = i&2048 ? &m : NULL;
        SF sf = {&m, observe, contract, relation, transform, release};
        bool check = old && m.complete == SF_TRUE;
        bool reuse = check && m.reuse == SF_TRUE;
        bool error = m.complete == SF_EVAL_ERROR || (check && m.reuse == SF_EVAL_ERROR);
        bool run = !error && !reuse && m.inputs == SF_TRUE;
        SF_Result expected = reuse ? SF_REUSED :
            run && m.success && m.stable == SF_TRUE && m.terminal == SF_TRUE ? SF_EXECUTED : SF_ERROR;
        void *r;
        Model other = m;
        other.reuse = SF_FALSE;
        assert(sf_result_eq(&sf, &m, &other).truth == SF_TRUE);
        other.terminal = (SF_Truth)((m.terminal+1)%4);
        assert(sf_result_eq(&sf, &m, &other).truth == SF_FALSE);
        assert(sf_maintain(&sf, old, &r) == expected);
        assert(m.ran == run && !!r == (expected != SF_ERROR));
        if (r) release(r);
        m.ran = false;
        SF_Transition t = {0};
        SF_Result k = sf_begin(&t, &sf, old);
        if (k == SF_PENDING) {
            if (sf_start(&t)) {
                assert(!sf_start(&t) && !sf_dispose(&t) && !sf_take(&t));
                k = sf_collect(&t, transform(&m));
                assert(sf_collect(&t, true) == SF_ERROR);
            } else {
                assert(t.phase == SF_CONDITIONAL && t.verdict.coordinate == 3);
                k = SF_ERROR;
            }
        }
        assert(k == expected && m.ran == run);
        assert(sf_dispose(&t) && live == 0);
    }
}

static bool stopped(void *user, const char *path) {
    unsigned *confirmations = user;
    assert(strstr(path, "ticket-"));
    return (*confirmations)++ > 0;
}
static void recovery(void) {
    unsigned count = 0;
    assert(sf_recover_remote("remote", NULL, NULL) == SF_REUSED);
    assert(sf_mkdirs("remote.remote-pending"));
    FILE *ticket = fopen("remote.remote-pending/ticket-123456", "wb");
    assert(ticket && !fclose(ticket));
    assert(sf_recover_remote("remote", NULL, NULL) == SF_PENDING);
    assert(sf_recover_remote("remote", stopped, &count) == SF_PENDING);
    assert(sf_recover_remote("remote", stopped, &count) == SF_EXECUTED);
    assert(count == 2 && sf_recover_remote("remote", NULL, NULL) == SF_REUSED);
    assert(sf_mkdirs("remote.remote-pending"));
    assert(sf_recover_remote("remote", NULL, NULL) == SF_EXECUTED);
}
static unsigned started, running, peak;
static SF_Truth action_eq[4], result_eq[4];
static bool provenance(void *user, const SF_Provenance *row) {
    (void)user;
    assert(row->task < 4);
    action_eq[row->task] = row->action_equal;
    result_eq[row->task] = row->result_equal;
    return true;
}
static size_t captured;
static bool stop(void *u) {
    (void)u;
    return true;
}
static void capture(void *u, size_t task, const void *data, size_t n) {
    (void)u;
    assert(task < 4);
    for (size_t i = 0; i < n; i++)
        assert(((const unsigned char *)data)[i] == 'z');
    captured += n;
}
static void event(void *u, const SF_Event *e) {
    (void)u;
    if (e->kind == SF_EVENT_START)
        started |= 1u << e->task;
    if (e->kind == SF_EVENT_START && ++running > peak)
        peak = running;
    if (e->kind == SF_EVENT_FINISH)
        running--;
}
static void write_file(const char *path, int byte) {
    FILE *f = fopen(path, "wb");
    assert(f && fputc(byte, f) != EOF && fclose(f) == 0);
}
static int read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    assert(f);
    int c = fgetc(f);
    assert(fclose(f) == 0);
    return c;
}
static void check(SF_Profile *p, SF_Options o, SF_Result expected, unsigned mask) {
    started = 0;
    SF_Result result = sf_build(p, o);
    if (result != expected || started != mask) {
        fprintf(stderr, "expected %d/%u got %d/%u\n", expected, mask, result, started);
        abort();
    }
}
static SF_Expansion expand(void *ctx, size_t i, SF_Stage *stage) {
    SF_Step *steps = ctx;
    if (i >= 2)
        return SF_STAGE_END;
    stage->profile = (SF_Profile){"src", i ? "products" : "config", steps+i, 1, 1};
    if (i && read_file("gen") != 'b')
        return SF_STAGE_ERROR;
    return SF_STAGE_NEXT;
}
static SF_Expansion expand_overlap(void *ctx, size_t i, SF_Stage *stage) {
    SF_Expansion next = expand(ctx, i, stage);
    if (next == SF_STAGE_NEXT && i)
        stage->profile.root = "stage-src";
    return next;
}
static void source_text(const char *path, const char *text) {
    FILE *f = fopen(path, "wb");
    assert(f && fputs(text, f) >= 0 && !fclose(f));
}
static void wire_format(void) {
    FILE *file = fopen("wire.bin", "w+b");
    assert(file);
    sfz_Writer writer = {.f=file, .h=sf_priv_hash_init(), .ok=true};
    sfz_write32(&writer, 0x0a0b0c);
    assert(sfz_writer_done(&writer));
    rewind(file);
    unsigned char bytes[4];
    assert(fread(bytes, 1, 4, file) == 4);
    assert(!memcmp(bytes, "\x0c\x0b\x0a\x00", 4));
    rewind(file);
    sfz_Wire wire;
    uint32_t value;
    assert(sfz_wire_begin(&wire, file, 36));
    assert(sfz_get32(&wire, &value) && value == 0x0a0b0c);
    assert(!sfz_get32(&wire, &value));
    assert(sfz_wire_done(&wire, true));
}
static void native_project(void) {
#ifdef __clang__
    char *llvm_ar = sf_find_tool("llvm-ar");
    const char *cc = "clang", *cxx = "clang++", *ar = llvm_ar ? "llvm-ar" : "ar";
    free(llvm_ar);
#else
    const char *cc = "gcc", *cxx = "g++", *ar = "ar";
#endif
    assert(sf_mkdirs("native"));
    assert(sf_mkdirs("headers/low/sub"));
    source_text("headers/low/sub/value.h", "#define VALUE 12\n");
    source_text("native/value.c", "#include <sub/value.h>\nint value(void) { return VALUE; }\n");
    source_text("native/main.cpp", "extern \"C\" int value();\nint main() { return value(); }\n");
    const char *includes[] = {"-Iheaders/high", "-I", "headers/low", NULL};
    SF_Unit value = {.source="native/value.c", .object="build/value.o"};
    SF_Unit main_cpp = {.source="native/main.cpp", .object="build/main.o"};
    SF_NativeTarget targets[] = {
        {.kind=SF_ARCHIVE, .tools={.compiler=cc, .archiver=ar, .compile_flags=includes},
         .output="build/value.a", .units=&value, .nunits=1},
        {.kind=SF_PROGRAM, .tools={.compiler=cxx}, .output="build/demo.exe",
         .units=&main_cpp, .nunits=1, .libraries=SF_ARGS("build/value.a")}
    };
    SF_Native p = {"native", "build/native.state", targets, 2, 3};
    assert(sf_native_build(&p, (SF_Options){.plan=true}) == SF_PENDING);
    for (int pass = 0; pass < 2; pass++) {
        started = 0;
        assert(sf_native_build(&p, (SF_Options){0}) == SF_EXECUTED);
        assert(started == (pass ? 11u : 15u));
        assert(sf_native_build(&p, (SF_Options){0}) == SF_REUSED);
        assert(sf_copy_file("build/demo.exe", "install/demo.exe") == SF_EXECUTED);
        assert(sf_copy_file("build/demo.exe", "install/demo.exe") == SF_REUSED);
        char *args[] = {"./install/demo.exe", NULL};
        SF_Process child = {0};
        int code;
        assert(sf_process_start(&(SF_Command){.argv=args}, &child));
        assert(sf_process_wait(&child, &code) && code == 12 + pass);
        if (!pass) {
            assert(sf_mkdirs("headers/high/sub"));
            source_text("headers/high/sub/value.h", "#define VALUE 13\n");
            assert(sf_native_build(&p, (SF_Options){.plan=true}) == SF_PENDING);
        }
    }
    assert(!remove("headers/high/sub/value.h"));
    started = 0;
    assert(sf_native_build(&p, (SF_Options){0}) == SF_EXECUTED);
    assert(started == 11u);
    assert(sf_native_clean(&p));
}

static void msvc_dependency_json(char *exe) {
    assert(sf_mkdirs("msvc-src"));
    write_file("msvc-src/in", 'a');
    write_file("outside header", 'x');
    const char *in[] = {"msvc-src/in"}, *out[] = {"msvc-out"};
    char *cmd[] = {exe, "msvc-src/in", "msvc-out", "msvc-json", NULL};
    SF_Step task = {cmd, in, 1, out, 1, "deps.sf-tmp.msvc.json"};
    SF_Profile p = {"msvc-src", "msvc-state", &task, 1, 1};
    check(&p, (SF_Options){0}, SF_EXECUTED, 1);
    check(&p, (SF_Options){0}, SF_REUSED, 0);
    write_file("outside header", 'y');
    check(&p, (SF_Options){0}, SF_EXECUTED, 1);
    cmd[3] = "msvc-invalid";
    check(&p, (SF_Options){0}, SF_ERROR, 1);
}

static bool test_exists(const char *path) {
    sf_priv_Stat st;
    return sf_priv_probe(path, &st, false) == SF_REUSED;
}
static void await_test_file(const char *path) {
    for (int i = 0; i < 500 && !test_exists(path); ++i)
        sfz_pause(20);
    assert(test_exists(path));
}
static int lock_child(bool hold) {
    if (!hold)
        write_file("lock-attempted", 1);
    int fd = sf_priv_lock("shared-test.lock");
    assert(fd >= 0);
    write_file(hold ? "lock-held" : "lock-acquired", 1);
    if (hold)
        await_test_file("lock-release");
#ifdef _WIN32
    assert(!_close(fd));
#else
    assert(!close(fd));
#endif
    return 0;
}
static void shared_lock_protocol(char *exe) {
    char *hold[] = {exe, "--lock-hold", NULL};
    char *waiter[] = {exe, "--lock-wait", NULL};
    SF_Process first = {0}, second = {0};
    assert(sf_process_start(&(SF_Command){.argv=hold}, &first));
    await_test_file("lock-held");
    assert(sf_process_start(&(SF_Command){.argv=waiter}, &second));
    await_test_file("lock-attempted");
    sfz_pause(150);
    bool blocked = !test_exists("lock-acquired");
    write_file("lock-release", 1);
    int first_code, second_code;
    assert(sf_process_wait(&first, &first_code) && !first_code &&
           sf_process_wait(&second, &second_code) && !second_code);
    assert(blocked && test_exists("lock-acquired"));
}
static int mock_ssh(int argc, char **argv) {
    static const char prefix[] = "cd '/worker root' && test -f '";
    const char *script = argv[argc-1];
    assert(!strncmp(script, prefix, sizeof prefix-1) && strstr(script, " 'two words' "));
    const char *start = script + sizeof prefix-1, *end = strchr(start, '\'');
    assert(end && !strncmp(start, "wire-state.remote-pending/ticket-", 33));
    char *ticket = sfz_slice(start, (size_t)(end-start));
    assert(sfz_relative(ticket) && test_exists(ticket));
    bool disconnect = sf_env_get("SF_TEST_SSH_DISCONNECT") != NULL;
    if (!disconnect) {
        write_file("wire-product", read_file("wire-src/in"));
        assert(sfz_remove(ticket));
    }
    free(ticket);
    return disconnect ? 255 : 0;
}
static void mapped_ssh_protocol(char *exe) {
    char *tool = sf_find_cc();
    assert(tool && sf_mkdirs("wire-src"));
    write_file("wire-src/in", 'a');
    const char *in[] = {"wire-src/in"}, *out[] = {"wire-product"};
    char *argv[] = {(char *)sf_path_name(tool), "two words", NULL};
    SF_Step step = {argv, in, 1, out, 1, NULL};
    SF_Profile p = {"wire-src", "wire-state", &step, 1, 1};
    SF_Worker worker = {"test-worker", 1};
    SF_Distributed d = {.workers=&worker, .n=1, .identity="test-transport-v1",
                        .ssh=exe, .workspace="/worker root"};
    SF_Options o = {.distributed=&d};
    check(&p, o, SF_EXECUTED, 1);
    assert(read_file(out[0]) == 'a' && sf_recover_remote(p.state, NULL, NULL) == SF_REUSED);
    check(&p, o, SF_REUSED, 0);
    write_file(in[0], 'b');
    assert(sf_env_set("SF_TEST_SSH_DISCONNECT", "1"));
    check(&p, o, SF_ERROR, 1);
    assert(sf_env_set("SF_TEST_SSH_DISCONNECT", NULL));
    assert(sf_recover_remote(p.state, NULL, NULL) == SF_PENDING);
    check(&p, o, SF_ERROR, 0);
    unsigned confirmations = 1; /* The mock exited without starting a writer. */
    assert(sf_recover_remote(p.state, stopped, &confirmations) == SF_EXECUTED);
    check(&p, o, SF_EXECUTED, 1);
    assert(read_file(out[0]) == 'b');
    free(tool);
}
#ifndef _WIN32
static void shared_ssh_smoke(void) {
    const char *host = sf_env_get("SF_TEST_SSH_HOST");
    if (!host || !*host)
        return;
    assert(sf_mkdirs("shared-ssh-src"));
    write_file("shared-ssh-src/in", 's');
    const char *in[] = {"shared-ssh-src/in"}, *out[] = {"shared-ssh-product"};
    char *argv[] = {"/bin/sh", "-c", "cat shared-ssh-src/in > shared-ssh-product", NULL};
    SF_Step step = {argv, in, 1, out, 1, NULL};
    SF_Profile p = {"shared-ssh-src", "shared-ssh-state", &step, 1, 1};
    SF_Worker worker = {host, 1};
    SF_Distributed d = {.workers=&worker, .n=1, .identity="shared-ssh-smoke-v1"};
    check(&p, (SF_Options){.distributed=&d}, SF_EXECUTED, 1);
    assert(read_file(out[0]) == 's' && sf_recover_remote(p.state, NULL, NULL) == SF_REUSED);
}
#endif

#ifdef _WIN32
static void unicode_windows(void) {
    const char *dir = "unicode-\xe6\x97\xa5", *name = "argument-\xe7\x8c\xab";
    char *old = sf_cwd(), *exe = sfz_public(sf_priv_executable(NULL));
    assert(old && exe && sf_mkdirs(dir) && sf_chdir(dir));
    char *cwd = sf_cwd();
    assert(cwd && sfz_suffix(cwd, dir));
    free(cwd);
    assert(sf_env_set("SF_TEST_UNICODE", name) && !strcmp(sf_env_get("SF_TEST_UNICODE"), name));
    const char *value = sf_env_get("SF_TEST_UNICODE");
    (void)sf_env_get("PATH");
    assert(!strcmp(value, name) && sf_env_set("SF_TEST_UNICODE", NULL));
    assert(sf_copy_file(exe, "child-\xe7\x8c\xab.exe") == SF_EXECUTED);
    char *argv[] = {"./child-\xe7\x8c\xab.exe", "--unicode-child", NULL};
    SF_Command cmd = {.argv=argv, .out="log-\xe6\x97\xa5"};
    SF_Process child = {0};
    int code;
    assert(sf_process_start(&cmd, &child) && sf_process_wait(&child, &code) && !code);
    FILE *log = sf_priv_fopen(cmd.out, "rb");
    assert(log && fgetc(log) == 'Y' && !fclose(log));
    SF_Paths paths = {0};
    assert(sf_sources(".", ".exe", false, &paths) && paths.n == 1 &&
           sfz_suffix(paths.v[0], "child-\xe7\x8c\xab.exe"));
    sf_paths_free(&paths);
    wchar_t *wide[] = {L"recipe", L"--help", NULL};
    assert(!sf_project_wmain(2, wide, (SF_Project){0}));
    assert(sf_chdir(old) && sf_remove_tree(dir));
    free(old);
    free(exe);
}
static bool coff_project(SF_Driver driver) {
    bool clang = driver == SF_DRIVER_CLANG_CL;
    const char *cc = clang ? "clang-cl" : "cl";
    const char *ar = clang ? "llvm-lib" : "lib";
    const char *ld = clang ? "lld-link" : "link";
    char *ctool = sf_find_tool(cc), *atool = sf_find_tool(ar), *ltool = sf_find_tool(ld);
    bool available = ctool && atool && ltool;
    free(ctool); free(atool); free(ltool);
    if (!available)
        return false;
    const char *ccflags[] = {"--target=x86_64-pc-windows-msvc", "/X", "/Icoff-high", "/Icoff-low", NULL};
    const char *ldflags[] = {"/NODEFAULTLIB", "/ENTRY:entry", "/SUBSYSTEM:CONSOLE", NULL};
    assert(sf_mkdirs("coff-low") && sf_mkdirs("coff-src"));
    source_text("coff-low/value.h", "#define VALUE 11\n");
    source_text("coff-src/value.c", "#include <value.h>\nint value(void) { return VALUE; }\n");
    source_text("coff-src/app.c", "int value(void);\nint entry(void) { return value(); }\n");
    SF_Unit value = {"coff-src/value.c", "coff-obj/value.obj", NULL, 0};
    SF_Unit app = {"coff-src/app.c", "coff-obj/app.obj", NULL, 0};
    SF_NativeTarget targets[] = {
        {.kind=SF_ARCHIVE, .tools={.compiler=cc, .archiver=ar, .driver=driver,
                                  .compile_flags=ccflags+!clang},
         .output="coff-obj/value.lib", .units=&value, .nunits=1},
        {.kind=SF_PROGRAM, .tools={.compiler=cc, .linker=ld, .driver=driver,
                                  .compile_flags=ccflags+!clang},
         .output="coff-obj/app.exe", .units=&app, .nunits=1,
         .libraries=SF_ARGS("coff-obj/value.lib"), .link_flags=ldflags}
    };
    SF_Native p = {"coff-src", "coff-obj/state", targets, 2, 2};
    for (int pass = 0; pass < 2; ++pass) {
        assert(sf_native_build(&p, (SF_Options){0}) == SF_EXECUTED);
        assert(sf_native_build(&p, (SF_Options){0}) == SF_REUSED);
        char *argv[] = {"./coff-obj/app.exe", NULL};
        SF_Process child = {0};
        int code;
        assert(sf_process_start(&(SF_Command){.argv=argv}, &child) &&
               sf_process_wait(&child, &code) && code == 11+pass);
        if (!pass) {
            assert(sf_mkdirs("coff-high"));
            source_text("coff-high/value.h", "#define VALUE 12\n");
        }
    }
    assert(sf_native_clean(&p) && sf_remove_tree("coff-high"));
    printf("Passed %s toolchain\n", cc);
    return true;
}
#endif
enum { bulk_count = 130 };
static void bulk(char *exe, bool child) {
    char src[bulk_count][24], out[bulk_count][24];
    const char *inputs[bulk_count], *outputs[bulk_count];
    if (!child)
        assert(sf_mkdirs("bulk-src"));
    for (int i = 0; i < bulk_count; ++i) {
        snprintf(src[i], sizeof src[i], "bulk-src/%03d", i);
        snprintf(out[i], sizeof out[i], "bulk-out/%03d", i);
        inputs[i] = src[i];
        outputs[i] = out[i];
        if (child)
            write_file(out[i], read_file(src[i]));
        else
            write_file(src[i], i);
    }
    if (child)
        return;
    char *cmd[] = {exe, "bulk-src", "bulk-out", "bulk", NULL};
    SF_Step step = {cmd, inputs, bulk_count, outputs, bulk_count, NULL};
    SF_Profile p = {"bulk-src", "bulk-state", &step, 1, 4};
    SF_Options o = {0};
    check(&p, o, SF_EXECUTED, 1);
    p.workers = 1;
    check(&p, o, SF_REUSED, 0);
    p.workers = 4;
    check(&p, o, SF_REUSED, 0);
    assert(!remove(out[129]));
    check(&p, o, SF_EXECUTED, 1);
    assert(read_file(out[129]) == 129);
    write_file(src[127], 200);
    check(&p, o, SF_EXECUTED, 1);
    assert(read_file(out[127]) == 200);
    check(&p, o, SF_REUSED, 0);
}
int main(int argc, char **argv) {
#ifdef _WIN32
    if (argc == 3 && !strcmp(argv[2], "--msvc-only")) {
        assert(sf_chdir(argv[1]));
        sf_set_observer((SF_Observer){.event=event});
        msvc_dependency_json(argv[0]);
        unicode_windows();
        if (!coff_project(SF_DRIVER_MSVC)) {
            fputs("MSVC Developer Command Prompt with cl, link and lib required\n", stderr);
            return 1;
        }
        return 0;
    }
#elif defined(__linux__)
    if (argc == 2 && !strcmp(argv[1], "--check-exec-without-proc")) {
        assert(access("/proc/self/exe", F_OK) != 0);
        char *path = sf_priv_executable(NULL);
        char *expected = realpath(argv[0], NULL);
        assert(path && expected && !strcmp(path, expected));
        free(path);
        free(expected);
        return 0;
    }
#endif
    if (argc > 5 && !strcmp(argv[1], "-n"))
        return mock_ssh(argc, argv);
    if (argc == 2 && (!strcmp(argv[1], "--lock-hold") || !strcmp(argv[1], "--lock-wait")))
        return lock_child(!strcmp(argv[1], "--lock-hold"));
    if (argc == 2 && !strcmp(argv[1], "--unicode-child")) {
        puts("Y");
        return 0;
    }
    if (argc == 4) {
        if (!strcmp(argv[3], "bulk")) {
            bulk(argv[0], true);
            return 0;
        }
        if (!strcmp(argv[3], "tree")) {
            assert(sf_mkdirs("bundle/empty") && sf_mkdirs("bundle/sub"));
            write_file("bundle/sub/data", read_file(argv[1]));
            return 0;
        }
        if (!strcmp(argv[3], "read-tree")) {
            write_file(argv[2], read_file("bundle/sub/data"));
            return 0;
        }
        if (!strcmp(argv[3], "unstable"))
            write_file("src/a", 'x');
        if (!strcmp(argv[3], "unstable-lookup"))
            write_file("lookup/new.h", 'x');
        if (!strcmp(argv[3], "fail"))
            return 3;
        if (!strcmp(argv[3], "no-product"))
            return 0;
        if (!strcmp(argv[3], "verbose"))
            for (int i = 0; i < 100000; i++)
                fputc('z', i % 2 ? stderr : stdout);
        if (!strcmp(argv[3], "dep")) {
            FILE *f = fopen("deps.d", "wb");
            assert(f && fputs("sf: src/a src/h\\ file\n", f) >= 0 && fclose(f) == 0);
        }
        if (!strcmp(argv[3], "msvc-json") || !strcmp(argv[3], "msvc-invalid"))
            source_text("deps.sf-tmp.msvc.json", !strcmp(argv[3],"msvc-json")
                        ? "{\"Version\":\"1.2\",\"Data\":{\"Source\":\"msvc-src/in\",\"Includes\":[\"outside\\u0020header\"],\"ImportedModules\":[],\"ImportedHeaderUnits\":[]}}"
                        : "{\"Version\":\"1.2\",\"Data\":{\"Source\":\"msvc-src/in\",\"Includes\":[],\"ImportedModules\":[{}]}}");
        int c = read_file(argv[1]);
        write_file(argv[2], argv[3][0] == 'p' ? '1' : c);
        return 0;
    }
    core();
    assert(argc == 2 && sf_chdir(argv[1]));
    recovery();
    wire_format();
    assert(sf_mkdirs("src"));
    write_file("src/a", 'a');
    char *produce[] = {argv[0], "src/a", "gen", "copy", NULL};
    char *consume[] = {argv[0], "gen", "bytes", "copy", NULL};
    char *physical[] = {argv[0], "gen", "stamp", "copy", NULL};
    char *presence[] = {argv[0], "gen", "exists", "presence", NULL};
    const char *paths[] = {"src/a", "gen", "bytes", "stamp", "exists"};
    SF_Step steps[] = {
        {produce, paths, 1, paths+1, 1, NULL},
        {consume, paths+1, 1, paths+2, 1, NULL},
        {physical, paths+1, 1, paths+3, 1, NULL},
        {presence, paths+1, 1, paths+4, 1, NULL}
    };
    SF_Profile p = {"src", "state", steps, 4, 3};
    SF_Projection content = SF_CONTENT, stamp = SF_STAMP, exists = SF_EXISTS;
    const SF_Projection *projection[] = {&content, &content, &stamp, &exists};
    const char *none[] = {NULL}, *selected[] = {"SF_TEST_FLAG", NULL};
    const char *const *env[] = {selected, none, none, none};
    SF_Options o = {.projection = projection, .environment = env};
    sf_set_observer((SF_Observer){.event = event});
    bulk(argv[0], false);
    o.plan = true;
    check(&p, o, SF_PENDING, 0);
    assert(!fopen("state","rb") && !fopen("gen","rb"));
    o.plan = false;
    check(&p, o, SF_EXECUTED, 15);
    check(&p, o, SF_REUSED, 0);
    write_file("src/a", 'a');
    check(&p, o, SF_REUSED, 0);
    assert(sf_env_set("SF_TEST_FLAG", "changed"));
    o.plan = true;
    o.provenance = provenance;
    check(&p, o, SF_PENDING, 0);
    assert(action_eq[0] == SF_FALSE && result_eq[0] == SF_TRUE);
    assert(action_eq[1] == SF_UNKNOWN && result_eq[1] == SF_UNKNOWN);
    o.provenance = NULL;
    o.plan = false;
    check(&p, o, SF_EXECUTED, 5);
    assert(!remove("gen"));
    check(&p, o, SF_EXECUTED, 5);
    write_file("src/a", 'b');
    check(&p, o, SF_EXECUTED, 7);
    assert(read_file("bytes") == 'b' && read_file("stamp") == 'b');
    check(&p, o, SF_REUSED, 0);
    assert(sf_verify(&p, o) == SF_EXECUTED);
    write_file("stamp", 'x');
    o.plan = true;
    o.provenance = provenance;
    check(&p, o, SF_PENDING, 0);
    assert(action_eq[2] == SF_TRUE && result_eq[2] == SF_FALSE);
    o.provenance = NULL;
    o.plan = false;
    check(&p, o, SF_EXECUTED, 4);
    write_file("state", 0);
    check(&p, o, SF_EXECUTED, 15);
    steps[0].in = paths+2;
    check(&p, o, SF_ERROR, 0);
    steps[0].in = paths;
    assert(sf_clean(&p));
    size_t pool[] = {0,1,1,1}, limit[] = {1};
    o.pool = pool;
    o.limits = limit;
    o.npools = 1;
    o.output = capture;
    o.cancelled = stop;
    check(&p, o, SF_ERROR, 0);
    o.cancelled = NULL;
    o.keep_going = true;
    peak = 0;
    consume[3] = "verbose";
    presence[3] = "fail";
    check(&p, o, SF_ERROR, 15);
    assert(peak == 1 && !running && captured == 100000);
    assert(!fopen("state", "rb"));
    presence[3] = "no-product";
    check(&p, o, SF_ERROR, 15);
    presence[3] = "presence";
    consume[3] = "copy";
    check(&p, o, SF_EXECUTED, 15);
    assert(sf_clean(&p));
    o = (SF_Options){.projection = projection, .environment = env,
                     .bytes = paths+1, .nbytes = 4, .cache = true};
    check(&p, o, SF_EXECUTED, 15);
    assert(!remove("bytes"));
    check(&p, o, SF_EXECUTED, 0);
    assert(read_file("bytes") == 'b');
    SF_Paths blobs = {0};
    assert(sf_sources("state.artifacts", ".blob", true, &blobs) && blobs.n);
    for (size_t i = 0; i < blobs.n; i++)
        write_file(blobs.v[i], 0);
    sf_paths_free(&blobs);
    assert(!remove("bytes"));
    check(&p, o, SF_EXECUTED, 2);
    assert(read_file("bytes") == 'b');
    assert(sf_clean(&p));
    o = (SF_Options){.targets = paths+2, .ntargets = 1};
    check(&p, o, SF_EXECUTED, 3);
    check(&p, o, SF_REUSED, 0);
    assert(!fopen("stamp", "rb") && !fopen("exists", "rb"));
    assert(sf_clean(&p));
    produce[3] = "fail";
    check(&p, (SF_Options){.keep_going = true}, SF_ERROR, 1);
    produce[3] = "copy";
    p.n = 1;
    steps[0].depfile = "deps.d";
    produce[3] = "dep";
    write_file("src/h file", 'a');
    o = (SF_Options){0};
    check(&p, o, SF_EXECUTED, 1);
    check(&p, o, SF_REUSED, 0);
    SF_Certificate *proof = NULL;
    assert(sf_certify(&p, o, &proof) == SF_REUSED && proof);
    assert(sf_certificate_save(proof, "proof.sf"));
    sf_certificate_free(proof);
    assert(!remove("state"));
    assert(sf_certificate_load("proof.sf", &proof) && proof);
    started = 0;
    assert(sf_check_certificate(&p, o, proof) == SF_REUSED);
    proof->scope[0] ^= 1;
    assert(sf_check_certificate(&p, o, proof) == SF_ERROR);
    proof->scope[0] ^= 1;
    write_file("src/h file", 'b');
    assert(sf_check_certificate(&p, o, proof) == SF_PENDING);
    assert(!started && !fopen("state", "rb"));
    sf_certificate_free(proof);
    FILE *corrupt = fopen("proof.sf", "ab");
    assert(corrupt && fputc(0, corrupt) != EOF && !fclose(corrupt));
    assert(!sf_certificate_load("proof.sf", &proof) && !proof);
    check(&p, o, SF_EXECUTED, 1);
    assert(sf_clean(&p));
    steps[0].depfile = NULL;
    produce[3] = "copy";
    assert(sf_stages(expand, steps, 2, true) == SF_PENDING);
    assert(sf_stages(expand, steps, 2, false) == SF_EXECUTED);
    assert(sf_stages(expand, steps, 2, false) == SF_REUSED);
    assert(sf_stages(expand, steps, 1, false) == SF_ERROR);
    assert(sf_mkdirs("stage-src"));
    const char *overlap[] = {"src/stage-output"};
    steps[1].out = overlap;
    consume[2] = "src/stage-output";
    assert(sf_stages(expand_overlap, steps, 2, false) == SF_ERROR);
    assert(!fopen("src/stage-output", "rb"));
    consume[2] = "bytes";
    steps[1].out = paths+1;
    assert(sf_stages(expand, steps, 2, false) == SF_ERROR);
    p.state = "first-state";
    o = (SF_Options){.cache = true, .cache_dir = "shared", .bytes = paths+1, .nbytes = 1};
    check(&p, o, SF_EXECUTED, 1);
    assert(sf_clean(&p));
    p.state = "second-state";
    check(&p, o, SF_EXECUTED, 0);
    assert(read_file("gen") == 'b');
    SF_CacheStats stats;
    write_file("shared/0000000000000000000000000000000000000000000000000000000000000000.blob", 1);
    write_file("shared/unrelated.blob", 2);
    assert(sf_cache_prune("shared", UINT64_MAX, &stats));
    assert(stats.removed_blobs == 1 && stats.retained_entries == 1 && stats.retained_bytes);
    uint64_t budget = stats.retained_bytes;
    assert(sf_cache_prune("shared", budget, &stats) && stats.retained_entries == 1);
    assert(sf_cache_prune("shared", budget-1, &stats));
    assert(stats.removed_entries == 1 && stats.removed_blobs == 1 && !stats.retained_bytes);
    assert(read_file("shared/unrelated.blob") == 2);
    assert(sf_clean(&p));
    check(&p, o, SF_EXECUTED, 1);
    o.cache_dir = "src";
    check(&p, o, SF_ERROR, 0);
    o = (SF_Options){0};
    const char *tree_paths[] = {"src/a", "bundle", "summary", "bundle/illegal"};
    char *bundle[] = {argv[0], "src/a", "bundle", "tree", NULL};
    char *read_bundle[] = {argv[0], "bundle", "summary", "read-tree", NULL};
    SF_Step tree_steps[] = {
        {bundle, tree_paths, 1, tree_paths+1, 1, NULL},
        {read_bundle, tree_paths+1, 1, tree_paths+2, 1, NULL}
    };
    SF_Profile tree_profile = {"src", "tree-state", tree_steps, 2, 2};
    SF_Options tree_options = {.trees = tree_paths+1, .ntrees = 1, .sync_checkpoint = true};
    check(&tree_profile, tree_options, SF_EXECUTED, 3);
    check(&tree_profile, tree_options, SF_REUSED, 0);
    write_file("bundle/sub/data", 'x');
    check(&tree_profile, tree_options, SF_EXECUTED, 1);
    assert(read_file("bundle/sub/data") == 'b');
    write_file("bundle/extra", 0);
    check(&tree_profile, tree_options, SF_EXECUTED, 1);
    assert(!fopen("bundle/extra", "rb"));
    assert(sf_remove_tree("bundle/empty"));
    check(&tree_profile, tree_options, SF_EXECUTED, 1);
    write_file("src/a", 'c');
    check(&tree_profile, tree_options, SF_EXECUTED, 3);
    assert(read_file("summary") == 'c');
    assert(sf_verify(&tree_profile, tree_options) == SF_EXECUTED);
    tree_steps[1].out = tree_paths+3;
    check(&tree_profile, tree_options, SF_ERROR, 0);
    tree_steps[1].out = tree_paths+2;
    assert(!sf_clean(&tree_profile));
    assert(sf_clean_trees(&tree_profile, tree_paths+1, 1));
    p.state = "unstable-lookup-state";
    const char *lookup[] = {"lookup", NULL};
    const char *const *search[] = {lookup};
    assert(sf_mkdirs("lookup"));
    produce[3] = "unstable-lookup";
    check(&p, (SF_Options){.search_dirs = search}, SF_ERROR, 1);
    assert(!fopen(p.state, "rb"));
    p.state = "unstable-state";
    produce[3] = "unstable";
    check(&p, o, SF_ERROR, 1);
    assert(!fopen(p.state, "rb"));
    assert(!remove("src/a"));
    o.plan = true;
    check(&p, o, SF_ERROR, 0);
    native_project();
    msvc_dependency_json(argv[0]);
    shared_lock_protocol(argv[0]);
    mapped_ssh_protocol(argv[0]);
#ifdef _WIN32
    unicode_windows();
    coff_project(SF_DRIVER_CLANG_CL);
    coff_project(SF_DRIVER_MSVC);
#else
    shared_ssh_smoke();
#endif
    puts("v2 OK");
    return 0;
}
