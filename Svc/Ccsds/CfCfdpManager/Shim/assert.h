/* Shim for <assert.h>, seen only by the CF engine sources: with CF_DEBUG_BUILD the
 * engine's CF_Assert expands to assert, which this header maps to the F Prime assert. */
#ifndef SVC_CCSDS_CFCFDPMANAGER_SHIM_ASSERT_H
#define SVC_CCSDS_CFCFDPMANAGER_SHIM_ASSERT_H

#include <Fw/Types/CAssert.h>

#undef assert
#define assert(x) FW_CASSERT(x)

#endif
