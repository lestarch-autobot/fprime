// ======================================================================
// \title  EngineAccess.c
// \brief  Test access to state of the CF engine that no component interface sets
// ======================================================================
#include "cf_app.h"

void CfCfdpTest_SetSequenceNumber(uint32 value);

/* The engine increments the number before it uses it */
void CfCfdpTest_SetSequenceNumber(uint32 value) {
    CF_GetEngine()->seq_num = value;
}
