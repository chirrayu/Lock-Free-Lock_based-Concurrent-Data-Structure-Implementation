#include "tagged.h"

lf_status_t lf_tagged_pack(void *ptr, uint16_t tag, lf_tagged_ptr_t *out) {
    uintptr_t address = (uintptr_t)ptr;

    if (out == NULL) {
        return LF_INVALID;
    }
    /* Reject addresses that do not fit the 48-bit assumption. */
    if ((address & ~LF_TAGGED_POINTER_MASK) != 0U) {
        return LF_UNSUPPORTED;
    }
    *out = address | ((uintptr_t)tag << LF_TAGGED_TAG_SHIFT);
    return LF_OK;
}

void *lf_tagged_pointer(lf_tagged_ptr_t packed) {
    return (void *)(packed & LF_TAGGED_POINTER_MASK);
}

uint16_t lf_tagged_tag(lf_tagged_ptr_t packed) {
    return (uint16_t)(packed >> LF_TAGGED_TAG_SHIFT);
}
