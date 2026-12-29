#include "valkeymodule.h"

#include <signal.h>
#include <strings.h>
#include <sys/mman.h>

#define UNUSED(V) ((void) V)

void assertCrash(ValkeyModuleInfoCtx *ctx, int for_crash_report) {
    UNUSED(ctx);
    UNUSED(for_crash_report);
    ValkeyModule_Assert(0);
}

void segfaultCrash(ValkeyModuleInfoCtx *ctx, int for_crash_report) {
    UNUSED(ctx);
    UNUSED(for_crash_report);
    /* Compiler gives warnings about writing to a random address
     * e.g "*((char*)-1) = 'x';". As a workaround, we map a read-only area
     * and try to write there to trigger segmentation fault. */
    char *p = mmap(NULL, 4096, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    *p = 'x';
}

int keyspaceSegfaultCrash(ValkeyModuleCtx *ctx, int type, const char *event, ValkeyModuleString *key) {
    UNUSED(ctx);
    UNUSED(type);
    UNUSED(event);
    UNUSED(key);
    segfaultCrash(NULL, 0);
    return VALKEYMODULE_OK;
}

/* A handler installed on top of the server's, the way a runtime that traps
 * faults in its own code does: it handles signals sent with kill() and passes
 * everything else to the handler it replaced. */
static struct sigaction prev_sigsegv;
static volatile sig_atomic_t sigsegv_handled = 0;

static void moduleSigsegvHandler(int sig, siginfo_t *info, void *secret) {
    if (info->si_code == SI_USER) {
        sigsegv_handled++;
        return;
    }
    if (prev_sigsegv.sa_flags & SA_SIGINFO)
        prev_sigsegv.sa_sigaction(sig, info, secret);
    else
        signal(sig, SIG_DFL), raise(sig);
}

void sigsegvHandledInfo(ValkeyModuleInfoCtx *ctx, int for_crash_report) {
    UNUSED(for_crash_report);
    ValkeyModule_InfoAddSection(ctx, "");
    ValkeyModule_InfoAddFieldLongLong(ctx, "sigsegv_handled", sigsegv_handled);
}

int ValkeyModule_OnLoad(ValkeyModuleCtx *ctx, ValkeyModuleString **argv, int argc) {
    VALKEYMODULE_NOT_USED(argv);
    VALKEYMODULE_NOT_USED(argc);
    if (ValkeyModule_Init(ctx,"infocrash",1,VALKEYMODULE_APIVER_1)
            == VALKEYMODULE_ERR) return VALKEYMODULE_ERR;
    ValkeyModule_Assert(argc == 1);
    if (!strcasecmp(ValkeyModule_StringPtrLen(argv[0], NULL), "segfault")) {
        if (ValkeyModule_RegisterInfoFunc(ctx, segfaultCrash) == VALKEYMODULE_ERR) return VALKEYMODULE_ERR;
    } else if(!strcasecmp(ValkeyModule_StringPtrLen(argv[0], NULL), "assert")) {
        if (ValkeyModule_RegisterInfoFunc(ctx, assertCrash) == VALKEYMODULE_ERR) return VALKEYMODULE_ERR;
    } else if (!strcasecmp(ValkeyModule_StringPtrLen(argv[0], NULL), "keyspace_segfault")) {
        if (ValkeyModule_SubscribeToKeyspaceEvents(ctx, VALKEYMODULE_NOTIFY_STRING, keyspaceSegfaultCrash) == VALKEYMODULE_ERR)
            return VALKEYMODULE_ERR;
    } else if (!strcasecmp(ValkeyModule_StringPtrLen(argv[0], NULL), "sigsegv_handler")) {
        struct sigaction act;
        sigemptyset(&act.sa_mask);
        act.sa_flags = SA_SIGINFO;
        act.sa_sigaction = moduleSigsegvHandler;
        if (sigaction(SIGSEGV, &act, &prev_sigsegv) == -1) return VALKEYMODULE_ERR;
        if (ValkeyModule_RegisterInfoFunc(ctx, sigsegvHandledInfo) == VALKEYMODULE_ERR) return VALKEYMODULE_ERR;
    } else {
        return VALKEYMODULE_ERR;
    }

    return VALKEYMODULE_OK;
}
