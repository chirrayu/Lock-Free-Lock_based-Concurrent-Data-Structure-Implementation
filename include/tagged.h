#ifndef LF_TAGGED_H
#define LF_TAGGED_H

#include "common.h"

#include <stdint.h>

#if UINTPTR_MAX <= UINT32_MAX
#error "packed tagged pointers require a 64-bit uintptr_t"
#endif

typedef uintptr_t lf_tagged_ptr_t;

/* 48 address bits + 16 tag bits, avoiding 128-bit CAS on this host. */
#define LF_TAGGED_POINTER_MASK ((uintptr_t)0x0000FFFFFFFFFFFFULL)
#define LF_TAGGED_TAG_SHIFT 48U

lf_status_t lf_tagged_pack(void *ptr, uint16_t tag, lf_tagged_ptr_t *out);
void *lf_tagged_pointer(lf_tagged_ptr_t packed);
uint16_t lf_tagged_tag(lf_tagged_ptr_t packed);

#endif
