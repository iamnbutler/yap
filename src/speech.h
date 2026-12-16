#pragma once
#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
void yap_result(uint64_t token, int32_t slot, const char *stable, const char *tail, int32_t status);
void yap_installed(bool ok);
#ifdef __cplusplus
}
#endif
