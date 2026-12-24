#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { size_t accepted, duplicates, skipped, memory_bytes; int full; } ProsperoAudit;
void prosperoAuditM3u(const char *text, size_t size, ProsperoAudit *result);
#ifdef __cplusplus
}
#endif
