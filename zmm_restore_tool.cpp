// At zmm_marker: save the CONTEXT, clobber zmm0-31 in the tool (as any
// AVX-512 code in a tool would), then PIN_ExecuteAt the saved CONTEXT.
// Expected: the app sees its original zmm0-31.
#include "pin.H"
#include <cstdio>

static bool done = false;

static VOID AtMarker(CONTEXT* ctxt) {
  if (done) return;  // PIN_ExecuteAt re-executes this instruction
  done = true;
  CONTEXT saved;
  PIN_SaveContext(ctxt, &saved);
  UINT8 v[64];
  PIN_GetContextRegval(&saved, REG_ZMM31, v);
  fprintf(stderr, "tool: CONTEXT zmm31 byte32=0x%02x (app value)\n", v[32]);
  asm volatile(".irp r,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31\n"
               "vpternlogd $0xff, %%zmm\\r, %%zmm\\r, %%zmm\\r\n.endr" ::: "memory");
  PIN_ExecuteAt(&saved);
}

static VOID Image(IMG img, VOID*) {
  RTN rtn = RTN_FindByName(img, "zmm_marker");
  if (!RTN_Valid(rtn)) return;
  fprintf(stderr, "tool: instrumenting zmm_marker\n");
  RTN_Open(rtn);
  RTN_InsertCall(rtn, IPOINT_BEFORE, (AFUNPTR)AtMarker, IARG_CONTEXT, IARG_END);
  RTN_Close(rtn);
}

int main(int argc, char* argv[]) {
  PIN_InitSymbols();
  if (PIN_Init(argc, argv)) return 1;
  fprintf(stderr, "tool: PIN_SupportsProcessorState(ZMM)=%d\n",
          PIN_SupportsProcessorState(PROCESSOR_STATE_ZMM));
  IMG_AddInstrumentFunction(Image, 0);
  PIN_StartProgram();
  return 0;
}
