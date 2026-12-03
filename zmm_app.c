// Loads a known pattern into zmm0-31, calls zmm_marker (where the tool
// calls PIN_ExecuteAt), stores zmm0-31 and checks they are unchanged.
#include <stdint.h>
#include <stdio.h>

void run_test(const uint8_t* in, uint8_t* out);
__asm__(".text\n.globl zmm_marker\n.type zmm_marker,@function\nzmm_marker:\nnop\nret\n"
        ".size zmm_marker,.-zmm_marker\n"
        ".globl run_test\n.type run_test,@function\nrun_test:\n"
        ".irp r,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31\n"
        "vmovdqu64 \\r*64(%rdi), %zmm\\r\n.endr\n"
        "call zmm_marker\n"
        ".irp r,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31\n"
        "vmovdqu64 %zmm\\r, \\r*64(%rsi)\n.endr\n"
        "vzeroupper\nret\n");

static uint8_t in[32][64] __attribute__((aligned(64)));
static uint8_t out[32][64] __attribute__((aligned(64)));

int main(void) {
  if (!__builtin_cpu_supports("avx512f")) {
    printf("SKIP: no AVX-512F\n");
    return 0;
  }
  for (int r = 0; r < 32; r++)
    for (int i = 0; i < 64; i++) in[r][i] = (uint8_t)(r * 64 + i) | 1;
  run_test(&in[0][0], &out[0][0]);
  int bad = 0;
  for (int r = 0; r < 32; r++) {
    int lo = 0, hi = 0;
    for (int i = 0; i < 64; i++)
      if (in[r][i] != out[r][i]) *(i < 32 ? &lo : &hi) += 1;
    if (lo || hi) {
      bad++;
      printf("zmm%-2d corrupted: bytes 0-31 %s, bytes 32-63 %s (got 0x%02x.. at byte 32)\n", r,
             lo ? "BAD" : "ok", hi ? "BAD" : "ok", out[r][32]);
    }
  }
  printf(bad ? "FAIL: %d of 32 zmm registers not restored\n" : "PASS: zmm0-31 preserved\n", bad);
  return bad != 0;
}
