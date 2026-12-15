/* Shim for the OSAL header of the same name: the fixed-width types the CF engine uses. */
#ifndef SVC_CCSDS_CFCFDPMANAGER_SHIM_COMMON_TYPES_H
#define SVC_CCSDS_CFCFDPMANAGER_SHIM_COMMON_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h> /* off_t, which cf_utils.h uses */

typedef int8_t int8;
typedef int16_t int16;
typedef int32_t int32;
typedef int64_t int64;
typedef uint8_t uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef uint64_t uint64;

/* Index into the shim's file or directory table plus one; zero is undefined */
typedef uint32 osal_id_t;

#define CompileTimeAssert(cond, msg) typedef char msg[(cond) ? 1 : -1]

#endif
