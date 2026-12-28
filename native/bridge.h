#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char *data;
    int64_t size;
} SaText;

typedef struct {
    SaText type, id, data, arg, extra, option;
    int64_t epoch, serial, code;
} SaPacket;

void *sa_create(const SaText *args, int64_t count);
int32_t sa_run(void *handle);
int32_t sa_training(void *handle);
void sa_stop(void *handle);
void sa_destroy(void *handle);
void sa_post(void *handle, const SaPacket *packet);
// The return value is -1 at shutdown, 0 on timeout, or 1 for a command.
int32_t sa_take(void *handle, SaPacket *packet, int32_t timeout_ms);
int32_t sa_closing(void *handle);

#ifdef __cplusplus
}
#endif
