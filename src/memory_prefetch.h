#ifndef MEMORY_PREFETCH_H
#define MEMORY_PREFETCH_H

#include <stddef.h>

struct client;

void prefetchCommandsBatchInit(void);
void processClientsCommandsBatch(void);
int addCommandToBatchAndProcessIfFull(struct client *c);
void removeClientFromPendingCommandsBatch(struct client *c);
size_t getCommandsBatchRoom(void);
int onMaxBatchSizeChange(const char **err);

#endif /* MEMORY_PREFETCH_H */
