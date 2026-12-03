/* Ordinary Type 166 scalar address and carry costs.
   Host-only helpers: no run-time guest code or timing tables.
   Single noninterleaved core bank, fast ACs, ordinary local pointers.  */
#ifndef GCC_PDP6_COST_MODEL_V7_H
#define GCC_PDP6_COST_MODEL_V7_H

/* A known nonnegative 18-bit Y or immediate operand has no carry
   generator below its least significant set bit.  The other 36-bit
   input can propagate a carry from that bit through bit 35.  */
static int
pdp6_known_half_carry_max_v7 (unsigned long y)
{
  int n = 36;
  y &= 0777777UL;
  if (!y)
    return 0;
  while (!(y & 1))
    {
      --n;
      y >>= 1;
    }
  return 20 * n - 15;
}

/* Request delay from FT0 for ordinary core memory operations.
   MOVE reads E directly; binary operations read AC first;
   MOVEM reads AC and executes before requesting the write.  */
enum pdp6_core_request_v7
{
  PDP6_READ_WORD_V7 = 0,
  PDP6_READ_BINARY_V7 = 480,
  PDP6_WRITE_WORD_V7 = 781,
  /* MOVNM/MOVMM complete their negate carry wave before writing.
     100 + 50 + 36*20 is the longest ordinary negation path.  */
  PDP6_WRITE_NEG_V22 = 781 + 870,
  PDP6_WRITE_ABS_V22 = 781 + 850
};

enum pdp6_indirect_v7
{
  PDP6_NO_INDIRECT_V7,
  PDP6_AC_INDIRECT_V7,
  PDP6_CORE_INDIRECT_V7
};

static int
pdp6_core_accept_v7 (int request, int ready)
{
  return request + 50 > ready ? request + 50 : ready;
}

/* Extra latency relative to the direct core operand of the same
   instruction.  Retain bank occupancy rather than adding an EA
   allowance even when address calculation overlaps the fetch cycle.
   An indirect word contains a plain local address, not another
   indexed or indirect instruction word.  Unknown X is priced at
   the maximum carry length for the known Y (or full bound).  */
static int
pdp6_core_extra_v7 (int index, enum pdp6_indirect_v7 indirect,
                    enum pdp6_core_request_v7 request)
{
  int t = 3150 + index;
  int ready = 4950;
  if (indirect == PDP6_AC_INDIRECT_V7)
    t += 380 + 200;
  else if (indirect == PDP6_CORE_INDIRECT_V7)
    {
      int accept = pdp6_core_accept_v7 (t, ready);
      ready = accept + 4700;
      t = accept + 2700 + 200;
    }
  return pdp6_core_accept_v7 (t + request, ready)
    - pdp6_core_accept_v7 (3150 + request, 4950);
}

#endif
