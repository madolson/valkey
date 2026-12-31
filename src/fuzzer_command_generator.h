#ifndef FUZZER_COMMAND_GENERATOR_H
#define FUZZER_COMMAND_GENERATOR_H

#include <stdint.h>
#include <valkey/valkey.h>
#include "commands.h"
#include "sds.h"

typedef struct FuzzerCommand {
    sds *argv;
    int argc;
    int size;
} FuzzerCommand;

typedef enum {
    CMD_GROUP_UNKNOWN = 0,
    CMD_GROUP_STRING = 1,
    CMD_GROUP_LIST = 2,
    CMD_GROUP_SET = 3,
    CMD_GROUP_HASH = 4,
    CMD_GROUP_SORTED_SET = 5,
    CMD_GROUP_STREAM = 6,
    CMD_GROUP_HYPERLOGLOG = 7,
    CMD_GROUP_GEO = 8,
    CMD_GROUP_BITMAP = 9,
    CMD_GROUP_PUBSUB = 10,
    CMD_GROUP_GENERIC = 11,
    CMD_GROUP_PATH_HASH = 12
} CommandGroupType;

struct CommandInfo;

/* Specifications for a command argument. */
typedef struct CommandArgument {
    sds name;
    serverCommandArgType type;
    sds token;
    int flags;
    int subargCount;
    struct CommandArgument *subargs;
    struct CommandInfo *parent; /* Reference to parent command */
} CommandArgument;

struct CommandInfo {
    sds name;
    int argCount;
    CommandArgument *args; /* An array of the command arguments. */
    struct CommandInfo *subcommands;
    uint64_t flags;         /* Bitmask of command flags from server.h */
    CommandGroupType group; /* Command group/type (e.g., "list", "set", "string", etc.) */
};

typedef struct {
    int argc;
    sds *argv;
    sds fullname;
    int arity;           /* Command arity: positive if command has fixed number of arguments, negative if variable */
    int has_subcommands; /* Flag indicating if the command has subcommands */
    struct CommandInfo info;
} CommandEntry;

/* Fuzzing mode types */
typedef enum {
    FUZZ_MODE_MALFORMED_COMMANDS = (1 << 0),
    FUZZ_MODE_CONFIG_COMMANDS = (1 << 1),
    FUZZ_MODE_EXHAUSTIVE = (1 << 2)
} FuzzMode;

int initFuzzer(valkeyContext *ctx, long long num_keys, int cluster_mode, int fuzz_flags);
void cleanupFuzzer(void);
void initThreadClientCtx(int fuzz_flags);
void resetClientFuzzCtx(void);
void freeClientCtx(void);
FuzzerCommand *generateCmd(void);
CommandEntry *getFuzzerCommands(size_t *count);
FuzzerCommand *allocCommand(void);
void appendArg(FuzzerCommand *cmd, sds arg);
int mapFlagType(const sds flagStr);
void freeCommand(FuzzerCommand *args);
char *printCommand(FuzzerCommand *cmd);

#endif /* FUZZER_COMMAND_GENERATOR_H */
