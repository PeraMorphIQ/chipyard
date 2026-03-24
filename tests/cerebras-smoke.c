#include <stdint.h>
#include "rocc.h"

static inline uint64_t cerebras_accum(uint64_t rs1, uint64_t rs2) {
  uint64_t out;
  // CerebraSBlackBox currently accumulates rs1 + rs2 into internal state.
  ROCC_INSTRUCTION_DSS(0, out, rs1, rs2, 0);
  return out;
}

int main(void) {
  uint64_t v;

  v = cerebras_accum(5, 7);
  if (v != 12) return 1;
  else printf("cerebras_accum(5, 7) = %lu\n", v);

  v = cerebras_accum(1, 2);
  if (v != 15) return 2;
  else printf("cerebras_accum(1, 2) = %lu\n", v);

  v = cerebras_accum(0, 0);
  if (v != 15) return 3;
  else printf("cerebras_accum(0, 0) = %lu\n", v);

  return 0;
}
