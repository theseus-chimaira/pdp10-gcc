## DSH-derived compiler size and register-pressure opportunities (2027-01-02)

Deferred research only. Do not start a compiler change, rebuild, or
installation as part of the current DSH optimization campaign. These
are general GCC/PDP-10 opportunities, not a request for DSH-specific
assembly rewriting or reduced shell functionality.

- [ ] Investigate apparently dead reload-created DI stack homes in
  `regsix_captures()` (DAIMOS `userland/libregsix/regsix-capture.c`).
  The PDP-6 native71 `-Os` output reserves a 25-word frame. At stack
  offsets -3 and -2, the postreload/mach dumps contain a DI home named
  `pc`; the final assembly contains six stores to those words and no
  direct loads. Two initial stores zero the pair; four more stores
  accompany the full-width unsigned `pc * groups` address calculation.
  Establish whether the home is provably dead and nonescaping, trace
  its creation through reload and the target MUL lowering, and investigate
  whether existing dead-store elimination can remove the stores and
  release the home. Preserve real reload uses, live pair halves, stack
  aliasing, volatile accesses and native/raw ABI semantics. Six emitted
  instructions and two frame words are the gross local opportunity,
  not a measured linked saving. No correctness defect established.
  Source-level follow-up: a shared capture_slot leaf removes the named
  two-word DI home from regsix_captures (fresh postreload dump); its
  fixed frame falls 25 to 22 in GCC PDP-6 and KA10. The leaf still
  emits MUL plus canonicalize_mulsi_low even when signed operands
  have proven small bounds; it has no stack frame. The source change
  also changes bounded loop arithmetic and preserves unsigned
  halfword indexing, so the 45/58-word standard GCC linked reductions
  are not attributable solely to spill elimination. The general
  reload/dead-store and multiply-lowering research remains open.
  Evidence: DevSpace2 `$TMPDIR/dsh-regsix-pressure.fBdYVl26`,
  baseline and final-rtl postreload/mach dumps; no compiler changes.

- [ ] Investigate range-aware arithmetic lowering and cost selection.
  REGSiX uses 15-bit program counters (maximum 077777 octal), at most
  nine capture groups, and validated bounded lengths. The product of
  an admitted PC and group count fits a signed 36-bit word. Nevertheless
  the emitted unsigned multiply uses MUL plus high/low correction and
  extra moves, and several bounded unsigned comparisons bias the sign
  bit with TLC. Explore whether available range information permits
  single-word multiply and direct comparison, without changing C's
  unsigned semantics for unrestricted inputs. Inspect quotient/remainder
  pairs for bitmap indexing by 36 as well: share an already computed
  quotient or remainder where legal and profitable. Distinguish target
  lowering defects from missing range analysis and ordinary source
  choices; never assume that every unsigned operation is narrow.

- [ ] Extend bounded unsigned comparison analysis to the natural DSH
  argument expansion loop. In DAIMOS `dsh_expand_node_argv`, PF62_ARGC
  extracts a five-bit field, the admission check bounds it by 24,
  and the loop index runs from zero to that count. GCC PDP-6 native71
  -Os nevertheless emits sign-bit TLC operations for the admission
  comparison and each loop comparison. Baseline assembly uses TLC
  followed by a biased CAMLE literal and another TLC before CAMGE.
  An independently measured source-only signed-index experiment
  replaces those comparisons with CAILE ...,030 and CAMGE, removes
  both TLC instructions and saves three linked initial VM words
  in each PDP-6 DSH profile; the 67-word frame stays unchanged.
  Investigate recovering these proven ranges for unsigned sources,
  including dominated loops, bitfield extraction and immediate compare
  selection. Do not remove bias for unrestricted unsigned operands.
  Evidence: DevSpace2 `$TMPDIR/dsh-stack-audit.IQwZGc3a`,
  join-right-minimal.s and minimal-pdp6/userland/dsh/dsh/dsh_exec.s,
  matched standard counterparts. This is a source/codegen observation,
  not a compiler correctness bug or a tested compiler change. The
  67-word frame is 48 quote-mask words, 12 scratch record words and
  seven saved registers, not 67 spilled registers.

  Related RUN footer case: admitted record appenders bound used by
  192 words and the three-bit descriptor mask bounds maps by three.
  The original unsigned used+maps admission emits TLC and a biased
  CAMLE literal; the bounded signed total uses CAILE ...,0300.
  Investigate whether interprocedural range information from checked
  appenders and a bounded mask could prove the same comparison.
  The independent comparison against arbitrary unsigned limit still
  needs unsigned semantics. The source change also uses a write
  cursor and reuses the total for the header, so its six-word GCC
  PDP-6 linked gain cannot be attributed to the comparison alone.
  Evidence: DevSpace2 `$TMPDIR/dsh-alias-scan.CN8WHbnA` and
  `$TMPDIR/dsh-launch-audit.Vg76T1Sl`, matched dsh_exec.s.
  No compiler code change or correctness defect is claimed.

- [ ] Investigate loop rotation and countdown recognition for proven
  nonempty native-word copies. DSH's worker unpacker admits only
  whole-word chunks of 1..17 words with a total of 1..192 words.
  The original `while (n--) *dst++ = *src++;` emits a pre-loop
  decrement/check and SUBI/CAME/JRST in the copy loop. After admission,
  `do { *dst++ = *src++; } while (--n);` emits SOJN directly; neither
  terminal value of n is read. The outer loop is also nonempty.
  Verify whether range analysis plus dead terminal-value analysis can
  recover this shape from the natural while loop without changing
  zero-count, alias, volatile, or observable counter semantics.
  Also assess a bounded forward BLT only where lower-address overlap,
  address range, interrupt/restart, and crossover cost are proven;
  a generic memcpy conversion is not automatically equivalent.
  Evidence: DevSpace2 `$TMPDIR/dsh-worker-audit.aQmaYRVh`,
  signed-minimal.s and chunk-minimal.s. The combined transport-bound
  and loop change reduced initial VM by 8 words on each GCC PDP-6
  profile; savings are not attributed to the loop alone. No compiler
  implementation or correctness claim.

- [ ] Review register allocation and rematerialization on the natural
  REGSiX workload, especially `regsix_captures`, `closure`, `at`,
  `compile`, `repeat` and `glob_class`. The DSH audit found 28 named
  stack locations with both stores and reads on PDP-6 standard and 33
  on KA10 standard, including 12 in the capture executor and nine in
  the bitmap executor on each CPU. Minimal has three and five locally
  identified locations respectively. These are conservative observed
  store/reload locations, not a complete pseudo-spill census: unassigned
  pseudos, incoming stack arguments and addressable locals must not be
  mistaken for allocator spills. Investigate lifetime splitting, safe
  rematerialization and pair-pressure handling before changing allocation
  policy; do not trade a smaller frame for larger/slower linked code
  without measuring the result.

Evidence: DAIMOS source `e8ef46586f9effafafcbc37ea4eb131b8135990f`;
DevSpace2 audit `$TMPDIR/dsh-audit.GetEQq`, particularly
`rtl/regsix-capture/out.s`, its `.22.greg`, `.23.postreload` and
`.31.mach` dumps, and the `rtl-standard-ka10`, `rtl-minimal-pdp6`
and `rtl-minimal-ka10` directories. The installed cc1 observed in
this environment is GCC 3.2 (experimental), SHA256
`35ee3788f64111346b9bcef48148faf8aec039ea10583fb66dfb6869576a9e61`;
the GCC checkout is `3de60289a8d73eb50e7b578b3c8675b15270fe33`.
Keep the evidence and installed tool identity separate from any future
candidate build. Baseline GCC `-Os` linked initial VM is 11711/11798
words (minimal PDP-6/KA10) and 18287/18413 (standard). Diagnostic
PDP-6 builds with function sections save 0/24 initial words
(minimal/standard); no-inline saves 8/0. These variants only passed
DXR validation, not runtime qualification, and are not default changes.

For eventual work, first check whether existing Policy and registered
testkit coverage suffice before adding any verification mechanism.
Use the existing PDP-6/KA10 compiler, arithmetic, ABI, spill and
optimization-policy regressions and REGSiX semantic tests. Compare
matched optimization modes, generated instructions, linked resident
words, stack and target execution cost; preserve full-width boundary
cases and the supported userspace behavior. No compiler modification
or implementation authorization is implied by this backlog entry.

## Consolidated GCC development compiler (2026-12-15)

- [x] PDP-6 native71 O2 inline constant strcpy: GCSE store motion
  misclassified overlapping word and symbolic byte addresses. Decode
  the local P/S selector and compare physical bit intervals, including
  address wrap; do not infer disjointness from unknown selectors.
  Existing failing regression now passes without disabling builtins
  or store motion. 36 string/halfword, 8 storage-unit alias,
  150 expanded alias/volatile/string and 12 compiled memory cells
  pass. All 100 regular GCC userspace DXRs are byte-identical to
  the preceding comparison build. Private prefix evidence:
  HOME/tmp/gcc-store-order.q6gVG0vz. Historical hash-bound performance
  replay and the coordinated four-host installation remain separate.

- [x] Six original O2 stack targets met: Indirect Root 15 to 12
  words (four profiles), generic Fixed Parameter 43 to 41 words
  (two profiles). Strict O2 timing and RAM gates pass in both modes.
- [x] Integrate the qualified compiler overlays with existing canonical
  source names; clean out-of-tree build succeeds. H1024 both modes
  reproduce all 2048 objects and costs. G462: 424 exact hashes, 38
  RTL-comment-only renames with identical canonical DAS objects.
- [x] Observer32, directed72, selected cross-CPU SIMH388 (280 GCC,
  108 KCC), staged library ABI32 links/64 guests, math and stdio archive
  checks pass. Publish the exact integrated source and install only
  the qualified rebuilt cc1. Installed reload8 passes. All 9028 other
  regular non-symlink prefix files unchanged.
- [ ] Independent KCC performance comparison, broader physical access
  observation and full production/system qualification remain open.
  Relative Os size deficits26 (80/79 words), DI Roots equal-RAM speed
  gap and lower-stack speed conflict remain diagnostic. Retain the
  strict O2 timing gate and the fixed-anchor Os-only RAM exception.
  Runtime archive migration remains separate; do not promote staged
  archives. Current evidence: pdp10-testkit/manifests/GCC-CONSOLIDATION.json.

## Consolidated Phase H compiler (2026-12-13)

- [x] Reconstruct the accepted V2274 sources on the V2214 installed
  baseline, including the complete V2271 patch and the final target
  and GCSE source overlays. Clean normal out-of-tree build succeeds.
- [x] Both H1024 modes reproduce V2274 object hashes, linked resident
  words, logical ticks and measured peak stack exactly; G462 assembly
  exact to V2273. New canonical DAS assembles 1024 exact nofold objects.
  Frame-address reload 8/8; V373 eight corrected and eight expected
  negative controls pass with the staged compiler and assembler.
- [x] Compared to installed V2214, nofold: 140 changed objects,
  -2176 resident words/-902772392 ticks/-68 summed peak stack,
  zero absolute per-profile losses. O2 rank52/256, positive timing
  gap12177676 nofold/12534291 legacy; O1 zero deficits. Os relative
  size deficits40/38 respectively, diagnostic only by V2264 policy.
- [ ] Continue O2 optimization before a separate Os campaign. Fresh
  independent KCC comparison, broader scalar physical observation and
  final cross-CPU/system qualification remain open. No universal claim.
  Retain existing qualified runtime archives; new clean-build archives
  are not promoted. Evidence HOME/tmp/repository-consolidation.qsKWposZ;
  pdp10-testkit/manifests/GCC-CONSOLIDATION.json records source and results.

## V2213 - consolidated V2212 source baseline (2026-12-12)

- [x] Reconstruct the complete tracked source from V2212 root and all
  18 hash-bound overlays; clean normal build with canonical KCC runtime
  source succeeds. No new optimization or verification policy.
- [x] Rebuilt cc1 H1024 nofold and H1024 legacy: all 2048 object,
  image-size, timing and stack measurements equal V2212. G462 assembly
  exact relative to V2212; V373 eight corrected and eight negative
  controls PASS. Optimizer-free DAS assembles 1024 exact nofold objects.
- [ ] O2 rank80/256 remains; generic O2 shared store, fresh KCC
  comparison, scalar physical observations and final cross-CPU
  release remain open. No universal correctness claim.
- [ ] New full-build runtime archives require separate qualification;
  use the qualified existing runtime archive set for this cc1 baseline.

## V2212 - scalar parameter stores with native speed admission

- [x] V2203 shared-load alternatives leave two nofold Os deficits.
  V2204 ordinary/volatile byte admission each four absolute size
  losses; combined admission passes absolute gates but two Os
  deficits and larger timing gap. V2206 frame reordering four/eight
  absolute losses. Reject these alternatives.
- [x] V2207 nonvolatile scalar parameter stores at Os and native
  O2 speed model, retaining V2190 loads. O2/Os512 PASS, six
  changed,-86/-13377860/0 vs V2202. Os-only alternative saves60
  words but increases relative timing gap. Retain native plus Os.
- [x] V2208/V2209 H1024 each PASS, six changed (4 Os,2 native O2),
  both modes -86/-13377860/0. G462 exact assemblies; V373 PASS;
  V202/V203 exact object rebind. Both size rankings closed.
- [ ] Generic O2 shared store remains unqualified (V2196 legacy
  two one-word deficits). O1 and Os rank0/256 (Os48 ties each);
  O2 rank80/256 (20 ties), positive gap87275178 nofold,88999768
  legacy. Fresh independent KCC, scalar-specific physical
  observation and clean release open. Installed V375 unchanged.
  Manifest PDP6-GCC-PHASE-H-SCALAR-PARAM-NATIVE-STORE-20261212-V2212.json
  SHA256 6df42d801553d6b428a00e2eb23b4a120656c9b8a17908b92a070c3cb71515c5.
  Evidence HOME/tmp/gcc-os-di-reclosure-v2023.QVesT0Tw;
  scalar-param-native-store-v2207/cc1,libbackend.a,
  scalar-param-native-store-v2207.patch; expr.c overlay on V2202.
  Matching generated build even-store-qualified-v2183/build/gcc.

## V2202 - direct scalar parameter load coordinates

- [x] V2190 reuse physical word coordinate for aligned full-word
  scalar parameter loads with proven even byte displacement.
  O2/256 PASS,4 changed,0/-16944240/0,zero absolute losses.
  Store-only opens4 Os ranks (58 words); ordinary-only opens2
  (28 words). Retain load-only.
- [x] V2192/V2193 H1024 each PASS,4 changed exclusively O2;
  nofold 0/-16944240/0,legacy 0/-16940640/0 vs V2189.
  G462 exact assemblies, V373 PASS; V202/V203 exact object rebind.
- [ ] V2196 shared store without volatility restriction opens2
  Os ranks6 words. Nonvolatile shared store O2/Os512 PASS,
  8 changed,-118/-18237010/0 vs V2190. Full V2198/V2199 absolute
  gates pass, G462 exact, V373 PASS; legacy still2 one-word Os
  deficits (generic SF Parameter both ABIs). Combined manifest
  assertion correctly rejected the candidate; retain V2190.
- [ ] O1 and Os rank0/256 (Os48 ties nofold/50 legacy); O2
  rank80/256 (20 ties), positive gap87835598 nofold,89560188
  legacy. Resolve shared-store legacy size ranks before adoption.
  Fresh independent KCC, scalar-specific physical observation and
  clean release open. Installed V375 unchanged.
  Manifest PDP6-GCC-PHASE-H-SCALAR-PARAM-LOAD-COORDINATE-20261212-V2202.json
  SHA256 5fa8a28bc60d3f3c1b18d33b800bec2d40e6cfccee65fe7801b16004468553c1.
  Evidence HOME/tmp/gcc-os-di-reclosure-v2023.QVesT0Tw;
  scalar-param-load-v2190/cc1,libbackend.a,
  scalar-param-load-coordinate-v2190.patch; expr.c overlay on V2189.
  Matching generated build even-store-qualified-v2183/build/gcc.

## V2189 - two-position named record byte stores

- [x] V2180 broad named byte stores and named volatile stores:
  each four stack losses vs V2175; relative Os deficits also open.
  Reject both. V2181 record-only aligned byte stores pass O2/256,
  12 changed,-212/-19025798/0 vs V2175. Ordinary-only restriction
  saves less (-128/-8580024/0). Retain record-only rule.
- [x] V2183 matching source/build, extend only V793 store MD
  eligibility to local O2 while retaining original Os predicate.
  Focus256 reproduces V2181. V2185/V2186 H1024 each PASS,12
  changed exclusively O2, both modes -212/-19025798/0 vs V2184.
  G462 exact assemblies, V373 PASS; V202/V203 exact object rebind.
- [ ] O1 and Os rank0/256 (Os48 ties nofold/50 legacy); O2
  rank82/256 (20 ties), positive gap97930786 nofold,99442586
  legacy. Parameter Array27684952, SF Parameter13396156,
  Mixed Stride12503312, AC0 Crossword11934144 ticks remain
  largest nofold gaps. Fresh independent KCC, scalar-specific
  physical observation and clean release open. V375 unchanged.
  Manifest PDP6-GCC-PHASE-H-EVEN-RECORD-BYTE-STORE-20261212-V2189.json
  SHA256 1ccda3607a6cb109565b4e6c85065dae9779183906ab4d83e7844d8720930ad4.
  Evidence HOME/tmp/gcc-os-di-reclosure-v2023.QVesT0Tw;
  even-store-qualified-v2183/cc1,source,build/gcc/libbackend.a,
  even-store-record-byte-v2183.patch; expr.c and pdp10.md overlays.

## V2184 - generic-cost two-position load extension

- [x] V2173 named volatile fields under generic cost model,
  O2/256 PASS,2 changed,-12/-80005576/-4,zero absolute losses.
  Ordinary parameter loads both models cause2 native size/stack
  losses; generic parameter loads without volatility guard cause2
  base stack losses. Reject both broader rules.
- [x] V2175 generic nonvolatile aligned parameter bytes plus named
  volatile same-word fields. O2/256 PASS,4 changed,-14/-83006716/-4,
  zero losses. All original V2167, Os and store guards preserved.
- [x] V2176/V2177 H1024 each PASS,4 changed exclusively base O2.
  Nofold -14/-83006716/-4,legacy -12/-82921296/-4 vs V2172.
  G462 exact assemblies, V373 PASS; V202/V203 exact object rebind.
- [ ] O1 and Os rank0/256 (Os48 ties nofold/50 legacy); O2
  rank82/256 (20 ties), positive gap116292704 nofold,117804504
  legacy. Most savings in already-winning cells. Independent KCC,
  scalar-specific physical observation and clean release open.
  Installed V375 unchanged.
  Manifest PDP6-GCC-PHASE-H-EVEN-GENERIC-LOAD-20261212-V2184.json
  SHA256 ed8ebb3df8f9878c6093411d2dc7b958eabc2844f37f0f64f0febae3e0946c40.
  Evidence HOME/tmp/gcc-os-di-reclosure-v2023.QVesT0Tw;
  even-field-generic-shared-v2175/cc1,libbackend.a,
  even-field-generic-shared-v2175.patch; expr.c overlay on V2172.

## V2172 - two-position named byte loads at O2

- [x] V2162 disabling regmove by coarse parameter-frame criteria
  gives68/44/80 absolute losses (leaf/large/args). Reject.
- [x] V2163 broad V793 even-field loads O2/256 PASS,20 changed,
  -248/-293204230/-2,6 absolute stack losses and2 Os deficits.
  V2164 probe replacement assertion corrected in V2165. Volatile
  and aligned-byte broad variants each6 absolute losses; named
  volatile variant zero absolute losses but2 Os deficits.
- [x] V2166 named byte-aligned 9-bit loads, O2/256 PASS,
  16 changed,-154/-69559394/0,zero absolute losses and Os rank0.
  Unsigned-only variant saves less; single-stride object-neutral.
  V2167 retains original store and Os predicates in MD, explicit
  local O2 guard. Reproduces V2166 metrics.
- [x] V2168/V2169 H1024 each PASS,16 changed exclusively O2,
  both modes -154/-69559394/0 vs V2161. G462 exact assemblies,
  V373 PASS. V202/V203 transaction objects exact in both modes.
- [ ] O1 and Os rank0/256 (Os48 ties nofold/50 legacy); O2
  rank82/256 (20 ties), positive gap119293844 nofold,120805644
  legacy. Parameter Array31063028 and Mixed Stride30488294
  ticks remain largest nofold gaps. Fresh independent KCC,
  scalar-specific physical observation and clean release open.
  Installed V375 unchanged.
  Manifest PDP6-GCC-PHASE-H-EVEN-NAMED-BYTE-LOAD-20261212-V2172.json
  SHA256 680bfccaf9ff4bd9aa5fc757b94f1fab952de5d0afbc748a21af76b43dc90bf5.
  Evidence HOME/tmp/gcc-os-di-reclosure-v2023.QVesT0Tw;
  even-field-qualified-v2167/cc1,source,build/gcc/libbackend.a,
  even-field-named-byte-v2167.patch; expr.c and pdp10.md overlays.

## V2161 - short affine scalar products in loops

- [x] V2149 broad early affine MULT expansion on generic O2:
  256 PASS,32 changed,-580/-61354374/-94,10 absolute losses;
  eight relative Os deficits. Reject.
- [x] V2151 recover exact REG_EQUAL modular MULT on DI low-word
  copies only within loop notes, validate RTL and run existing
  dead-code removal before loop analysis. O2/256 PASS,12 changed,
  -242/-80206162/-72 but six absolute losses. Reject broad rule.
- [x] V2153 restrict to even V1434 shift/add decomposition with
  total shift count <=2. Generic O2/256 PASS,4 changed,
  -238/-81421094/-66,zero losses and Os rank0. Native eligibility
  variant object-exact; native products already use shift/add.
  V2159 recovering from native ASHIFT produces four native
  size/time losses; retain generic V2153 only.
- [x] V2154/V2155 H1024 each PASS,4 changed exclusively base O2
  (Mixed Stride and Parameter Array, both ABIs). Both modes
  -238/-81421094/-66 vs V2147,zero absolute losses. G462 exact,
  V373 PASS. V202/V203 transaction objects exact in both modes.
- [ ] O1 and Os rank0/256 (Os46 ties nofold/48 legacy); O2
  rank84/256 (20 ties), positive gap177243598 nofold,178755398
  legacy. Gap down31.5% nofold; count unchanged. Investigate
  native affine profitability and remaining address/copy costs.
  Fresh independent KCC, parameter-specific physical observation
  and clean release open. Installed V375 unchanged.
  Manifest PDP6-GCC-PHASE-H-SHORT-LOOP-AFFINE-20261212-V2161.json
  SHA256 2987528e5af98cd29098e56970369d206e5d4380b1b011746e1cb7d38549847f.
  Evidence HOME/tmp/gcc-os-di-reclosure-v2023.QVesT0Tw;
  affine-short-generic-v2153/cc1,libbackend.a,affine-short-loop-v2153.patch;
  loop.c and pdp10.md overlays on V2147. Matching generated build
  affine-scale-v2151/build/gcc; use V2153 libbackend.a for C-only probes.

## V2147 - indexed logical shift difference

- [x] V2138/V2140 shared address and complementary bit-update
  skips: O2/256 PASS,56 changed,-168/-3104691227/0, but12
  absolute timing losses and4 Os deficits (6 excess words).
  The original hot arm gains an extra test; reject both variants.
- [x] V2141 folds dead C-R shift count in a straight-line
  postreload sequence into MOVN and existing V1171 indexed LSH.
  Preserve the tied operand, constant displacement, count
  liveness and effective-address shift semantics. No scratch AC.
  O2/256 PASS,36 changed,-36/-4750062816/0,zero losses.
- [x] V2142/V2143 H1024 each PASS,36 changed exclusively O2;
  nofold -36/-4750062816/0,legacy -36/-4750372412/0 vs V2136.
  G462 exact assemblies, V373 PASS. V2146 existing V202/V203
  observer32 PASS,512 intervals/1584 requests; all16 candidate
  whole objects match nofold H exactly.
- [ ] O1 and Os rank0/256 (Os46 ties nofold/48 legacy); O2
  rank84/256 (20 ties), positive gap258664692 nofold,260176492
  legacy. Most removed gap was in common oracle bit-update
  helpers, not an equivalent accessor-level speedup. Keep full
  H measurement basis. Mixed Stride108592890 and Parameter
  Array82240390 ticks account for73.8% of remaining nofold gap.
  Fresh independent KCC, scalar-specific physical observations
  and clean release open. Installed V375 unchanged.
  Manifest PDP6-GCC-PHASE-H-INDEXED-SHIFT-DIFFERENCE-20261212-V2147.json
  SHA256 8cfbbafd5a86d504e3058e61e68c226df7c7fc18ac8f5db4025df42d7a1d8275.
  Evidence HOME/tmp/gcc-os-di-reclosure-v2023.QVesT0Tw;
  shift-difference-v2141/cc1,libbackend.a,shift-difference-v2141.patch;
  pdp10.c overlay on V2136.

## V2136 - leaf native-byte regmove profitability

- [x] V2125 missing CONST_INT_P macro link failure corrected in
  V2127. Shared assignment/exit chain layout changes52 O2 objects,
  zero metric gain. Do not adopt.
- [x] V2128 three-word pure-save PUSH/POP leaf variant O2/256
  -120/-16236641/0 but2 Pair Access timing losses (+252152 each)
  and2 relative Os one-word deficits. Nonleaf object-neutral.
  Retain existing two-word speed-frame policy.
- [x] V2129 native-QI regmove guard -12/-1849620/0,28 changed,
  four native timing losses. V2130 additionally restricts to leaf
  functions; O2/256 PASS,4 changed,-4/-96180/0,zero losses.
- [x] V2131/V2132 H1024 each PASS,4 changed exclusively O2;
  both modes -4/-96180/0 vs V2123. G462 exact assemblies,
  V373 PASS, transaction objects exact. V2135 repeats existing
  KCC mnemonic inventory on candidate O1 and frozen KCC objects:
  814 matched labels,784 GCC shorter,30 ties,0 KCC shorter.
  No independent fresh KCC execution or layout equivalence claim.
- [ ] O1 and Os rank0/256 (Os46 ties nofold/48 legacy); O2
  rank112/256 (20 ties), positive gap2959976632 nofold,
  2961488432 legacy. Fresh KCC, scalar-specific physical observation
  and clean release open. Installed V375 unchanged.
  Manifest PDP6-GCC-PHASE-H-REGMOVE-BYTE-LEAF-20261212-V2136.json
  SHA256 f9e5ff222e957d212812e5c6b60b4e38519cf71671948e3f543a36b459085b7d.
  Evidence HOME/tmp/gcc-os-di-reclosure-v2023.QVesT0Tw;
  regmove-byte-leaf-v2130/cc1,libbackend.a,regmove-byte-leaf-v2130.patch;
  regmove.c overlay on V2123.

## V2123 - full scalar-word mask elision and native18 selector

- [x] V2107 full-word first-slice mask elision on V2093:
  O2/Os512 PASS,88 changed,-96/-7848570/0,zero absolute losses.
  Combined with V2096 union loads causes four absolute size/time
  losses; V2109 known-cross bypass eight timing losses per variant.
  Neither alternative adopted. V2110 incorrect nofold reuse path
  corrected in V2114. Mask-only H1024 both modes PASS.
- [x] V2115 extends V1587 deferred native18 selector to O2:
  O2/256 PASS,12 changed,-60/-8952144/0 vs V2107; closes four
  relative timing ranks, preserves zero Os ranks and absolute gates.
- [x] V2117/V2118 H1024 each PASS,100 changed (56 O2/44 Os).
  Nofold -156/-16800714/0,legacy -156/-16791434/0 vs V2106.
  G458 exact, four pointer-word lowering changes V2116 replay16
  PASS,zero metric changes; V2119 exact to mask candidate G.
  V373 PASS. V202/V203 exact object rebind in both modes.
  V2121 defined C64 PASS, V2122 existing wrap64 PASS,30720
  checks,zero expected mismatches; four O2 address bodies changed.
- [ ] O1 and Os rank0/256 (Os42 ties nofold/44 legacy); O2
  rank112/256 (20 ties), positive gap2960072812 nofold,
  2961584612 legacy. Fresh KCC, scalar-specific ordered physical
  observation and clean release open. Installed V375 unchanged.
  Manifest PDP6-GCC-PHASE-H-SCALAR-MASK-NATIVE18-20261212-V2123.json
  SHA256 77f3c208589b89414f0ecd03248e2465903ca362c9184b9e596aafaa38dba60e.
  Evidence HOME/tmp/gcc-os-di-reclosure-v2023.QVesT0Tw;
  native18-defer-v2115/cc1,libbackend.a,scalar-mask-native18-v2115.patch;
  expr.c and pdp10.c overlays on V2106.

## V2106 - direct named scalar store coordinates

- [x] V2087 regmove weighted reference bounds2/4: bound2 object
  exact, bound4 retains four native timing losses. Do not adopt.
- [x] V2088 even-coordinate scalar loads -98/-171658300/0,
  two +1-word absolute losses; stores -274/-68331412/0,zero losses.
  V2090 dynamic scalar loads -150/-110926260/0,stores
  -116/-21399366/0,zero losses but relative Os ranks open.
  V2091 omitting proven-cross branch20 absolute losses; reject.
  V2095 broad dynamic Os loads12 absolute losses; reject.
- [x] V2093 shared even-coordinate full scalar stores, Os256
  -224/-63111348/0,12 changed,zero losses. O2+Os ranks preserve
  Os closure, no new stack cost. V2101 corrected initial script
  argv error. V2102/V2103 H1024 each PASS,24 changed (12 O2/12 Os),
  nofold -498/-131442760/0,legacy -498/-131463780/0 vs V2086.
  G462 exact assemblies, V373 PASS. V202/V203 exact object rebind.
- [ ] V2092 combined constant scalar stores and union loads O2
  -362/-228197192/0,12 changed; V2096 shared Os -208/-50149348/0,
  12 changed,zero absolute losses but8 Os ranks14 excess words.
  V2094 mask-elision O2+Os512 PASS,88 changed,-96/-7865230/0,
  zero absolute losses,Os rank0; evaluate interaction with V2096.
  Neither alternative included in V2106.
- [ ] O1 and Os rank0/256 (Os38 ties nofold/40 legacy); O2
  rank116/256 (20 ties), positive gap2960303586 nofold,
  2961817946 legacy. Fresh KCC, scalar-specific physical observation
  and clean release open. Installed V375 unchanged.
  Manifest PDP6-GCC-PHASE-H-NAMED-SCALAR-STORE-20261212-V2106.json
  SHA256 bd9fc8e675c9f6da22ebd8211292ade993b6f1ded7297e50133d0c79c623ce18.
  Evidence HOME/tmp/gcc-os-di-reclosure-v2023.QVesT0Tw;
  named-scalar-store-shared-v2093/cc1,libbackend.a,
  named-scalar-store-coordinate-v2093.patch; expr.c overlay on V2086.

## V2086 - named physical pair coordinates, size rank reclosed

- [x] V2065 script formatting and V2066 helper-name link failures
  corrected in V2067. Signed pair-store probes: volatile4 time
  losses; ordinary O2 -118/-10206550/0,zero absolute losses but6
  Os ranks open. Shared V2069 Os4 timing losses; not adopted.
- [x] V2068 direct physical coordinates for byte-aligned full-pair
  loads from named word-addressed allocations. O2/256 PASS,
  36 changed,-656/-438892875/0,zero absolute losses,16 Os ranks
  open (135 words). Store variant18 absolute losses; reject.
- [x] V2071 broad Os load20 losses; shared-EA V2078 exact objects
  to V2071. V2077 admits Os volatile loads with dynamic byte
  displacement not proved even (highest_pow2_factor <2). Os256
  -264/-87462988/0,16 changed,zero absolute losses,Os rank0.
  V2079 extra SCmode admission object-exact; retain simpler V2077.
- [x] V2080/V2081 H1024 each PASS,52 changed (36 O2/16 Os).
  Nofold -920/-526355863/0,legacy -920/-526360231/0 vs V2064.
  G462 exact assemblies. V2083 observer32 PASS,512 intervals/1584
  requests,all16 candidate objects match H exactly. V373 PASS.
- [ ] O1 and Os rank0/256 (Os38 ties); O2 rank116/256 (20 ties),
  positive gap2965523650 nofold,2967059030 legacy. Continue copy
  and call-crossing register pressure. Fresh KCC, broader physical
  observation and clean release open. Installed V375 unchanged.
  Manifest PDP6-GCC-PHASE-H-NAMED-PAIR-COORDINATE-20261212-V2086.json
  SHA256 af32a176e22cadc225e40c2bb5ad55cba368ac26d9ac7e7191335206d6c6aaf6.
  Evidence HOME/tmp/gcc-os-di-reclosure-v2023.QVesT0Tw;
  named-coordinate-odd-v2077/cc1,libbackend.a,named-pair-coordinate-v2077.patch;
  manifest expr.c overlay on V2064.
- [ ] V2085 regmove narrow-extension restore guard on V2077:
  O2/256 PASS,28 changed,-12/-1849620/0,4 native timing losses
  (DI +181377, Pair Access +634027 each ABI); no rank change.
  Do not adopt broad rule. Inspect live-source restoration cost and
  native versus generic allocator effects. Diagnostic evidence
  regmove-narrow-v2085/matrix-v2085/report.json in same work root.

## V2064 - O2 shared terminal check-chain suffix layout

- [x] V2055 call-preservation penalties for register GIVs, one/two
  copy-cost units, O2/256 each PASS but24/40 absolute losses;
  reject. Largest four gap families account for79.7% of V2054 gap.
- [x] V2056 terminal-chain rule with three remaining checks is
  metric-neutral: greedy layout moves the epilogue ahead of the
  final suffix instead. V2057 preserves suffix via >=4 terminal
  predecessors, closes12 ranks but two Wide Grid71 time losses.
- [x] V2058 excludes calls in the continuation after the earliest
  shared-terminal check, complex edges and backward predecessors.
  O2/256 PASS,16 changed,-28/-902860/0,zero absolute losses.
- [x] V2059/V2060 H1024 each PASS,16 changed exclusively O2;
  nofold -28/-902860/0,legacy -28/-902500/0 vs V2054. G456 exact,
  six changed lowering cases replay V2063:24 control/candidate
  profiles PASS,each DAS -8/-188155/0. V373 PASS. V202/V203 exact
  objects both modes, prior physical observer rebound only.
- [ ] O1 and Os rank0/256 (Os38 ties); O2 rank120/256 (20 ties),
  positive gap3282621354 nofold,3284161102 legacy. Continue large
  gap register pressure and control-flow costs. Fresh KCC, broader
  physical observation and clean release open. Installed V375 unchanged.
  Manifest PDP6-GCC-PHASE-H-TERMINAL-LOCAL-CHECKS-20261212-V2064.json
  SHA256 79ffecc17b5b2dc9a812e13211ccee2ff8401881bb435b21b6ceee89462ce1d3.
  Evidence HOME/tmp/gcc-os-di-reclosure-v2023.QVesT0Tw;
  terminal-local-v2058/cc1,libbackend.a,terminal-local-checks-v2058.patch;
  manifest bb-reorder.c overlay on V2054.

## V2054 - Os signed wide-field residual, size rank reclosed

- [x] V2047 derives the signed physical residual directly from P
  for dynamic partial wide stores. Reuse existing indexed shifts;
  reverse the middle threshold comparison and preserve the aligned
  path and physical access count/order. Os256 PASS,12 changed,
  -504/-81816492/-8; zero absolute losses, Os rank0.
- [x] V2048/V2049 H1024 each PASS,12 changed exclusively Os;
  both modes -504/-81816492/-8 vs V2046. G462 exact assemblies.
  V2051 observer32 PASS,512 intervals/1584 requests,all16 candidate
  objects match H exactly. V373 PASS.
- [x] V2053 extending the signed residual to O2 gives12 changed,
  -504/-69412456/-8,zero absolute losses, but reopens the two
  one-word Wide Transactions71 Os ranks. Retain V2047 for now.
- [ ] O1 and Os rank0/256; O2 rank132/256 (16 ties), positive gap
  3283179400 nofold,3284718788 legacy. Fresh KCC and clean release
  open. Installed V375 unchanged; private V2047 candidate.
  Manifest PDP6-GCC-PHASE-H-WIDE-SIGNED-RESIDUAL-20261212-V2054.json
  SHA256 6b25131c93fdb86b559524cee86e0edf849ef389a103dd6ea67b24ff1ffde75b.
  Evidence HOME/tmp/gcc-os-di-reclosure-v2023.QVesT0Tw;
  wide-signed-v2047/cc1,libbackend.a,wide-signed-residual-v2047.patch;
  manifest expr.c overlay on V2046.

## V2046 - O2 loop-local variable shift immediates

- [x] V2037 corrects the neutral V2026 probe: simple constant SETs
  may have REG_EQUAL and be marked move_insn. Exclude libcalls and
  dependencies, not all move_insn. Four +2948 tick losses from
  suppressing useful induction reduction; reject broad rule.
- [x] V2039 retain positive halfword constants with single use in
  a variable shift, or a subtract whose result has a single use
  as the shift count. Preserve other induction opportunities.
  O2/256 PASS,56 changed,-102/-1303034315/-76,zero absolute losses.
  V2044 extending to Os gives exact objects, no benefit.
- [x] V2040/V2041 H1024 each PASS,56 changed exclusively O2;
  nofold -102/-1303034315/-76,legacy -102/-1304248255/-76 vs V2038.
  G462 exact assemblies. V2043 observer32 PASS,512 intervals/1584
  requests,all16 candidate objects match H exactly. V373 PASS.
- [ ] O1 zero; O2 rank132/256 (16 ties), positive gap3282580450
  nofold,3284119838 legacy; nofold gap down26.85%. Os2/256 (34
  ties),one word each in 71-bit Wide Transactions base/pdp6.
  V2038 remains closed-Os reference. Continue O2 control-flow and
  copy costs; reconcile Os. Fresh KCC and clean release open.
  Installed V375 unchanged; private V2039 candidate.
  Manifest PDP6-GCC-PHASE-H-LOOP-SHIFT-COUNT-20261212-V2046.json
  SHA256 436e821a2da0ec3833f457ce79200589569ec05da755212cfa689d9f1ab6f1b0.
  Evidence HOME/tmp/gcc-os-di-reclosure-v2023.QVesT0Tw;
  loop-shift-v2039/cc1,libbackend.a,loop-shift-count-v2039.patch;
  manifest loop.c overlay on V2038.

## V2038 - direct parameter pair coordinates and PRE72

- [x] V2023 span72 and96 Os256 object identical; retain72, four
  parameter-array changes,-16/-6292248/0,zero losses. Existing
  single-deletion CFG join/no-call/no-edge insertion policy unchanged.
- [x] Late DCE V2025 neutral after correcting V2024 missing link
  object. V2026 pair-slice bypass32 losses; initial loop rule neutral.
  V2028 broad signed pair store8 time losses; reject. V2029 direct
  parameter coordinate promising but includes rejected signed store.
- [x] V2030 reuse existing physical coordinate path for full pairs in
  word-addressed by-value parameter memory homes at Os, restrict
  even-residue scalar path to scalar width. Os256 -256/-29184278/0
  including PRE72; zero absolute losses, Os rank0. V2031 shared O2
  variant saves254 more words but reopens two Os ranks (4 words each).
  V2032 split O2 load/store: retain load (-88/-10093046/0) rather
  than store (-134/-7992930/0) because load closes two more O2 ranks
  relative to V2030, retaining zero Os rank deficits.
- [x] V2033/V2034 H1024 each PASS,36 changed (20 Os/16 O2),
  nofold -344/-39277324/0,legacy -344/-39230695/0 vs V2022.
  Zero absolute regressions. G462 exact assemblies, V373 PASS.
  V202/V203 exact object rebind; no new parameter-specific physical
  observation. Os0/256 (34 ties),O1 zero,O2 rank132/256 (16 ties).
  Aggregate positive O2 gap increased as Os improved; not closure.
- [ ] Continue O2 control-flow and MOVE costs. Fresh KCC and clean
  release open. Installed V375 unchanged; private V2032 candidate.
  Manifest PDP6-GCC-PHASE-H-PARAMETER-COORDINATE-20261212-V2038.json
  SHA256 e98cd81425752944181d46c7fe22cde559cf9431e8ad40d55431b8dcecf99762.
  Evidence HOME/tmp/gcc-os-di-reclosure-v2023.QVesT0Tw;
  param-load-v2032/cc1,parameter-coordinate-pre72-v2032.patch;
  manifest expr.c and gcse.c overlays on V2022 root.

## V2022 - shared dead Native9 and indexed wide-field shifts

- [x] V2012 extends existing postreload dead symbolic/frame Native9
  rules to O2, without changing preallocation or raw-wrap semantics.
  O2/256 PASS,60 changed,-288/-52028720/0; zero absolute losses,
  O2 rank132 but four Os rank deficits (38 excess words).
- [x] V2013/V2014 reuse signed LSH EA counts in dynamic wide fields:
  load bit-36, store -bit and 36-bit, keep physical access order.
  Shared helper and same rule at O2/Os. Os256 -628/-114082650/-2;
  O2/256 -498/-119196958/0 vs V2012. Zero absolute losses.
- [x] V2015/V2016 H1024 each PASS,76 changed vs V2005; nofold
  -1414/-285308328/-2,legacy -1414/-283217698/-2; G462 assembly
  exact. V2018 observer32 PASS,512 intervals/1584 requests; all16
  candidate objects match H exactly. Frame V2019 and symbolic
  V2020 each32 guest checks PASS. V3738 expected old failures
  and8 corrected passes.
- [ ] Relative policy: O1 zero; O2 rank132/256 (16 ties), Os2/256
  (34 ties), two words each in base DI Roots71/72. V1809 phase
  policy applies; V2011 remains zero-Os-rank reference. Absolute
  gates unchanged. Fresh KCC and clean release remain open.
  Installed V375 unchanged. Manifest
  PDP6-GCC-PHASE-H-NATIVE9-WIDE-INDEX-20261212-V2022.json
  SHA256 ed53d062e5ac4013c6dcf5155cf934de4d23ab27df6d8a560578bd9408643003.
  Evidence HOME/tmp/gcc-o2-native9-dead-v2012.jDGzyrqA;
  wide-index-v2014/cc1,source-v2012 plus wide-index-v2014/expr.c
  overlay; build-v2012/gcc with wide-index-v2014/libbackend.a.
  Reconcile DI Roots size and continue O2 control-flow costs.

## V2011 - O2 two-word pure save frames, Os crossword reclosure

- [x] V2003 two-word speed PUSH/POP O2/256 PASS,38 changed,
  -114/-18247772/0 vs V2002,zero absolute losses; rank133.
  Three-word variant -204/-24726752/0 but2 DI time losses;
  reject. Two-word variant alone has2 one-word Os rank losses.
- [x] V2004 reuse the existing short_crossword physical store rather
  than four native byte stores plus repeated typed adjustments.
  Os256 PASS,8 changed,-20/-3593356/0,zero losses; both Os
  ranks reclosed in combined candidate. V2005 shares prologue and
  epilogue predicate; other frame selection unchanged.
- [x] V2006/V2007 H1024 both modes PASS,46 changed, nofold
  -134/-21841128/0,legacy -134/-21867112/0,zero absolute losses.
  Os0/256 (35 ties),O1 zero,O2 rank133/256 (16 ties).
  G434 assembly exact,28 changed: V2010 replay112 profiles PASS,
  both modes -84/-15006651/0. V2009 independent frame fixture20
  configs/40 guest checks PASS. V3738 expected old failures and8
  corrected PASS. V202/V203 exact to V2002, observer rebound only.
- [ ] Continue O2 control-flow and MOVE costs. Independent KCC,
  broader physical observations and clean release remain open.
  Installed V375 unchanged; private V2005 candidate.
  Manifest PDP6-GCC-PHASE-H-O2-TWO-SAVE-FRAME-20261212-V2011.json
  SHA256 d21513d59253511ef79ea846b6a5f2a42bcf60ff0db4bf982e6bf6f2500131f3.
  Evidence HOME/tmp/gcc-o2-push-policy-v2003.g7Lz4Hkt;
  combined-v2005/cc1,push2-crossword-v2005.patch,manifest overlays.

## V2002 - O2 direct returns, ordered CAM folding, V375 rebase

- [x] V1978 equal-frequency diamond policy O2/256 PASS but60
  absolute losses; V1979 no-force-mem14 losses. V1980 selective
  ALU/compare probes unprofitable or ineffective. Reject them.
- [x] V1981 emits POPJ for a bare recognized return also reachable
  by fallthrough, retaining the original return and label.
  V1982/V1983 H1024 both DAS PASS,90 O2 objects changed,
  0/-3974592/0 words/ticks/stack,zero absolute losses; rank140.
  G436 exact,26 changed replayed V1989:104 control/candidate
  profiles PASS,0/-35644800/0 per mode. Existing V1095 clean
  SIMH used after reproducing installed floating failures on
  control and candidate; select existing CRT by exit symbol.
  V1985 physical observer16 PASS,256 intervals/792 requests.
- [x] V1986 dead load-to-CAM fold with swapped operands had two
  time losses despite smaller objects. V1990 retains operand order;
  ordinary nonvolatile load, dead AC, adjacent or across unit index
  update with -1(AC), no special packed load or fixed/global clobber.
- [x] Concurrent DSH V385 integration installed V375 expmed.c
  constant bitfield offset fix (28a55998, release cfd635ef). Do not
  overwrite it. Private frozen V1454 prefix verifies all48 manifest
  files; installed V375 H1024 nofold objects exact to V1454 (V1994).
  V373 regression passes both corrected candidates at all levels on
  AAP/SIMH. Reject hybrid V1998 (8 unexpected G changes); complete
  V2000 return rebuild restores all462 assemblies. CAM build uses
  consistent generated objects and exact V375 expmed.c overlay.
- [x] V1996/V1997 H1024 both DAS PASS,12 changed O2 vs V1981,
  -56/-83296105/0 nofold,-56/-83744896/0 legacy,zero absolute losses.
  V1999 G462 assembly exact to V1981, V202/V203 exact H objects.
  Os0/256 (35 ties),O1 zero,O2 rank137/256 (16 ties), both modes.
- [ ] Resolve remaining137 O2 deficits, prioritize packed families
  with large dynamic JRST/MOVE gaps; no relaxation of absolute
  gates. Fresh KCC, broader physical observations and clean release
  open. Current installed V375, private candidate cam/cc1 only.
  Manifest PDP6-GCC-PHASE-H-O2-RETURN-CAM-BITFIELD-20261212-V2002.json
  SHA256 ad4316446625b094ddabee3a04c05fa476f473cb1aaecf5035fa980571c325bc.
  Evidence HOME/tmp/gcc-bitfield-rebase-v1991.zdS8tI1R;
  cam/cc1,return-cam-bitfield-v2002.patch,prefix-v1454;
  source root HOME/tmp/gcc-o2-cam-fold-v1986.CCUpjniW/source-v1986
  plus exact expmed-v375.c overlay. Use frozen prefix for old harness.

## V1977 - O2 short Boolean skip-chain layout

- [x] V1966 six largest gap families,24 O2 profiles per valid
  flag probe. No-force-mem -36/-187203804/0, no-reorder
  -24/-3140853442/0, no absolute losses. No-expensive 16 losses,
  no-strength-reduce24, no-rerun-loop-opt20. Branch-on-count-reg
  CLI unsupported; combined probe invalid too. Diagnostic only.
- [x] V1967 broad fallthrough guard O2/256 semantic pass but116
  absolute losses, reject. V1968 CFG dump shows common return
  moved ahead of two conditional comparisons, destroying one-word
  skip and introducing compensation. V1969 include dependency
  corrected in V1970; broad skip rule has three wide-grid time
  losses. V1971 restricts to existing adjacent forward comparison
  chains, no other real interior insns, single recognized one-word
  Boolean register SET, normal unplaced edges. Preserve PGO and
  other reordering. Generated header dependencies recorded.
- [x] V1972/V1973 H1024 both DAS PASS,32 changed only O2;
  nofold -64/-124225940/0,legacy -64/-124217574/0 vs V1959.
  Zero absolute losses. Os0/256,O1 zero,O2 rank148/256 (12 ties).
  G454 assembly exact;8 changed lowering cells requalified V1976
  with existing V169/V588 oracles and upstream CRT (V1975 wrong
  startup lacked exit symbol).32 control/candidate profiles,
  64 normal guest runs plus32 AAP profiles PASS. Each DAS mode
  -16 words/-2970280 ticks/0 stack,zero absolute losses.
- [ ] Continue O2 control-flow costs: 50-percent diamond placement
  exchanges which arm pays JRST despite equal estimated frequency.
  V1966 no-reorder benefit is not a generally qualified policy.
  Fresh KCC, independent physical observations of new H objects,
  consolidated clean release remain open. V202/V203 exact; V1454
  production unchanged. Correct suffix-aware rank grouping148.
  Manifest PDP6-GCC-PHASE-H-O2-SKIP-LAYOUT-20261211-V1977.json
  SHA256 d5c1af3420fd78152acd78feb36b54b66ab87f4a0f75d9697c0f94d3e194e409.
  Evidence HOME/tmp/gcc-o2-skip-chain-v1969.15ZzZB3l;
  skip-v1971/cc1,short-skip-layout-v1971.patch; manifest overlays.

## V1965 - Os size rank reclosed, O2 profile diagnostics

- [x] V1959 re-evaluates the longer single-deletion PRE bound on
  V1951. 56/64 CUIDs give identical Os256 objects; both pass with
  no absolute losses (the earlier V1917 stack losses no longer
  occur on the current lowering/allocation). Retain smaller tested
  useful bound 56; existing CFG join/no-call/no-edge gates unchanged.
- [x] V1961/V1962 H1024 both DAS PASS, four DI Roots Os objects
  changed, each -5 words. Nofold -20/-464840/0, legacy
  -20/-453715/0 vs V1951. No absolute regressions. G462 V1963
  assembly exact. Os0/256 deficits (35 ties) both modes; O1 zero,
  O2 rank150/256 (12 ties). Other levels unchanged.
- [x] V1964 profile diagnostic: six packed families account for
  4301034992 of 4697884731 positive model-tick gap vs V1951.
  Opcode 200 MOVE +1930066 executions/+8751483062 ticks,
  201 MOVEI -1811160/-7204614958, 254 JRST +667396/+4015479928.
  Aggregate profile differences, not causal proof. Investigate
  register-copy cost and loop/CFG layout before more pointer rules.
- [ ] Resume O2 rank work from frozen V1959 span56 Os reference.
  Reconcile relative sizes after O2 improvements; keep absolute
  gates. Fresh KCC, independent physical observations of new DI
  Roots objects and clean release open. Production unchanged.
  Manifest PDP6-GCC-PHASE-H-OS-RANK-RECLOSURE-20261211-V1965.json
  SHA256 c5f3f5aba464d17132434ad1fe93858e94f59d57365a8b6621e6bb616371d44b.
  Evidence HOME/tmp/gcc-os-pre-revisit-v1959.GEkto6D0;
  56/cc1,pre-span56-v1959.patch; manifest gcse.c overlay on V1951.

## V1960 - eliminate dead frame index copies after reload

- [x] V1948/V1950 pre-rewrite frame native9 pattern had no effect:
  backward peephole traversal rewrites the later operation first.
  V1951 instead matches the destructive V1892 form after a register
  copy; both indices must die, with distinct nonfixed nonglobal hard
  registers and no EA/result overlap. Reuse existing peep2 liveness.
- [x] V1952 Os256 PASS; V1954/V1955 H1024 both DAS PASS,
  eight changed only Os, -12 words/-269820 ticks/0 stack in both
  modes, zero absolute losses. G462 exact objects both modes
  (454 assembly exact,8 debug-comment deltas reassembled V1958).
  V1957 frame oracle32 PASS. V202/V203 objects unchanged.
- [ ] Os rank2/256,4 excess words in Base DI Roots (2 per ABI).
  O2 rank150/256, O1 zero. Independent KCC and consolidated
  release open; production V1454 unchanged. V1951 private candidate.
  Manifest PDP6-GCC-PHASE-H-OS-FRAME-COPY-20261211-V1960.json
  SHA256 f2b7ef8f9e0e365e2e7f9387b04c804a757e758cd0c359f69faef6b5afc91699.
  Evidence HOME/tmp/gcc-os-frame-copy-v1948.auWWHUv1;
  source-v1948,build-v1948,frame-v1951/cc1,frame-copy-v1951.patch.

## V1953 - common O2/Os indexed pair shifts

- [x] V1938 combines V1933 indexed physical loads with signed
  indexed pair shifts. Load bit-36, store -bit/36-bit; existing
  aligned path, raw pair semantics and physical ordering retained.
  O2-only V1940/V1941 H1024 both DAS PASS,52 changed O2 vs V1933,
  -583/-134292671/-14 nofold, -583/-134296311/-14 legacy.
  G462 V1942 assembly exact; O2 rank144,Os12/120 excess words.
- [x] Shared V1944/V1945 H1024 both DAS PASS; additionally 52 Os
  objects changed, -616/-131094746/-12 nofold,
  -616/-131088940/-12 legacy. Zero absolute losses both modes.
  All non-Os objects exact to O2-only. G462 V1946 assembly exact.
  V1943/V1949 existing V202/V203 physical observer32 PASS,
  512 marked intervals/1584 exact ordered requests (control and
  candidate). O2 evidence rebound by object identity.
- [ ] Shared candidate O2 rank150/256,Os4/256 (six excess words:
  Base DI Roots2 and Pair Parameter1 per ABI),O1 zero. Keep
  absolute gates; reconcile relative ranks. Fresh KCC and clean
  release open; production V1454 unchanged.
  Manifest PDP6-GCC-PHASE-H-O2-OS-PAIR-SHIFT-SHARED-20261211-V1953.json
  SHA256 5970f8eca44dcbfd076dde940f1a274900b48110f028e1f990d978159a3c1064.
  Evidence HOME/tmp/gcc-o2-pair-combined-v1938.83annO67;
  shared/cc1,pair-shift-shared-v1938.patch; manifest overlays.

## V1939 - O2 indexed physical load, pair shift probes

- [x] V1933 indexed physical load extends the existing local size
  load selection to O2, without changing stores or origin constraints.
  V1935/V1936 H1024 both DAS PASS,40 changed only O2, nofold
  -114/-61596874/-2, legacy -114/-61564006/-2 vs V1923.
  G462 V1937 assembly exact; zero absolute losses. O2 rank150/256,
  Os4/256 (4 excess words; Os objects exact), O1 zero. V1809 phase
  completion rank policy remains in effect; reconcile Os after O2.
- [x] V1933 join/clear probes failed recognition because MD guards
  were not changed consistently. Not integrated. V1934 O2-only
  pair shift load/store/both Os256-independent probes all semantic
  PASS: load -282/-114799771/-2; store -297/-35344900/0 but one
  V202 +967 tick loss; both -583/-135862497/-14, no losses and
  O2 rank146/256. These probes are against V1923, not additive.
- [ ] Combine indexed load and pair shifts; test shared Os selection
  and reconcile new relative size deficits. Reuse existing V202/V203
  physical observer. No fresh KCC or clean release yet.
  Manifest PDP6-GCC-PHASE-H-O2-INDEXED-PHYSICAL-LOAD-20261211-V1939.json
  SHA256 0118273f179689fa7bcb25c7db7933582529b7feb4c4aa566982cec0d2d4055a.
  Evidence HOME/tmp/gcc-o2-physical-policy-v1933.1dBQrx7V;
  indexed/cc1,indexed-load-v1933.patch. Manifest source overlays
  gcse.c,toplev.c,expr.c on V1892 root. V1454 unchanged.

## V1932 - Os relative size rank closed

- [x] V1914 flag probes give no further DI Roots size gain.
  V1915 32/40/48 CUID limits give identical focused size gains;
  V1916 Os256 PASS with 32,-64 words/-16936704 ticks/0 stack.
  V1917 64 limit rejected for four +1 stack losses.
- [x] V1918/V1919 H1024 both DAS PASS,12 changed exclusively Os;
  nofold -64/-16936704/0,legacy -64/-16917027/0 vs V1909.
  Zero absolute losses. G462 V1920 assembly exact. Os2/256,
  18 excess words. Retain the smallest tested useful bound.
- [x] V1921 indexed physical native18 load closes size ranks but
  V1922 has four mixed-align time losses (+36940 each); reject
  unrestricted selection. V1923 selects the existing indexed
  word/shift path only for declaration origins PARM_DECL/VAR_DECL
  at Os, retaining native LDB for other origins and native stores.
- [x] V1924/V1925 H1024 both DAS PASS,12 changed exclusively Os;
  nofold -168/-171184622/0,legacy -168/-171202553/0 vs span32.
  No absolute losses. G462 V1926 assembly exact. Os0/256,
  227 wins/29 ties, both modes. O1 zero deficits, O2 rank154/256.
- [x] V1927/V1928 initial test layouts did not reach new lowering;
  V1929 corrected layout reaches it, missing test-exit symbol fixed
  in V1930. V1930/V1931 eight profiles,16 guest runs PASS,
  448 marked global read intervals/560 exact requests with existing
  V202 observer. By-value parameter values checked, stack requests
  not observed. Test and replay script retained in pdp10-testkit.
- [ ] Resume O2 rank work from frozen V1923 Os reference. Preserve
  zero Os deficits and absolute gates; reconcile relative policy
  after O2 changes. Cumulative nofold -1248 words vs V1828.
  Fresh independent KCC comparison and consolidated clean release
  remain open. V1454 production unchanged.
  Manifest PDP6-GCC-PHASE-H-OS-RANK-CLOSURE-20261211-V1932.json
  SHA256 e32ab8a699f15b45eed6b03eec65e549e1363b3b5d2044b57ec5f48234187a7c.
  Evidence HOME/tmp/gcc-os-halfword-origin-v1923.HKqLoBdx;
  known/cc1,size-policy-v1923.patch,source overlays in manifest.

## V1913 - bounded single PRE deletion and loop-free CSE

- [x] V1900/V1901-V1903 broad symbolic lifetime, single deletion
  and extra CSE probes reject: 12,8,4 absolute losses respectively.
  Residual expiry change gives no focused gain. V1905/V1906
  24-CUID bound alone still loses DI model time.
- [x] V1907/V1908 require a CFG join, no calls and bounded static
  interval exposure for single-deletion PRE; permit one extra
  post-GCSE CSE cleanup only for functions without loop-begin notes.
  Preserve no-edge-insert and existing PRE legality. Os256 PASS.
- [x] V1909 named 24-CUID threshold; V1910/V1911 H1024 both DAS
  PASS,16 changed only Os,-88 words/-2057944 ticks/-4 stack,
  no absolute losses. G462 V1912 assembly exact.
- [ ] Os rank2/256,30 excess words both DAS, DI Roots base15 each.
  O2 rank154/256 solely due to faster Os; O1 zero. Cumulative
  nofold -1016 words vs V1828. No fresh KCC or physical observer
  qualification. Clean release/promotion open; V1454 unchanged.
  Manifest PDP6-GCC-PHASE-H-OS-JOIN-PRE-CSE-20261211-V1913.json
  SHA256 413fc88d6b6f7d3ba88ec989a01ed37484a1d4f81586e1356263b38040633c3d.
  Evidence HOME/tmp/gcc-os-policy-v1907.XijcrgRP; policy-v1909/cc1,
  size-policy-v1909.patch; source overlays gcse.c and toplev.c on
  manifest-complete V1892 root. No gate relaxation.

## V1899 - bounded-call size PRE and postreload frame native9

- [x] V1887 one/two/three-call exposure probes,23 cells each:
  -48 words,11 remaining rank deficits,zero size losses; retain
  smallest bound. Keep two-deletion/no-edge restrictions and
  existing PRE legality. Count relevant static call instructions
  in endpoint/transit intervals, not dynamic frequency.
- [x] V1888 Os256 PASS; V1889/V1890 H1024 both DAS PASS,
  four changed Os DI Roots objects, each -24 words/-1 peak stack.
  Nofold -96/-2354733/-4,legacy -96/-2351650/-4 vs V1879.
  Zero absolute losses. G462 V1891 assembly exact. V1893
  manifest SHA256 8b2fd9db2244b8c3b45f632998970127509d1ca6a84603639e87ae95db6b7bdf.
- [x] V1892 frame native9 postreload peephole reuses a dead nonzero,
  nonfixed hard index; preserve allocated result and frame origin,
  consume address before destroying index. Result must not overlap
  index or origin. Existing peep2 liveness, five instead of six words.
  Manifest-complete source verified before build; no new pseudos.
- [x] V1894/V1895 H1024 both DAS PASS,28 changed exclusively Os;
  nofold -136/-14235097/0,legacy -128/-14076630/0 vs V1887.
  Zero absolute losses. G462 exact objects both modes (332 assembly
  exact,130 comment deltas independently assembled). V1897 frame
  oracle32 PASS,2 destructive sequences per candidate Os profile.
  V202/V203 object identity retains prior scoped physical evidence.
- [ ] Continue Os rank10/256,60 excess words both DAS; DI Roots30,
  Pair Parameter10,Pair Embedded8,Complex Words8,Record Byte Position4.
  O2 rank150/256 due solely to faster Os; O1 zero. No fresh KCC
  or physical observer run on new changed objects. Consolidated
  clean release/promotion open; V1454 production unchanged.
  Manifest PDP6-GCC-PHASE-H-OS-POSTRELOAD-FRAME-NATIVE9-20261211-V1899.json
  SHA256 c5b0ee942d9337dd965d4939e5151cebc8438c56bf18db23034c11676466f916.
  Evidence HOME/tmp/gcc-os-frame-dead-v1892.fTLXt3bp;
  source-v1892,postreload-frame-native9-v1892.patch,frame-v1892/cc1.

## V1886 - Os postreload native9, manifest-complete source

- [x] V1861 bounded single PRE deletion probes: -16/-68 words,
  no additional relative rank wins. Early destructive native9
  V1862/V1863 +122 words,14 size losses; reject.
- [x] V1865 late preallocation split Os256 PASS,-222 words,
  -57745772 ticks,+4 summed peak stack; ten absolute losses.
  V1868/V1869 matching scratch constraints produce 27/27 exact
  objects even when preferred; no gain.
- [x] V1870 postreload peephole retains allocation, only replaces
  untied six-word native9 with existing five-word destructive
  form when distinct nonzero allocatable index AC is dead.
  Existing peep2 liveness, no new pseudos or verification scheme.
- [x] V1871/V1872 exposed stale source snapshot in original
  V1800 tree: local-alloc.c V1811,loop.c V1813,reload1.c V1828
  were stored separately. V1875 reproduced ten unexpected O2
  deltas without the peephole. Restore manifest hashes in private
  tree; V1877/V1878 all12 O2 deltas assembly exact to V1854.
- [x] V1879 rebuilt from manifest-complete source. V1880/V1881
  H1024 both DAS modes PASS,60 changed exclusively Os; nofold
  -268/-69740168/0,legacy -268/-69770208/0 vs V1854; zero
  absolute losses. G462 exact objects both modes,454 assembly
  exact,8 BLT comment-only MD line changes. V1883 symbolic32 PASS,
  V1884 observer16 PASS,256 intervals/792 requests, H rebind exact.
- [ ] Continue Os rank11/256 (119 excess words nofold,117 legacy);
  DI Roots base82 words, other cases37. O2 rank148/256 (code
  unchanged), O1 zero; no independent KCC rerun. Use V1879 source
  manifest and private compiler; clean release/promotion open.
  V1454 production unchanged; no gate relaxation.
  Manifest PDP6-GCC-PHASE-H-OS-POSTRELOAD-NATIVE9-20261211-V1886.json
  SHA256 bc30fa0752345a375994779ca1b0730d95d43e5c39f31c85a884b01ed84de80f.
  Evidence HOME/tmp/gcc-os-native9-v1862.HuA1qy8V;
  source-v1862, postreload-native9-v1879.patch, postreload-v1879/cc1.

## V1860 - supplemental Os PRE, CFG call-span policy

- [x] V1850 dumps identify symbolic native9 UNSPEC30 reuse;
  SF roots retains the selector across up to four calls.
- [x] V1851 three 33-cell size probes; V1852 requires at least
  two eliminated computations and no call in the layout span:
  Os256 PASS,36 object changes,-428 words/-465407598 ticks/0
  stack,zero absolute losses. Call-only V1853 retains eight
  DI/Pair Access time losses; reject.
- [x] V1854 replace layout approximation by actual predecessor
  traversal, retained definition boundaries and endpoint call
  intervals. One worklist/first-last call arrays/two bitmaps.
  Keep classic GCSE, hoisting and original PRE legality; reject
  new edge computations. V1855 Os256 exact to V1852.
- [x] V1856/V1857 H1024 both DAS PASS,36 changed exclusively Os;
  nofold -428/-465407598/0,legacy -428/-465404672/0,zero absolute
  losses. V1858 G462 assembly exact to V1828. Os15/256 deficits
  (164 excess words nofold,172 legacy),O2 147/256 due solely to
  improved Os; O1 zero. No fresh KCC execution.
- [ ] Continue Os rank 15->0 with V1854 as scoped private candidate.
  Refine single-elimination profitability and register pressure;
  price native9 UNSPEC correctly (separate five-word cost probe
  has no size change in33 cells, not integrated). Physical observer
  rebind of changed H objects, clean release/promotion open.
  V1454 production unchanged. No absolute gate relaxation.
  Manifest PDP6-GCC-PHASE-H-OS-SUPPLEMENTAL-PRE-20261211-V1860.json
  SHA256 f13b12aa07e2b10a439cfda8c6de77f0bcefd87e970918b6a60baaaf6147ce71.
  Evidence HOME/tmp/gcc-os-pre-cfg-v1854.VkzGRErR;
  supplemental-pre-v1854.patch and cfg/cc1 retained.

## V1849 - Os rank prioritized, supplemental PRE experiment

- [x] Operator moved Os rank work ahead of the remaining O2 rank
  work; V1828/V1835 retained as the exact reference, absolute
  size/time/stack gates unchanged. Nofold 23/256 deficits,238 words.
- [x] V1836 207 compile/assemble/link diagnostic runs: expensive
  flag -62 words but one size loss; force-mem +110, reorder +65,
  branch-count unchanged. V1838 RTL dumps isolate the five-word
  record-byte-position CSE gain and DI-root differences.
- [x] V1840 six isolated pass variants,138 link-only results.
  PRE replacing classic GCSE -270 words,9 deficits,5 size losses;
  no hoisting unchanged; loop motion +47; extra CSE -10.
  V1842 full Os256 PASS with scoped post-GCSE CSE,32 object deltas,
  0 summed words/+37481480 ticks/-16 stack,4 mixed-byte losses.
  Reject broad extra CSE.
- [x] V1844 PRE without new edge computations -368 words,9 deficits,
  5 size losses. V1846 conservative copy-count and expression-cost
  variants replacing classic GCSE lose existing eliminations; reject.
- [x] V1847 retains classic GCSE and hoisting, adds one scoped PRE
  pass with complete CUID/register-set rebuild and no new edge
  computations. Size-only 23-case probe -402 words,9 deficits,
  zero size losses. V1848 full nofold Os256:72 fresh PASS,112
  exact retained results,72 production-exact. Relative to V1828,
  72 object changes,-904 words/-489841300 model ticks/+20 summed
  peak stack; 9/256 deficits,70 remaining excess words,zero size
  losses. Absolute losses: DI and Pair Access time (8 cells),
  SF Parameter peak stack +5 (4 cells). Reject for promotion.
- [ ] Refine supplemental PRE's reaching-pseudo lifetime/copy
  profitability; preserve classic GCSE gains and resolve those 12
  absolute losses before further H/G, both DAS and KCC qualification.
  No weakened gates, no production or live GCC source changes.
  V1847 experimental cc1 SHA256
  deb8dcb1b27a402e4c6d0d65b8240f1aaca82e87980fcd2e8ec5f3418adac3e3.
  Evidence HOME/tmp/gcc-os-pre-hybrid-v1847.U0i6DT9J/matrix-v1848/report.json
  SHA256 551638ce751c82c986071f60b8916002450a0a804b84b3f465e500f3e203d1ce.
  Earlier diagnostic directories: gcc-os-policy-v1836.C3drbxpa,
  gcc-os-pass-v1838.yFQK1Gje, gcc-os-isolation-v1839.d4fEsUoa,
  gcc-os-cse-v1841.QuvF2Vsb, gcc-os-pre-ledger-v1843.d3vmHS9P,
  gcc-os-pre-noedge-v1844.wuhB6kNJ, gcc-os-pre-profit-v1845.ES5X9lYp.

## V1835 - native O2 stack regressions resolved

- [x] User-approved V1809 phase policy: absolute gates unchanged;
  resolve O2 relative deficits first, freeze reference, minimize
  Os, reconcile O2. Relative deficits allowed during development.
- [x] V1811 actual two-use loop depth guard for REG_EQUIV cheap
  constant rematerialization:256 O2 PASS,2 remaining stack losses,
  SF Parameter fixed, no Indirect Root regression.
- [x] V1813 avoid redundant hoisted word copies of still-live
  wide pairs across call-containing loops:256 O2 PASS,zero
  absolute losses, Volatile Pair fixed.
- [x] V1828 limit initial spill sharing to one word, grouped
  sparse list linear scan per allocation, same conflict proof.
  H1024 both DAS object exact to V1813, G462 assembly exact.
  Vs V1763 nofold -2604 words/-867133087 ticks/-26 stack,
  48 O2 changes,zero absolute losses; G461 exact,one replay tie.
  V1833/V1834 32 PASS each; V1821/V1822 observer12 PASS,
  192 intervals/588 requests bound by object identity; V1832
  native O2 128 exact objects,12 shares/12 checks,24 copies.
- [ ] Continue O2 139/256 actual runtime deficits. Relative Os
  23/256 deferred under V1809, KCC0/814. Scoped spill proof,
  clean release/promotion open; V1454 production unchanged.
  Manifest PDP6-GCC-PHASE-H-O2-STACK-PRESSURE-20261211-V1835.json
  SHA256 562e4ac827b6b0a09c382fcccec914c1a3f0af791cb6e530c5590e5b79644a8d.

## V1808 - native O2 spill homes and cheap constant pressure

- [x] V1761 priority for preserved pairs:256 O2 PASS,12 absolute
  losses vs V1749 (10 stack,2 time). Rejected.
- [x] V1800 reuses global interference for initial unassigned
  temporary spill homes, exact same one/two-word extent, all
  previous owners disjoint; setjmp/nonlocal functions excluded.
  Sparse bookkeeping freed after initial allocation. 256 O2 PASS.
  Mixed Pair and Mixed Pair Words stack deficits eliminated;
  Volatile Pair +2->+1 per ABI. DI/Pair Access also save stack.
  Vs V1763 -2572 words/-822279127 ticks/-12 stack,4 losses,
  all stack. Vs V1744 Pair Access +75660 ticks per ABI retained.
- [x] V1804 REG_EQUIV cheap constant rematerialization:256 PASS,
  SF Parameter extra preserved AC eliminated;2 stack losses
  remain in Volatile Pair,2 new Indirect Root time losses due
  to repeated loop constant load. Experimental -2 marker.
- [x] V1806 use -1 constant marker and weighted reference cost
  guard:256 PASS,object exact V1800; too conservative.
- [ ] Continue V1800,4 stack losses: SF Parameter one AC save
  and Volatile Pair one word per ABI. Refine rematerialization
  using actual use frequency, and investigate remaining live
  pair/register pressure; do not merge interfering homes.
  Before adoption, review sparse slot search complexity and
  prove overlap/alias/reload correctness with dedicated tests;
  full H/G pending. Provisional O2 141/256,Os23/256.
  V1763 remains qualified reference; V1454 production unchanged.
  Evidence /home/theseus/tmp/gcc-spill-homes-v1800.O1HCnKc7/stack-pressure-v1808.json
  SHA256 19cd4423e350d231b8e680b94292abfdba34139d4f63ec24331ea211c4dee180.

## V1776 - generic O2 origin and GIV grouping

- [x] V1761 preserved pair allocation priority on V1744:256
  O2 PASS,12 absolute losses vs V1749; reject.
- [x] V1763 select proven origin/expiry/rematerialization and
  constant-scale GIV grouping in generic/size cost model. Native
  speed remains V1749. 512 O2/Os PASS,zero absolute losses.
- [x] H1024 both DAS PASS,44 Base O2 and16 Os object changes.
  Nofold -3334 words/-1472748677 ticks/-112 stack vs V1749.
  G462 text/object exact both modes. V1768/V1769 32 PASS each;
  V1771/V1772 observer12 PASS,192 intervals/588 requests.
  V1773 52 GIV admissions in20 hash-bound natural H cells.
- [ ] O2 148/256 (gap4929265318), native speed pressure and
  broad V1744 eight stack losses remain. Os17/256 (183 words),
  due to absolute O2 improvement; restore independently later.
  O1/KCC zero deficits. V1763 private qualified development
  candidate; clean release/promotion open; V1454 unchanged.
  Manifest PDP6-GCC-PHASE-H-O2-GENERIC-ORIGIN-GIV-20261211-V1776.json
  SHA256 23af6d80606adc8dc16e60f4b2e81a93d80913acf2f98e7deaa10659a1dc654a.

## V1760 - isolated destructive symbolic native9 selector

- [x] V1747 destructive frame extension:256 O2 PASS,14 losses
  vs V1718 (six more than V1744); reject.
- [x] V1749 isolate destructive symbolic selector on V1718,
  retain original origin proof, private index clobber and
  earlyclobber destination. 256 O2 PASS,-14 words/-3392848
  ticks/0 stack,zero absolute losses.
- [x] H1024 both DAS PASS,16 O2 objects changed,6 improvements,
  10 metric ties. G462 all objects exact both modes. V1755
  raw wrap/live index32 PASS,132 checks/run. V1757 existing
  V202 observer4 PASS,160 intervals/160 physical requests.
- [ ] V1749 qualified private reference; Os0/256,KCC0/814,
  O2 166/256. Resolve V1744 eight stack losses (DF pair
  allocation and SF parameter) and 23 provisional Os deficits.
  No broad frame expansion or CSE expiry workaround.
  Clean release/promotion open; V1454 installed unchanged.
  Manifest PDP6-GCC-PHASE-H-O2-DESTRUCTIVE-NATIVE9-20261211-V1760.json
  SHA256 f329208cd270ae350a5c87fc68fb99bfa2cc690614260706584077e283aa99fe.

## V1746 - GIV grouping and destructive symbolic index experiments

- [x] V1732 extend V1718 symbolic origin/expiry/rematerialization
  to O2, share positive-benefit single-use GIVs at O2/Os. 512 PASS.
  O2 -6236 words/-2367305274 ticks/-72 stack,10 losses;
  Os -124/-256232568/-36,zero absolute loss.
- [x] V1735 require benefit > copy cost, V1737 retain old grouping
  and test remaining groups with real reduction cost/lifetime.
  Both 512 PASS,object exact to V1732. Low-benefit group was
  pre-existing; new groups change simultaneously live IVs.
- [x] V1740 group only nontrivial constant scales with constant addend.
  512 PASS, O2 -6196/-2359116915/-60,12 stack losses; both
  Mixed Grid size/time losses eliminated. DI/Pair Access gain four
  additional stack losses. Os -124/-221338020/-36,zero losses.
- [x] V1742 expire cheap shifts at call boundary with originally live
  input. 256 O2 PASS,14 losses; two word-displacement regressions,
  no SF stack improvement. Rejected; not in V1744.
- [x] V1744 private index copy, destructive remainder with explicit
  clobber and earlyclobber result for native symbolic selector.
  256 O2 PASS,-5796 words/-2073409791 ticks/-74 stack vs V1718.
  DI/Pair Access losses eliminated, SF extra stack3->1 per ABI.
- [ ] V1744 eight remaining stack losses, mixed pair/mixed pair words/
  SF parameter +1, volatile pair +2, each native PDP6 both ABIs.
  Investigate destructive frame selector and remaining long-lived
  DF pair/parameter values; prove constraints, wrap and physical
  accesses; no policy waiver. Provisional O2 deficits
  141/256, Os 23/256 with measured V1740 Os.
  Full H/G and exact Os rebind pending. V1718 remains qualified
  reference; V1454 production unchanged.
  Evidence /home/theseus/tmp/gcc-o2-selector-v1621.ShJPiSoY/giv-pressure-v1746.json
  SHA256 eb7e1e95d802d3c903d3d39cddbeca1a8414a6a887133a1acb9364e110135694.

## V1730 - O2 modular scale and frame destination

- [x] V1710 symbolic origin/rematerialization/expiry at O2:256
  PASS,-6316 words/-2355005993 ticks/-72 stack,20 stack losses.
  V1712 GIV/scale combination:-6504/-2414566391/-108,8 stack
  losses and2 mixed-grid size/time losses. Both rejected.
- [x] V1715 isolate scale with shared decomposition and native
  profitability/cost model:256 PASS,-268/-47291929/-36,4 losses.
  V1718 fold dead product/transfer into final frame selector AC:
  256 O2 PASS,-280/-47527399/-36,zero absolute losses.
- [x] H1024 both DAS PASS,20 O2 objects changed,zero absolute
  losses vs V1693/V1454. G462 460 exact objects,2 short16
  improvements each -13/-66625/-4; replay both DAS/models PASS.
  V1723 modular32 PASS,612 products/run; V1727 SC parameter
  observer8 PASS,128 intervals/384 requests,exact H objects.
- [ ] V1718 private candidate, Os0/256,KCC0/814,O2 166/256.
  Resolve V1710/V1712 register pressure and GIV profitability,
  restore Os rank if broader O2 improvements introduce deficits.
  Native PDP6 O2 modular fixture did not reach new atomic RTL.
  Clean release/promotion open; V1454 production unchanged.
  Manifest PDP6-GCC-PHASE-H-O2-SCALE-FRAME-20261211-V1730.json
  SHA256 8456c2b31dbf7d385680969496f374dfc77464e9f80b68ea5d5cee3ba55bf4e4.

## V1709 - Os qualification and non-strict rank policy

- [x] V1693 H1024 both modes PASS,96 Os objects changed,zero
  absolute losses vs V1670 and V1454; -4320 words/-1723085008
  ticks/-272 stack nofold vs V1670. G462:460 exact objects,
  two short16 improvements replay PASS both DAS and models.
- [x] V1699 modular32 PASS,16 reached coefficients,612 products/run.
  V1700 symbolic32 PASS; V1708 dynamic frame one-past32 PASS.
  V1705 V202/V203 observer16 PASS,256 intervals/792 requests.
- [x] User accepts equal relative results. Os0/256,KCC0/814,
  O1 0/256,O2 168/256 actual deficits. Ties are optional
  optimization opportunities, not unresolved rank requirements.
  V1099/V1236 absolute gates unchanged. Policy V1709.
- [ ] Continue O2 actual deficits; broad V1666 eight stack losses,
  independent GIV profitability and register-pressure improvements.
  V1693 vs unqualified V1687 12 individual losses retained.
  Clean release and promotion pending; V1454 production unchanged.
  Manifest PDP6-GCC-PHASE-H-OS-SYMBOL-SCALE-20261211-V1709.json
  SHA256 9797703361de15658c040a9f3788d528a65b71110f8953e52f82c5a8bfdc4e02.

## V1695 - Os symbolic origin, lifetime and atomic modular scale

- [x] V1680 early explicit shift/add/sub expansion:256 Os PASS,
  +800 words/+67227086 ticks/-100 stack,28 losses. Breaks affine
  GIV recognition; rejected.
- [x] V1682 V923 recover immutable symbolic origins at Os:
  -4948 words/-2178716326 ticks/-204 stack,16 stack losses.
- [x] V1685 reuse V1658 frame address rematerialization at Os:
  -4988 words/-2189912762 ticks/-224 stack,4 stack losses.
- [x] V1687 reuse V1132 expiry for complete symbolic selector at Os:
  -4072 words/-1653254842 ticks/-240 stack,zero absolute loss
  vs V1670; DI roots rank restored,2 element-address deficits remain.
- [x] V1689 atomic MULT RTL for V1434-derived coefficient with final
  subtraction; preserves GIV recognition. 256 Os PASS,-576 words/
  -96603674 ticks/-68 stack,8 small size/time losses; V1691 direct
  destination is object exact to V1689, losses unchanged.
- [x] V1693 combine V1687 with atomic MULT:256 Os PASS,-4320 words/
  -1723085008 ticks/-272 stack,zero absolute loss vs V1670;
  provisional Os0/256,O2 168/256 (gap6051549284). Relative to
  unqualified V1687,12 individual size/time losses, recorded;
  aggregate -248 words/-69830166 ticks/-32 stack.
- [ ] V1693 private, qualify full H/G and modular product oracle,
  pointer/one-past and ordered-access checks; assess incremental
  losses against V1687. No policy waiver. Broad V1666 register
  branch still has8 stack losses. V1670 remains measured reference;
  V1454 production unchanged.
  Evidence /home/theseus/tmp/gcc-o2-selector-v1621.ShJPiSoY/os-symbol-scale-v1695.json
  SHA256 a35742f60a98d0379008f63939eb97b80b8853b1c6412d66317c0955d91a53e5.

## V1679 - direct frame-origin native9 selector

- [x] V1666 on V1658: reuse V923 virtual-frame proof and ADDI
  eliminated effective address; 116 focused PASS,-7990 words/
  -2760962125 ticks/-108 summed stack,8 individual stack losses.
  Parameter pair V196 losses eliminated; broad branch not qualified.
- [x] V1668 isolate frame lowering on V1631; 256 O2 PASS,
  -2816 words/-811474684 ticks/-14 stack,zero absolute loss.
- [x] V1670 enable Os;256 PASS,-1690 words/-699147382 ticks/-14
  stack. V1675 defined frame oracle32 PASS,9 new sequences/profile.
  H1024 both modes PASS,72 changes,-4506 words/-1510622066
  nofold ticks/-28 stack,zero absolute loss. G462 exact objects.
- [ ] V1670 private candidate; O2 154/256,KCC0/814. Os4/256
  relative deficits: native PDP6 DI roots +13, element address +8
  in each ABI. Restore Os rank without weakening absolute gates.
  One-past and ordered physical access evidence, clean release open.
  Broad V1666 residual eight stack losses remain separate.
  Manifest PDP6-GCC-PHASE-H-FRAME-NATIVE9-20261211-V1679.json
  SHA256 f258b4a1961e92674863716e6e96f30acb45a83d55552ad009f15d68cc49dbc7.

## V1664 - frame-address rematerialization and isolated GIV experiments

- [x] V1658 recognize existing REG_EQUIV for exact UNSPEC_ADDRESS
  of virtual frame/argument base in reload, retain local address mask
  and elimination-effects traversal. Do not accept physical SP.
  116 focused PASS,-7486 words/-2656113111 ticks/-100 summed stack
  vs V1631; stack losses22->10 vs V1654. Not qualified.
- [x] V1660 isolate identical single-use GIV rule on V1631.
  256 O2 PASS,-246 words/-148234179 ticks/-68 stack; two Base
  mixed-grid V194 losses +5 words/+1190030 ticks each. Not qualified.
- [x] V1662 isolate reload rematerialization on V1631.
  256 O2 object-exact, no metric changes; not promoted.
- [ ] Remaining V1658 stack losses: main in mixed pair V195,
  mixed pair words V195 and volatile pair V196; plain/qualified
  in param pair V196; roots in SF param V197. Examine loop-invariant
  selector and parameter lifetime, callee-saved AC allocation,
  and GIV profitability. No per-fixture exclusions or policy waiver.
  Full H/G, frame-offset/physical-access qualification still open.
  V1631 remains qualified reference; V1454 production unchanged.
  Evidence /home/theseus/tmp/gcc-o2-selector-v1621.ShJPiSoY/frame-rematerialization-v1664.json
  SHA256 7a9aeaef529f1a3e001004fe14ae0693d358a7f7f9dea69854c93398289c6c1f.

## V1656 - selector CSE and identical single-use GIV experiments

- [x] V1646 allow validated whole SET replacement of pure selector
  PARALLEL with disposable SCRATCH, using existing CSE equivalence.
  116 focused PASS; exact objects to V1642,20 stack losses.
- [x] V1648 intern selector SYMBOL_REF via get_identifier. CSE hashes
  XSTR identity, not text. Repeated complete pointer reuse now works.
  116 focused PASS,-7406 words/-2648428298 ticks/-76 summed stack,
  but22 absolute stack losses vs V1631. Not qualified.
- [x] V1650 isolate symbol/CSE correction on V1631;116 objects exact,
  zero metric deltas. No promotion or full qualification.
- [x] V1654 exact same-mode, same affine, replaceable register GIVs
  may combine even with a single use; existing legality checks retained.
  V1653 setup assertion corrected. V1654 merges duplicate index IVs
  and removes one SF spill, but later frame-address spill still exists.
  116 focused PASS,-7486 words/-2655966125 ticks/-88 summed stack,
  22 individual stack losses, maximum +2. Not qualified.
- [ ] Investigate remaining frame-address rematerialization and
  global/reload allocation, independently qualify GIV improvement.
  V1236 unchanged; no fixture-specific exclusions. Full H/G and new
  pointer/physical-access proof pending. V1631 remains reference.
  Evidence /home/theseus/tmp/gcc-o2-selector-v1621.ShJPiSoY/selector-cse-giv-v1656.json
  SHA256 c5fcf4299483fcb1c87016aca19f2d6957fee45d34e1123c749e10026edee4df.

## V1644 - register-origin selector experiments (not qualified)

- [x] V1640 extend atomic selector to proved register first slot,
  reuse V1622 table; 116 focused PASS, -5902 words/-1877943141
  ticks/-48 summed stack, but 28 absolute losses (stack +1..4).
- [x] V1642 recover materialized symbolic origins via V923;
  116 focused PASS, -6130 words/-1941279467 ticks/-92 summed
  stack, but 20 absolute losses (stack +1..2). Both rejected by V1236.
- [ ] Investigate duplicate atomic constructions, whole-pointer CSE
  and post-allocation liveness; do not broaden pointer proof or waive
  per-profile stack bounds. V1631/V1639 remains qualified reference.
  Full H/G and new pointer/physical-access proofs pending for extension.
  Evidence /home/theseus/tmp/gcc-o2-selector-v1621.ShJPiSoY/register-origin-v1644.json
  SHA256 7f56e56b46a31ef3b9ac5e6e9ae277beac80d940245c2f85d012f24cc38bfdd8.

## V1639 - atomic symbolic native9 selector

- [x] V1622 pure complete pointer RTL and earlyclobber scratch,
  exact symbolic first slot, four immutable selector words, no AC0.
  H1024 both modes PASS,32 O2 changes,-424 words/-256021216 ticks.
- [x] V1631 enable at Os,32 more changes,-116 words/-29214144 ticks.
  V1627/V1635 each32 guest PASS,2112 pointer checks. G462 exact
  objects in both modes, final assembly exact to V1622.
- [x] H1024 both modes PASS,64 changed,-540 words/-285235360 ticks
  vs V1609,zero absolute loss. Os0/256,KCC0/814,O2 156/256.
- [ ] Extend proven register first-slot lowering; preserve V1236
  and measure extra table accesses. V1631 private candidate,
  cumulative -2206 words vs V1454. Clean release/promotion open.
  Manifest PDP6-GCC-PHASE-H-SYMBOLIC-SELECTOR-20261211-V1639.json
  SHA256 f5a6fd71410ff34d0821571c973a1ae6608309808576dc84b8527329fee0c771.

## V1620 - O2 symbolic native9 word coordinate

- [x] V1601/V1603 no-carry, V1605 arithmetic P-field, V1607 selector
  table: semantically PASS but rejected for individual stack losses
  (8/8/24/22 of116). V1607 -7318 words/-2822794331 ticks/-82 summed
  stack does not excuse the losses. Investigate register lifetime/spills.
- [x] V1609 isolate exact symbolic first native9 slot word sum at O2;
  MOVEI instead of ADD POINT, HRLI and residual carry unchanged.
- [x] V1615 relocated pointer oracle32 PASS,2112 checks. Correct V1614
  invalid octal block directive. V202 base71 O2 assembly exact.
- [x] H1024 both DAS modes PASS,32 O2 changes,-52 words/-124863926
  ticks/0 stack,zero losses. G462 exact assembly and dual-DAS binding.
- [ ] V1609 private candidate, cumulative -1666 words vs V1454.
  O2 164/256 actual, aggregate gap4580742534 (was4705375814).
  Os0/256,KCC0/814. Continue packed pair/DI residual allocation.
  Clean release and promotion open.
  Manifest PDP6-GCC-PHASE-H-O2-SYMBOLIC-NATIVE9-20261211-V1620.json
  SHA256 46b4dc5935953a003f4e07591ab91359037a6243a8630fce2c53a1c1bb4da89d.

## V1599 - O2 active; expanded KCC audit deferred

- [ ] Active: O2 runtime ranks vs V1587. 164/256 actual deficits
  (158 Os,6 O1),12 ties,80 strict wins,42 test families.
  Aggregate diagnostic gap 4705375814 AAP ticks; not a workload weight.
  First inspect shared packed pair access v198, DI v199, mixed pair
  words v195 and volatile pair v196 (3518077692 ticks combined).
  Relative hotspots: mixed stride v193 +47.65%, param array v189
  +27.28%, SF param v197 +9.30%, unaligned complex +9.15%.
  Existing V1236 gates: no absolute size/stack/time regression,
  correctness and physical access mandatory; no weakening Os.
- [ ] Clean release and promotion V1587 or later qualified candidate.
- [ ] Deferred KCC audit (all814 label pairs;30 ties,76 near misses,
  708 larger GCC wins). Local instruction patterns are triage only.
  Whole program O1/O2/Os smaller/faster than KCC 80/80 each;
  compatibility equivalence pending; stack deficits17/15/10.
  - [ ] Packed record pointer reuse and packed16 neighbor-bit preservation (change v48d; V1290/V1527).
  - [ ] Stack and temporary lifetime; 17 O1,15 O2,10 Os KCC stack deficits, especially mixed stride/byte and addressed arguments.
  - [ ] Redundant narrow truncations before modular operations; V1262 baseline.
  - [ ] Native byte-pointer induction variables; preserve typed wrap, access order and volatile contract.
  - [ ] Crossword loads; examine V1529/V1535 bounded lvalue approach without widening accesses.
  - [ ] Loop terminal AOJ/SOJ and countdown; prove range and live index use.
  - [ ] Constant multiplication and record scale; V1434 modular low product, no blanket V1179 cost change.
  - [ ] Wide reconstruction and pair allocation; preserve native71 repeated sign and raw72 semantics.
  - [ ] Common DIV quotient/remainder, especially v203 insert; prove operands/liveness, reuse V1387/V1393.
  - [ ] Boolean return register coalescing.
  - [ ] Terminal CFG optimization and poison_v60l loop address.
  - [ ] Stack address and argument copies; separate ABI-required slots from unnecessary spills.
  Evidence: /home/theseus/tmp/gcc-os-scalar-v1586.7QtropMF/backlog-o2-v1599.json
  SHA256 22c2ad25f1bcfeea62ddc63b5b48b7bfac3e4fdcf87ea0611b163fb3fa7fcaf9.

## V1598 - Os deferred native18 scalar selector; all actual Os deficits closed

- [x] V1587 extend V1231 deferred selector to native18 scalar dynamic
  indices at Os; reuse typed adjustment and residual wrap carrier.
- [x] V1593 defined C64 PASS; V1592 test literal error corrected.
  V1594 synthetic pointer64 PASS,30720 checks, exact accessor sources.
- [x] H1024 both modes PASS,12 changed,-64 words/-7098980 ticks/0 stack
  vs V1576,zero losses. G462 exact assembly, V1596 rebinds both DAS modes.
- [x] Os0/256 actual (28 equal),KCC0/814. O2 164/256 actual from160
  because Os improves, no absolute loss. O1 zero.
- [ ] V1587 private candidate,cumulative -1614 words vs V1454.
  Clean release and promotion open.
  Manifest PDP6-GCC-PHASE-H-OS-SCALAR-SELECTOR-20261211-V1598.json
  SHA256 c4abbafb3a96d4eb3e3e947cb952d48a947809b73745f80557f61e159ec7f061.

## V1585 - KCC narrow remainder; all 26 deficits closed

- [x] V1572 compact O1 pair and V1574 unmasked coordinate rejected
  for absolute size/stack/time losses. V1576 keep only DIV remainder
  subreg for proved narrow coordinate at O1; visible CFG retained.
- [x] V1581 existing wrap oracle32 PASS,23040 checks,16 exact H sources.
- [x] H1024 both modes PASS,4 changed,-28 words/-715400 ticks/0 stack
  vs V1560,zero losses. G462 exact text, V1582 rebinds both DAS modes.
- [x] KCC0/814,784 GCC shorter,30 equal; all 26 deficits closed.
  Local static instruction comparison, shared KCC helpers excluded.
- [ ] V1576 private candidate,cumulative -1550 words vs V1454.
  Os4/256,O2 160/256 remain; clean release/promotion open.
  Manifest PDP6-GCC-PHASE-H-KCC-NARROW-REMAINDER-20261211-V1585.json
  SHA256 9f21c28bd55d59eda784762055fa0204c91a45a7308b4da52cb20fdb9beb8be8.

## V1570 - KCC modular call comparison

- [x] V1560 full unsigned word branch EQ/NE: compare disposable
  call result plus/minus local operand against immediate constant.
  No signed/ordering or addressable/volatile operand rewrite.
- [x] V1562 boundary controls64 PASS, EQ/NE/order/call counts.
- [x] H1024 both modes PASS,12 changed,-24 words/-354244 ticks/
  0 stack vs V1549,zero loss. G462 exact text, V1569 rebinds
  previous dual-DAS evidence.
- [ ] V1560 private candidate,cumulative -1522 words vs V1454.
  KCC2/814 from4,bitfield displacement main63->61 vs62.
  Only at_uchar6 (base and PDP6) remains. Os4/256,O2 160/256.
  Clean release/promotion open.
  Manifest PDP6-GCC-PHASE-H-KCC-MODULAR-CALL-COMPARE-20261211-V1570.json
  SHA256 f9eaf4ab645a2db6c87fc4c21aa484cea3f06c53f43ac0d428f564d8e62b2cd3.

## V1558 - KCC typed residual CSE

- [x] V1546 use existing CSE constants for canonical symbolic native9
  V1134 residual1..3; existing ADJBP fold, typed wrap unchanged.
- [x] V1549 initial O1 CFG proof: unique constant SET, no other actual
  modification, dominance/order. No global CSE or raw pointer waiver.
  V1554 branch/call/mutable pointer controls64 PASS both compilers.
- [x] H1024 both DAS modes PASS,36 changed,-442 words/-2137424 ticks/
  0 stack vs V1535,zero loss. G462 both objects exact,130 text-only.
- [ ] V1549 private candidate,cumulative -1498 words vs V1454.
  KCC4/814 from6,main mixed align265->245 vs263. Remaining
  bitfield displacement main and at_uchar6,2 profiles each.
  Os4/256,O2 160/256. Clean release/promotion open.
  Manifest PDP6-GCC-PHASE-H-KCC-TYPED-RESIDUAL-CSE-20261211-V1558.json
  SHA256 4ca7179e220da0a3d0536e366e636e5b93cab55192f1e05a239092293a215b99.

## V1544 - KCC crossword common final store

- [x] V1529 bounded constant native9 lvalue IBP, no raw wrap change.
  V1531 register-copy trial neutral; V1533 LSHC pair rejected on
  absolute stack/size/time losses. V1535 common final MOVEM
  preserves first read/write then second read/write, aligned one write.
- [x] V1540 unchanged V202 observer,24 model runs,5184 intervals,
  17496 exact ordered requests,144 accessor body matches. Both
  incoming ABIs/arch,all four byte origins,three offsets,nine values.
- [x] H1024 both DAS modes pass,36 changed vs V1516,
  -496 words/-28701060 or -28692860 ticks/0 stack,zero losses.
  G462 all object identical in both DAS modes,130 text-only.
- [ ] V1535 private candidate,cumulative -1056 words vs V1454.
  KCC6/814 from18,all twelve crossword deficits closed without
  adopting original V1291 experiment. Remaining mixed align main,
  bitfield displacement main,at_uchar6 (two profiles each).
  Os4/256,O2 160/256. Clean release/promotion open.
  Manifest PDP6-GCC-PHASE-H-KCC-CROSSWORD-COMMON-STORE-20261211-V1544.json
  SHA256 249fcc1cd9f3f2c29a57fff47c44305e4ebe884fb0bfd968044a7b4f80b4d808.

## V1527 - KCC native record lvalue and embedded origin fix

- [x] V1504/V1506 rejected despite matrix success: nominal alignment
  does not prove a packed embedded pointer has zero byte origin.
- [x] V1516 preserves native P/S, word displacement then residual IBP
  for defined nonvolatile lvalues; correct direct member lowering
  through typed address builder (including volatile/O0).
- [x] V1522 old32 FAIL fail_id6/new32 PASS, both incoming halfword
  origins, negative indices/one-past, volatile and neighbor values.
  V1526 existing domain64 PASS. Existing V1236 policy unchanged.
- [x] H1024 both DAS modes pass,12 changed vs V1495,
  -144 words/-1055176 ticks/0 stack,zero absolute loss.
  G462 exact text, V1524 rebinds both DAS objects.
- [ ] V1516 private candidate, cumulative -560 words vs V1454.
  KCC18/814 from26, Os4/256, O2 160/256. Remaining 12 crossword
  stores,2 mixed align,2 bitfield displacement,2 at_uchar6.
  Preserve physical access contract; clean release/promotion open.
  Manifest PDP6-GCC-PHASE-H-KCC-NATIVE-RECORD-LVALUE-20261211-V1527.json
  SHA256 91fd8b3b184c7a0e116aba1e0e78377353e576ef4f0717983ebdbe3d47f08c6a.

## V1502 - Os native selector indexed loads

- [x] V1495 use V1171 indexed shifts with negated P directly for
  nonvolatile native byte-aligned full-word loads; avoid holding
  bias27 across calls. Preserve address and crossing read guard.
- [x] H1024 both DAS modes pass,28 changed vs V1486,
  -124 words/-34187768 or -34208168 ticks/-4 stack, zero losses.
  G462 exact text, V1501 rebinds both DAS objects.
- [ ] V1495 private candidate, cumulative -416 words vs V1454.
  Actual Os4/256 (strict32), O2 160/256 (strict172), KCC26/814.
  Last actual Os deficit dynamic scalar member4x1. V1291 stores
  remain open. Clean release and promotion open; V1454 unchanged.
  Manifest PDP6-GCC-PHASE-H-OS-SELECTOR-LOAD-20261211-V1502.json
  SHA256 644a300a5a90479b829a901e8d8125b93baf8e56d976df710e76b7ffdf3256d0.

## V1493 - Os terminal chain CFG rotation

- [x] RH18 dispatch redundant JRST diagnosed with reorder option.
  V1486 uses local terminal-pair rotation with existing CFG layout,
  no broken fallthrough edges; no global speed-oriented reordering.
  Normal cleanup removes jump; excludes EH/abnormal/table jumps.
- [x] H1024 both DAS modes pass,24 changed vs V1476,
  -104 words/-1544618 ticks/0 stack, zero absolute losses.
  G462 exact text, V1492 rebinds both DAS objects.
- [ ] V1486 private candidate, cumulative -292 words vs V1454.
  Actual Os8/256 (strict36), O2 160/256 (strict172), KCC26/814.
  Next unaligned complex and dynamic scalar; V1291 still open.
  Clean release and promotion open; production V1454 unchanged.
  Manifest PDP6-GCC-PHASE-H-OS-TERMINAL-CHAIN-20261211-V1493.json
  SHA256 fbcf73e00dd08579952e99b335efea2420a235189ae25fcc928e8d8d3c2464d2.

## V1484 - Os direct halfword reconstruction

- [x] V1472 broad reg/mem join rejected (8 focused absolute losses);
  V1474 direct memory only misses identifier (forced addresses).
- [x] V1476 retains validated direct static addresses for the exact
  nonvolatile halfword crossing; two-word HRLZ/HLR RTL, reuse
  physical slice builder. No volatile/extended/reg-source change.
- [x] H1024 both DAS modes all pass,12 changed vs V1463,
  -52 words/-678856 or -674856 ticks/0 stack,zero absolute loss.
  G462 460 object exact/2 paired PASS, both DAS modes identical
  on changed objects, -2 words/-9222 ticks/0 stack.
- [ ] V1476 private candidate, cumulative -188 words vs V1454.
  Actual Os10/256 (strict38),O2 160/256 (strict172; faster Os,
  unchanged O2),KCC26/814. Next RH18, unaligned complex,
  dynamic scalar member; V1291 crossword largest KCC group.
  Clean release and promotion open; production V1454 unchanged.
  Manifest PDP6-GCC-PHASE-H-OS-HALFWORD-JOIN-20261211-V1484.json
  SHA256 5b2dce08ee5545c4431faa53576d8e2f5643a838a78386c9e3980ddd013bcddf.

## V1470 - Os redundant bitfield insert masks

- [x] V1455 production census KCC26/814,Os18/256,O2 156/256;
  strict Os46/O2 168 including ties, O1 zero.
- [x] V1463 remove dead redundant AND/copy before SI/BLK insert;
  preserve field/MEM, exclude side-effecting addresses, fixed temp
  and AC0 source. Shared predicate, local optimized Type166 Os.
- [x] H1024 both DAS modes 1016 exact/8 changed PASS or reused,
  -136 words/-5921940 ticks/0 stack, zero absolute losses.
  G462 452 exact text/8 object exact/2 paired PASS, both DAS
  modes identical on changed objects, -16 words/-451200 ticks/
  0 stack. V1467 1280 marked stores/3456 ordered requests,160
  exact setter bodies PASS. V1462 baseline binding corrected
  using V1454 postinstall object evidence.
- [ ] V1463 private candidate; production V1454 unchanged.
  Actual Os14/256 (strict42),O2 156/256,KCC26/814. Next largest
  Os deficit packed union identifier; V1291 crossword remains
  the largest KCC group. Clean release gates still open.
  Manifest PDP6-GCC-PHASE-H-OS-INSERT-MASK-20261211-V1470.json
  SHA256 ef559d1875d1bb51429422d5f41bb3ab0e057b9f478775c1c7fe8272475ea9f6.

## V1454 - Production regression consolidation

- [x] V1434 rebuilt from clean source with regular autotools regeneration
  as V1443. H1024 and G462 identical to qualified candidate.
- [x] H1024 no-fold: 248 exact/776 reused, -22275 words,
  -51761385013 ticks/-654 summed stack vs V1038. Legacy DAS:
  248 exact/776 fresh PASS, -22215 words/-51652520716 ticks/-654
  stack. Zero absolute losses in both H matrices. G462 legacy audit
  220 changed/242 unchanged; all 430 nonresidual cross-mode objects
  identical in each respective compiler; 32 residual pairs replayed
  PASS, -772 words/-6286481 ticks/0 stack, zero losses.
- [x] Record-domain 64 model runs PASS (32 per compiler), including
  member addresses, valid negative indices and one-past pointers.
  Existing V1236 policy: bounded DAIMOS VM extent, no universal
  proof for arbitrary freestanding placement; V1230 diagnostic retained.
- [x] stdio 78 links/156 runs PASS; 80 boundary cells (16 exact,
  64 fresh PASS), 1984 marked intervals/2840 physical requests PASS.
- [x] Installed clean cc1 only; original runtime/DAS hashes preserved.
  All 776 changed H cells recompiled postinstall, exact with both
  assemblers; installed freestanding audit PASS. Nine source files
  applied, verified; V1038 compiler/source backups retained.
  One formatting-only blank line at MD EOF recorded. No commit/push.
- [ ] Next: fresh KCC and Os rank census against V1454; optimize actual
  losses, not historical counts. V1291 not implemented; broad early
  cost tuning deferred. Existing bounded scope, no all-CPU claim.
  Manifest PDP6-GCC-PHASE-H-PRODUCTION-20261211-V1454.json
  SHA256 ab2ae469bedfffb22c1576e8fa4b02005df228a7151377613a360bb2628eac92.

## V1440 - V1179 multiplication cost follow-up

- [x] V1427 and V1430 rejected: H1024 all functional PASS but
  respectively 2 and 6 absolute losses; V1427 also 3 G size losses.
- [x] V1434 postreload modular MUL/canonicalize selection for positive
  (2^a+1)*2^b, exact adjacent ACs, high product dead, fallback local
  Type166 optimized path. 3/4 words, unchanged allocator/native price.
  H1024 248 exact/740 reused/36 fresh PASS,60 changed vs V1418,
  -272 words/-75141566 ticks/0 stack,zero absolute losses vs V1418
  and V1038. G462 332 text exact/130 object exact,zero changed objects.
  V1438 64 model runs,459 checks each PASS; V1439 24 paired cells,
  2688 marked stores/8064 physical requests PASS,24 exact put_h bodies
  modulo labels. Broad V1179 ADD repricing not adopted; its rejected
  regressions do not enter candidate. General cost tuning deferred.
- [ ] V1434 private candidate,-22275 H words vs V1038. V1291 not
  implemented, valid-domain proof and clean/legacy release gates open.
  Manifest PDP6-GCC-PHASE-H-MODULAR-MUL-LOW-20261211-V1440.json
  SHA256 39f5f2af4887f479398a240b998ab09a61cf4f79736ee51cfefa83bc6fe5bfba.

## V1426 - General complete-pair liveness and signed DIV

- [x] V1406 full read/write DI for signed DIV on V1395 flow:
  H1024 functional PASS,8 losses; G462 14 paired PASS,4 losses.
  V1412 constant SI-input pattern removes high-word reload but
  initial typed-adjustment copy remains; H1024 8/G462 2 losses.
  Reject both.
- [x] V1418 passes original SI dividend from local Type166
  expand_adjust_byte_pointer_size to V1412 constant pattern.
  Copy only on paths requiring it, including compact floor pair.
  V1395 general simultaneous full-word pair accounting retained.
  H1024 248 exact/764 reused/12 fresh PASS;28 changed vs V1401,
  -512 words/-10117728 ticks/-140 stack,zero absolute losses.
  G462 332 text exact/116 text-only/14 actual changes; all14
  paired PASS,-124 words/-2031114 ticks/-24 stack,zero losses.
  All four former short16 losses resolved; both O0 controls improve.
  Signed/unsigned 64 model runs each PASS (62/121 vectors);
  V1425 32 model runs,23040 narrow pointer checks PASS.
- [x] General two-full-word-pseudo SET liveness correction qualified
  for H1024/G462; no extension to partial or conditional writes.
- [ ] V1418 private candidate,-22003 summed H words vs V1038.
  No rank census; V1179, V1291, valid-domain proof and clean/
  legacy production gates open. Production unchanged.
  Manifest PDP6-GCC-PHASE-H-GENERAL-PAIR-LIVENESS-20261211-V1426.json
  SHA256 bf547be21ab6dc6d85961436bce2fb52c4c276d986c53e8f79bcfa4531c48290.

## V1405 - Regression-first release preparation

- [x] V1395 complete-pair flow counts both explicit stores without
  inventing input liveness. H1024 248 exact/760 reused/16 fresh PASS;
  -104 words/-1494084 ticks/-96 stack vs V1388, no H losses. G462
  450 exact assemblies/12 changed objects; all12 paired PASS. Four
  short16 movement losses: O2 base/pdp6 +1 word/+65 ticks each,
  Os base/pdp6 -1 word/+20 ticks each. Reject. Signed DIV SI/DI
  matching reload creates additional pair copies; do not restore
  fake references. General liveness remains open.
- [x] V1396 broad ADD expansion price rebase H1024 functional PASS;
  six absolute losses (mixed grid, parameter pair, union root;
  base O2 both ABIs). Reject; V1179 cost correction remains open.
- [x] V1401 independent CSE trunc-compare feature guard; clean
  compiler rebuild and private package install PASS. H1024 all
  objects and G462 all assemblies identical to V1388. Zero H
  absolute losses vs V1038. Reconstructed full source patch
  applies cleanly to current source HEAD; historical patch defects
  resolved using archived source snapshots.
- [ ] V1401 private release candidate, production V1038 unchanged.
  Remaining correctness/absolute regression work, V1291, valid-domain
  proof and legacy/production gates open. User priority: regressions
  and corrections first, then production, then KCC and Os. Relative
  rank tuning deferred. Existing Policy applies without waivers.
  Manifest PDP6-GCC-PHASE-H-REGRESSION-RELEASE-20261211-V1405.json
  SHA256 5cba49a290e2d2e23833f2c3877a417f13e9644768086fb5a160b88342db47b8.

## V1393 - Constant unsigned DIV pair qualification

- [x] V1388 extends complete UDIV/UMOD pair flow proof to
  constant divisor, adds positive-constant read/write DI pattern
  and guarded preallocation split. O1 q36 8->5,r36 8->6,qr36 9->8.
- [x] H1024 248 exact/608 reused/168 fresh PASS;224 changed
  vs V1378,-484 words/-39171086396 ticks/-248 stack summed,
  zero absolute losses. All32 prior V1369 H loss profiles improve.
  G462 332 exact text/126 changed text object-identical/4
  changed objects;all4 paired PASS,-16 words/-11313848 ticks/
  -8 stack,zero new losses. V1387 placement case unchanged
  assembly/object, prior classification inherited. V1391 64
  guest runs PASS,121 pairs/run,constant36/literal pairs both
  result orders.
- [ ] V1388 private candidate,-21491 summed words vs V1038.
  KCC28/814,Os18/256,O2 156/256. General non-DIV flow analysis,
  cost requalification, V1291,V1179,CSE guard,valid-domain proof
  and production/legacy gates open. Production unchanged.
  Manifest PDP6-GCC-PHASE-H-CONSTANT-DIV-PAIR-20261211-V1393.json
  SHA256 2867ce89a835ebd6acd8fda5afd39302ac594e653672c408c2f01069debdc3db.

## V1387 - Variable unsigned DIV pair qualification

- [x] V1378 restrict complete-pair flow proof to UDIV/UMOD with
  same inputs and register divisor; V1362 read/write pair MD.
  Generic flow and constant divisor analysis unchanged. H1024
  304 exact/704 reused/16 fresh PASS,-476 words/-2401668 ticks/
  -128 stack summed,zero losses. All32 V1369 H losses absent.
- [x] G462 300 exact/122 changed text object-identical/40 actual
  changed objects; all40 paired PASS,-316 words/-2339806 ticks/
  -8 stack. One natural +1803 tick loss, residual-72-base-O2.
  V1384 map restore -5096 vs old,+6899 natural placement effect;
  V1386 exact body 19/7 repeated1,33,65,one fewer instruction
  and5096 fewer ticks/call-plus-control, fixed entry/caller,
  both models PASS. Classified under V1236, no production pad.
  V1381 64 guest runs PASS,110 pairs/run. V1385 assertion fixed.
- [ ] V1378 private candidate,-21007 summed words vs V1038.
  KCC28/814,Os18/256,O2 156/256 (rank +4,not absolute loss).
  General flow/accounting and constant DIV regressions still
  open; cost requalification, V1291,V1179,CSE guard,valid-domain
  proof and release gates open. Production unchanged.
  Manifest PDP6-GCC-PHASE-H-VARIABLE-DIV-PAIR-20261211-V1387.json
  SHA256 1b942e8fba0419f61c06515c305b4b4ed67e56fb07620309918c732289fda220.

## V1377 - Combined complete pair liveness and read/write DIV

- [x] V1369 exact V1330 flow + V1362 MD. uqr O1 has neither
  second reload pair nor initial redundant SETZ. H1024 248 exact/
  760 reused/16 fresh PASS;240 changed vs V1318,-1008 words/
  -34290702600 ticks/-472 stack,32 absolute losses. All32 objects
  exact to V1330; only16 bitfield objects differ from V1330,
  all improve vs V1318 (-580 words/-3895752 ticks/-224 stack).
- [x] G462 300 exact text/106 changed text identical objects/
  56 changed objects,56 paired PASS,-332 words/-13653484 ticks/
  -16 stack,5 absolute losses (4 movement,1 residual). V1375
  four fail_id harness errors corrected by V1376 semantic_fail_id.
  V1372/V1373 128 guest runs PASS. No acceptance.
- [ ] V1318 remains private candidate. Investigate V1330 shared
  liveness effects, especially actual allocation changes in
  packed-transactions-v202 and short16-pointer-scaling-v18;
  distinguish true timing losses from proven placement effects
  with existing policy. No further DIV template change needed
  until those are explained. Cost, V1291, V1179, CSE guard,
  valid-domain proof and release gates open.
  Manifest PDP6-GCC-PHASE-H-COMBINED-PAIR-20261211-V1377.json
  SHA256 7c658c840ad66eca4df670226cf0b46ab515a7c8a69a8c8b942a6da95059ca87.

## V1368 - Local hard preference and reload pair diagnostics

- [x] V1358 hard preference base/containment/quantity offsets,
  H1024 308 exact/716 reused,all1024 objects identical; G462
  all462 assemblies identical. No measured improvement; do not
  retain. Pseudo coalescing and quantity rebase still open.
- [x] V1351 RTL local assigns same pair as V1318 (AC4/5), but
  SI->DI matching reload creates AC6/7. V1361 read/write DI
  pattern shadowed by general recognizer; V1362 specific first,
  second reload pair gone in uqr O1. Still second AC SETZ.
- [x] V1362 H1024 304 exact/708 reused/12 fresh PASS;16 changed
  vs V1318,-176 words/+732828 ticks/0 stack,16 absolute losses.
  G462 300 exact text/122 changed text object-identical/40
  actual objects; all40 paired programs PASS,-256 words/
  -1547995 ticks/-8 stack summed,12 absolute losses. All8
  divisor-one-v59x improve14 words,192744 or193464 ticks,1 stack.
  V1365 64 guest runs PASS,110 pairs/run. Reject as-is.
- [ ] V1318 remains private candidate. Investigate remaining
  real uses and fake high-word initialization with V1362; V1330
  not combined. Cost, general coalescing, V1291, V1179, CSE guard,
  valid-domain proof and release gates open. No policy waiver.
  Manifest PDP6-GCC-PHASE-H-LOCAL-PREFERENCE-RELOAD-PAIR-20261211-V1368.json
  SHA256 1b4888ca8626ee5d8811d66c6b1bf8f005017cc4b0ae971cb156d01e3e502b8e.

## V1357 - Tied unsigned DIV diagnostics

- [x] V1346 tied19/untied21-word alternatives, reload chooses
  untied in focused probe. V1347 preallocation split activates
  tied pair but three relative offsets used decimal instead of
  octal:12 H1024 failures,24 model failures. V1351 fixes offsets,
  verifies seven targets; V1352 64 guest runs PASS,110 pairs/run.
- [x] V1351 H1024 304 exact/708 reused/12 fresh PASS;16 changed
  vs V1318,-204 words/+300268 ticks/0 stack,16 absolute losses.
  G462 422 exact/40 changed; V1355/V1356 all40 paired programs
  PASS,-136 words/+1803282 ticks/+8 stack,30 absolute losses.
  Reject; output copies shift rather than disappear. V1330 not
  combined. Old conservative unsigned cost unchanged.
- [ ] V1318 remains private candidate. Investigate actual output
  pair lifetime/coalescing before further tied patterns, correct
  flow bookkeeping, V1291, V1179, CSE guard, valid-domain proof
  and release gates. No policy waiver.
  Manifest PDP6-GCC-PHASE-H-UNSIGNED-TIED-DIAGNOSTIC-20261211-V1357.json
  SHA256 eba4259237dc1a9be75342a0305fd6e162beda6613046bbec3c99202f2e4d40b.

## V1345 - Complete pair liveness and scratch-free unsigned DIV diagnostics

- [x] V1330 complete simultaneous two-word pseudo SETs in flow.c,
  explicit sources retained, no MD change. H1024 248 exact/536
  reused/240 fresh PASS,-684 words/-34290308620 ticks/-472 stack
  summed,32 absolute timing losses. G462 406 exact/56 changed;
  all56 program pairs PASS,-12 words/-11472680 ticks/-8 stack,
  20 absolute losses. V1333/V1334 128 guest runs PASS. Reject.
- [x] V1339 independent V1318 scratch-free general unsigned DIV:
  signed-partition high-bit compare,24->21 words, no scratch AC.
  H1024 304 exact/704 reused/16 fresh PASS,-188 words/+18188
  ticks/0 stack,8 timing losses. G462 422 exact/40 changed,
  all40 program pairs PASS,-208 words/-1513754 ticks/-8 stack,
  18 timing losses. V1342 64 guest runs PASS. Reject as-is.
- [ ] V1318 remains private candidate. Investigate scratch-free
  tied dividend/result pair and combined effect with V1330;
  preserve real dependencies and correct pair bookkeeping,
  then rerun cost and allocation checks. No placement waiver:
  V1339 O2 additional MOVEI, other losses not classified.
  V1330/V1339 not combined. V1291, V1179, CSE guard,
  valid-domain proof and release gates remain open.
  Manifest PDP6-GCC-PHASE-H-FLOW-PAIR-UNSIGNED-COMPARE-20261211-V1345.json
  SHA256 7e2852cbd2ec6e35e9080cb5488985cd05f6479736b0623db79218dea6d3d4ab.

## V1329 - Unsigned pair and redundant subreg initialization diagnostics

- [x] V1318 already shares unsigned DIV/MOD at O1/O2/Os, both
  result orders. V1323 opaque full physical pair removes SETZB
  but changes allocation. V1326 64 guest runs PASS,110 pairs/run.
- [x] H1024 308 exact/704 reused/12 fresh PASS,-168 words,
  -1856868 ticks,-96 stack words summed,zero losses. G462 154
  changed texts,122 identical objects,32 changed objects. V1327/
  V1328 all32 paired programs PASS,+16 words/+105727 ticks/0
  stack summed,16 absolute losses; reject V1323.
- [ ] V1318 remains private candidate. Root: flow.c marks each
  multiword pseudo SUBREG destination as a use and inserts SETZB
  in initialize_uninitialized_subregs. Prove simultaneous full
  word coverage in PARALLEL, retain real source dependencies,
  correct liveness rather than changing opaque pair representation.
  Manifest PDP6-GCC-PHASE-H-UNSIGNED-PAIR-DIAGNOSTIC-20261211-V1329.json
  SHA256 dc41bd9c1fe740c0cea4f2354b066191142099a5d326ef53a733111bd3d2d610.

## V1322 - Signed DIV sharing with preallocation split

- [x] V1317 restore destructive dividend copy at existing split
  pass after CSE; V1318 guard against divisor overlap, no new
  pseudos. Six focused assembly outputs match V1317.
- [x] H1024 308 exact/704 reused/12 fresh PASS,-12 words/
  -55920 ticks/0 stack,zero absolute regressions. All four prior
  O2 losses gone. G462 276 byte-identical objects and186 exact
  assembly texts;8 comment-only differences included in objects.
  V1321 64 guest runs PASS,62 pairs/run;12 optimized profiles
  qr single DIV, O0 unchanged. qr O1 24->11, qr5 18->8.
- [ ] V1318 private candidate,-20531 summed words vs V1038.
  KCC28/814,Os22/256,O2 152/256. General DIV allocation and
  unsigned sharing, V1291, V1179, CSE guard/integration,
  valid-domain proof and clean/legacy release gates open.
  Manifest PDP6-GCC-PHASE-H-SIGNED-DIV-SPLIT-20261211-V1322.json
  SHA256 fcdffe78adbf38278f86fb2a774ed81801232eecc063a4d236b136b19136e8c5.

## V1316 - Signed DIV allocation diagnostics

- [x] V1310 original dividend visible to CSE, qr 24->11 and
  qr5 18->8 O1 instructions; one DIV instead of two. V1313
  64 guest runs PASS,62 input pairs per run. H1024 all PASS,
  -28 words/-319572 ticks/0 stack,4 absolute O2 regressions
  in bitfield-cast-promotion-v1; do not retain. G462 8 changed,
  not guest-qualified.
- [x] V1314 alternative constraints: assembly-only, redundant
  SETZB from partial DI writes. No qualification. V1315 full-pair
  proposal blocked before build, not implemented.
- [ ] V1304 remains qualified candidate. General DIV allocation
  and duplicate division repair remain open; examine full-pair
  definition and cost/alloc consequences without policy waiver.
  Manifest PDP6-GCC-PHASE-H-SIGNED-DIV-ALLOCATION-20261211-V1316.json
  SHA256 aedf24cac2b19f01a540f1c83e348471f97d23a0f12841afea5bba949731bbff.

## V1308 - Preserve known narrow word coordinate before DIV

- [x] V1304 captures existing proven narrow P/S before DIV
  control-flow expansion. Keep only Y through quotient addition,
  restore LH with HRLI. Existing no-carry/carry-repair guard and
  floor DIV policy unchanged. No new runtime helper or ABI change.
- [x] H1024 320 exact/692 reused/12 fresh PASS,-100 words,
  -1311236 ticks,0 stack,zero absolute regression. G462 exact.
  V1307 32 guest runs,23040 pointer checks PASS,16 exact bodies.
- [ ] V1304 private candidate,-20519 words vs V1038. KCC28/814,
  Os22/256,O2 152/256. O1 at_char7 18->17,at_char8 12->10,
  at_uchar6 19->18. KCC15 includes call to shared %ADJBPH,
  not its body. General DIV allocation, V1291 crossword,
  V1179, CSE guard, valid-domain proof and release gates open.
  Manifest PDP6-GCC-PHASE-H-NARROW-COORDINATE-20261211-V1308.json
  SHA256 1d59546c4d612a132f2c0b9659e62b042455df50e8046879fe864c8570b361d9.

## V1303 - Short signed-interval branches

- [x] V1292 independent of blocked/unimplemented V1291. For
  optimized local Type166 register inside interval with endpoint
  zero, use CAIGE/CAMGE + JUMPGE or CAML + JUMPL, two instead of
  four words. Shared length selector; MEM/boolean paths unchanged.
- [x] H1024 320 exact/116 reused/588 fresh PASS,-9184 words,
  -5659786960 ticks,0 stack,zero absolute regression.
- [x] G462 276 exact,186 TUs with330 exact branch substitutions.
  V1295/V1296/V1297 existing range oracle 358 model runs,
  1647 boundary vectors per model PASS. 174 paired full programs
  PASS V1299/V1302,-660 words/-162829745 ticks/0 stack separately.
  Correct historical assembler/startup/model binding and archive
  list mutation; current SIMH FP differences not requalified.
- [ ] V1292 private candidate, -20419 summed resident words vs V1038.
  KCC28/814 (6 recovered),Os22/256,O2 152/256. v59x main 67->63
  (KCC62). V1291 crossword coordinate experiment still blocked,
  other crossing/at_uchar6 residuals open. Separate CSE guard,
  DIV allocation, V1179, valid-domain proof and release gates open.
  Manifest PDP6-GCC-PHASE-H-RANGE-SIGN-JUMP-20261211-V1303.json
  SHA256 9ac6d9f3aeb6a9917abe2fe1604bb7a9efb83534f761f1cd91b556f664ed4441.

## V1290 - Reuse normalized packed16 load values

- [x] V1283 explicit AND still masks; V1284 direct SI load still
  comparison-normalized; V1285 partial mask elimination/relocation.
  Assembly-only experiments, not retained.
- [x] V1286 shared exact unsigned packed16 load helper for widening
  and compare operands. Retains proven SI value; no extra masks,
  no memory widening or duplicate evaluation, fallback unchanged.
- [x] H1024 12 fresh changed PASS,-40 words/-750780 ticks/0 stack,
  zero absolute regression. G462 exact; V1289 48 guest runs PASS,
  24 exact change bodies. O1 86->83 (KCC83), O2 72->68, Os76->73.
- [ ] V1286 private candidate, -11235 words vs V1038. KCC34/814
  (2 recovered),Os22/256,O2 152/256. Next largest KCC gaps are
  crossword v186 write_1/2 and vwrite_1/2 (+5), bitfield v59x main
  (+5). Preserve volatile physical access contract. Separate
  CSE feature guard, DIV allocation, V1179, valid-domain proof,
  clean/legacy release gates remain open.
  Manifest PDP6-GCC-PHASE-H-PACKED-RECONSTRUCT-20261210-V1290.json
  SHA256 04919b2ed1c9d944c5623cc2cad5a915c9c859fadb2095722d800114f871aff8.

## V1282 - Packed lowpart store and O1 pass diagnostics

- [x] V1273 existing flags: change() O1 89->77 with follow-jumps,
  rerun-cse-after-loop and regmove; rerun/regmove alone84.
  V1274/V1275 all256 O1 profiles PASS,56/32 absolute losses;
  no default flag change. V1276 all residuals retained, target
  assembly unchanged. V1277 tree conversion removal adds HRRE;
  both assembly-only, not retained.
- [x] V1278 reuses SI reg underlying HI lowpart for discarded
  nonvolatile indirect byte-aligned packed16 assignment; no
  widening of memory or change to assignment result.
- [x] H1024 12 fresh changed PASS,-20 words/-392188 ticks/0 stack,
  zero absolute regression. G462 exact. V1281 48 guest runs PASS,
  24 exact change bodies. O1 89->86, O2 73->72, Os77->76.
- [ ] V1278 private candidate, -11195 words vs V1038. KCC36/814,
  Os22/256,O2 152/256. Remaining change() O1 three instructions;
  improve local split-field reconstruction and CSE lifetime without
  broad flag changes. Separate target guard, DIV allocation,
  V1179, valid-domain proof and clean/legacy release gates open.
  Manifest PDP6-GCC-PHASE-H-PACKED-LOWPART-20261210-V1282.json
  SHA256 41c8c352e4d709e5827101c8f6f39d5ba48db08d483222746209defd7a501d46.

## V1272 - Bounded base compare and residual lifetimes

- [x] V1263 retain one/three-step residuals: H1024 -164 words,
  -3346568 ticks,+4 stack,4 absolute losses (Os); reject.
  V1264 retain two/three-step residuals: H1024 object exact.
- [x] V1268 proves nonnegative bounded base via explicit valid
  CSE ZERO_EXTEND; for bounded positive increment replace upper
  bit test by compare of base to limit minus increment. No signed
  overflow; releases increment value across blocks.
- [x] H1024 12 fresh changed PASS,-192 words/-4158956 ticks/-4 stack,
  zero absolute regression. G462 exact. V1271 reuses V1261 fixture
  (copy with versioned name);48 guest runs PASS,24 exact change
  bodies. O1 98->89, O2 93->73, Os93->77 (KCC O1 83).
- [ ] V1268 private candidate, -11175 words vs V1038. KCC36/814,
  Os22/256,O2 152/256 (4 recovered). Separate target feature guard
  and CSE integration review; residual two-step proof/remaining
  six O1 instructions, DIV allocation, V1179, valid-domain proof
  and clean/legacy release gates open.
  Manifest PDP6-GCC-PHASE-H-BOUNDED-RESIDUAL-CSE-20261210-V1272.json
  SHA256 398663122473b3b56c160f73c3c8b3c9714eba0caab6e2098a8694249f46fdf4.

## V1262 - Proved lowpart comparison and residual reuse

- [x] V1257 depth-only proof assembly-only, no target change.
  V1258 tracks lowpart width through valid CSE classes and explicit
  zero extensions, uses existing AND-zero jump; retains V1254
  three-step residual. Additional saved ACs disappear.
- [x] H1024 12 fresh changed PASS,-76 words/-1748360 ticks/0 stack,
  zero absolute regression. G462 exact assembly. V1261 48 guest
  runs PASS,82 input words,4 slots,11 compare controls each;
  all24 original change bodies match H1024 modulo local labels.
- [ ] V1258 private candidate, -10983 summed words vs V1038.
  change() 106->98 PDP6 O1 (KCC83); O2/Os100->93.
  KCC36/814,Os22/256,O2 156/256. Separate target feature guard
  and review CSE proof integration before promotion; wider
  lifetime/allocator optimization, V1179, valid-domain proof,
  general DIV allocation and clean/legacy release gates open.
  Manifest PDP6-GCC-PHASE-H-TRUNC-COMPARE-20261210-V1262.json
  SHA256 6fe8528b476e0327f4edfbffa3bb7cb920bcae3eca4e60ce52df9e3ca32bfbf7.

## V1256 - Three-step residual lifetime experiment

- [x] V1254 retains only the three-step residual across blocks.
  H1024 PASS12 changed; O1 per profile -3 words/-81692 ticks,
  O2 +4/+142291/+2 stack; Os +3/+113766/+2 stack.
  Total +16 words/+697460 ticks/+16 stack;8 absolute losses.
  Reject; no level-specific workaround or Policy change.
- [x] O2 RTL: full n+1 reg42, truncated reg46, carrier reg106
  simultaneously live across blocks. CSE store forwarding saves
  memory read but raises allocation pressure.
- [ ] Investigate proved full-value vs zero-extended lowpart EQ/NE
  simplification into upper-bit test, then revisit rematerialization.
  V1249 remains private candidate, -10907 words vs V1038.
  KCC36/814,Os22/256,O2 156/256; V1179, valid-domain proof,
  general DIV allocation and clean/legacy release gates open.
  Manifest PDP6-GCC-PHASE-H-CSE-LIFETIME-20261210-V1256.json
  SHA256 19d59f8113433c832a1bdafa2c94ef400c8c1e27dd49f5e457eda824f687097b.

## V1253 - Reuse carrier as second pointer destination

- [x] V1248 inspect change() postreload; V1249 extends V1119 when
  second destination equals first carrier and second scratch is
  distinct and dead. Advance carrier, form Y sum in scratch, HRR
  back; 10->9 instructions with no new live AC or spill.
- [x] H1024 4 fresh changed PASS, -4 words/-76296 ticks/0 stack,
  zero absolute regression. G462 exact assembly. V1252 V142b
  3540 exact-sequence pointer checks PASS, all4 H1024 matches.
- [ ] V1249 private candidate, -10907 words vs V1038. change()
  107->106 (KCC83); KCC36/814,Os22/256,O2 156/256. Continue
  residual lifetime/short local carrier reuse; wider pointer CSE,
  V1179, valid-domain proof and clean/legacy release gates open.
  Manifest PDP6-GCC-PHASE-H-CARRIER-HRR-20261210-V1253.json
  SHA256 e0adcd8d8d89d52c9a91d939284bc2c75d629538ac4bdc4bc11a57bc9da54750.

## V1247 - V1143 bitstream rebase under V1236

- [x] V1237 exact V1143 patch on V1231. H1024 PASS:16 changed,
  -928 resident words,+1987760 natural ticks,0 stack delta.
  All12 timing losses placement-only by V1244:16/16 maps/ticks
  restored; equal executed opcode/memory request counts.
- [x] G462 454 exact,8 changed; V1246 all8 both models PASS and
  placement restored. Two extra natural timing losses documented.
  V1245 overly strict unrelated ROT assertion corrected.
- [x] V1240 672 strict length checks, all sequences hash-identical
  to V1147. V1241 2304 positive/8 negative checks; V1242 12 paired
  timing contexts 31.45-32.72% tick reduction; V1243 source/model
  identical observer rebuild,608 marked stores PASS. No compiler padding.
- [ ] V1237 private candidate, -10903 summed resident words vs V1038.
  KCC36/814 (8 recovered),Os22/256,O2 156/256. Continue change()
  residual, crossing access and DIV/register allocation. V1179,
  V1230 valid-domain proof and clean/legacy release gates open.
  Manifest PDP6-GCC-PHASE-H-BITSTREAM-REBASE-20261210-V1247.json
  SHA256 0f59c6d7519875e71e78a359ba0acb95593d0e422da893096d75b41aed98e03c.

## V1236 - Phase H policy decisions (2026-12-10)

- [x] User delegated both decisions; GCC-CLEANUP.MD V1236 is normative.
  V1143: causally proved placement-only timing losses are separately
  classified, not an automatic rejection; no timing tolerance or
  production padding. All unexplained/intrinsic regressions remain gates.
- [x] V1230: synthetic record-member overflow outside defined C/ABI
  obligations is diagnostic. Keep V142D typed-adjustment guarantees,
  native constructors, raw instructions, valid negative indices and
  legal one-past semantics. Require proof of record-walker assumptions;
  fix any defined-operation failure. No general pointer-wrap waiver.
- [x] V1143 rebased on V1231 and qualified under V1236: V1247.
- [ ] Review applicability of the no-wrap record-walker assumption to
  valid C and documented ABI; do not add costly general repair merely
  to satisfy V1230 synthetic cases outside the required domain.
- [ ] Current private candidate V1231 unchanged: -9975 resident words
  vs V1038, KCC44/814, Os22/256, O2 156/256. Production gates open.
  Older open-policy references below are historical (superseded V1236).

## V1235 - Known record selector deferral

- [x] V1231 isolates the safe known-selector path from V1225:
  form the word sum before installing P/S/I/X with HRLI. No
  change to unknown-LH handling or existing Policy.
- [x] H1024 12 fresh changed PASS, -12 words,-178940 ticks,
  0 stack delta,no absolute regressions. G462 exact assembly.
  V1234 reuses V142b oracle:8640 address-prefix checks PASS;
  all24 emitted prefixes match H1024; no guest data access in
  this boundary replay (ordinary C accesses in H1024).
- [ ] V1231 private candidate, -9975 words vs V1038. KCC44/814,
  Os22/256,O2 156/256. Unknown incoming LH wrap issue V1230
  and Policy scope remain open. Investigate biggest remaining
  packed-record and physical crossing sequence gaps. General
  DIV allocation, V1179, V1143 and release gates remain open.
  Manifest PDP6-GCC-PHASE-H-KNOWN-RECORD-SELECTOR-20261210-V1235.json
  SHA256 962bfe8601f053ff2d0131f76e1ee4ca789bcfe63290dc0cb6b04ae673821427.

## V1230 - Indirect record word selector diagnostics

- [x] V1216 wrong walker, assembly-only. Actual dynamic member
  word ADD follows selector restoration. V142b synthetic oracle
  V1219: V1211 4512 expected mismatches/8640; V1217 8640 exact.
- [x] V1217/V1221/V1225 H1024 PASS all;16 changed objects each.
  Absolute losses respectively +80/+76/+36 words and
  +727748/+712788/+284212 ticks;0 stack delta;16/16/12 losses.
  G462 exact assembly all. V1223/V1228 8640 exact pointer checks
  each,16 bodies match H1024. V1225 O1 0 words,-347 ticks per
  profile, O2/Os +1 word each, O0 +7 words each.
- [ ] Retain V1211 under current absolute gates. Clarify Policy
  scope: synthetic modulo-Y record member pointers vs valid
  in-object C accesses (no observed failure on valid C). Seek
  cheaper unknown-LH restore and separate safe known-selector
  deferral; do not assume canonical type origin or waive gates.
  KCC44/814,Os22/256,O2 156/256; V1143 policy/release gates open.
  Manifest PDP6-GCC-PHASE-H-RECORD-WORD-SELECTOR-20261210-V1230.json
  SHA256 7c4a372daa4abf58b6e6dc255632e1758459149511500f84bcf6f386acc8b71e.

## V1215 - Compact narrow floor DIV pair

- [x] V1205 direct SUBREGs still cause reload transfers. V1206
  compact floor DIV with copied outputs: assembly-only trials.
- [x] V1207 compact normalized pair with direct consumers H1024
  12 fresh changed PASS,-132 words,-1527332 ticks,-4 stack words;
  four O2 time regressions (+9039 ticks each). Reject all-level form.
- [x] V1211 size-only compact floor DIV keeps speed RTL CFG visible.
  H1024 4 changed,hash-exact V1207 PASS reuse,-60 words,-1127764
  ticks,-4 stack words,zero absolute regression. G462 exact objects
  (22 text-only differences). V1209/V1213 23040 checks each PASS,
  exact emitted bodies across16 profiles including signed extremes.
- [ ] V1211 private candidate; KCC44/814,Os22/256 (4 recovered),
  O2 156/256. General DIV pair allocation and O1/KCC gaps remain.
  V1143 layout policy and clean/legacy production gates open.
  Manifest PDP6-GCC-PHASE-H-NARROW-FLOOR-DIVMOD-20261210-V1215.json
  SHA256 33e2da90e91e2c10a8458a35935e3f27c69d24b1b82dddbf102e0ac390328fa6.

## V1204 - Bounded native narrow residual carry repair

- [x] V1199 folded the known start slot into the signed remainder
  without count overflow; two-sided normalization offsets savings.
  Assembly-only experiment, superseded.
- [x] V1200 reuses V613 exact LH proof and V1002 carry-bit clear for
  canonical 6..8-bit native slots with I/X zero. Bounded residual
  crosses at most one word; unknown slots keep zero-Y carrier.
  H1024 12 fresh changed objects,-92 words,-1687332 ticks,0 stack
  delta,no absolute regressions. G462 exact assembly.
- [x] V1202 V142b oracle:23040 checks,32 emulator runs,16 exact
  H1024 emitted bodies incl. signed 36-bit count extremes PASS.
- [ ] V1200 private candidate; KCC44/814,Os26/256,O2 156/256.
  at_uchar6 O1 22->19,O2 23->20,Os21->19. Investigate DIV pair
  transfer/reload and known LH reuse; then remaining KCC gaps.
  V1143 layout policy and clean/legacy production gates open.
  Manifest PDP6-GCC-PHASE-H-NARROW-RESIDUAL-CARRY-20261210-V1204.json
  SHA256 17fb72d8fd6b26c38e779afaccd30a11d2b7d39669e1a2def5f4bf087d9864f1.

## V1198 - Narrow member pointer construction and residual

- [x] V1183 HRRZ;ADDI;TLO can carry out of Y into X on dynamic
  member pointer formation. V1192 existing V142b raw pointer oracle
  reproduces1728 expected mismatches; V1190 corrects all but has28
  absolute performance regressions. V1189 assembly-only trial.
- [x] V1193 names existing masked indexed MOVEI and uses it directly
  for nonextended dynamic member addresses. Reuses proven bounded
  no-carry slot for native6..8 at optimized levels. H1024 96 fresh
  changed objects,-504 words,-35513106 ticks,0 stack delta,no
  absolute regression. G462 assembly exact; V1195/V1197 17280
  pointer checks PASS,16 emitted bodies exact to H1024.
- [ ] V1193 private candidate; KCC44/814, Os26/256 (8 new relative
  losses), O2 156/256. at_char7 24->18,at_char8 16->12 at O1;
  at_uchar6 remains22 (initial slot3). Continue quotient/remainder
  and selector normalization, including signed count extremes.
  V1143 layout policy and clean/legacy production gates open.
  Manifest PDP6-GCC-PHASE-H-NARROW-SLOT-WRAP-20261210-V1198.json
  SHA256 a5398ae68f9fdce050cbe37740813a831b6afef18146ca054be0f500040360b5.

## V1188 - Indirect partial physical coordinate

- [x] V1179 fallback expmed ADD 12->8; constant6 no longer chooses
  MUL pair, eliminating original AC10 save. H1024 -3735 words,
  -2932281526 ticks,-744 stack words,4 absolute regressions in
  multiply10 contexts; rejected. G462 one assembly change.
- [x] V1183 extends existing word-origin physical coordinate path
  to non-byte-aligned partial stores with even byte displacement,
  retaining explicit read/write transactions. H1024 36 changed
  (12 fresh,24 hash-qualified reused),-445 words,-109826286 ticks,
  0 stack delta and zero regressions. G462 exact assembly.
- [x] V1187 existing observer V202/V194 value oracle:24 cells,
  2688 marked stores,8064 exact requests; put_h matches H1024
  modulo labels. Old V839 runner CRT symbol failure not a guest fail.
- [ ] V1183 private candidate; KCC46/814, Os18/256, O2 156/256.
  Continue narrow stack-array and record pointer gaps. Revisit
  multiply10 register lifetime and expansion pricing in phase3.
  V1143 layout policy and clean/legacy production gates open.
  Manifest PDP6-GCC-PHASE-H-INDIRECT-PARTIAL-COORDINATE-20261210-V1188.json
  SHA256 9a4e2ef7b50e6677992fa6a3555f9c695ed0266f469dbfab79a29a15e9ee36de.

## V1178 - Mixed native selector shift coordinates

- [x] V1168 partial signed count: H1024 36 changed, -127 words,
  +2124670 ticks,+8 stack words,8 regressions. V1171 shared edge:
  -144 words,+435730 ticks,+2 stack words,6 regressions. Rejected.
- [x] V1173/V1174 built and inspected, extra saved AC10 at pdp6 O2;
  not fully qualified. V1175 reuses original P field for shifts
  and positive immediate crossing comparison: H1024 36 fresh PASS,
  -315 words,-35540524 ticks,+2 stack words,2 base O2 stack regressions.
  G462 assembly exact (V1168/V1175). V1175 rejected for now.
- [ ] Investigate base O2 multiply-by-six stride allocation and
  lifetime of converted store value, not profile-specific suppression.
  Qualify partial-store physical transactions if a candidate passes.
- [ ] V1163 remains private candidate, KCC48/814, Os18/256,
  O2 156/256; V1143 layout policy and release gates open.
  Manifest PDP6-GCC-PHASE-H-MIXED-SELECTOR-SHIFTS-20261210-V1178.json
  SHA256 f5cf02fba491742dfe99433696945c34ca4a93191c77c514df949c5c9d625cfc.

## V1167 - Shared signed crossword shift count

- [x] V1159 shares -bit and 36-bit via indexed LSH; H1024 -968
  words,-76464198 ticks,4 absolute Os timing regressions; rejected.
- [x] V1163 tests the negative residual before the crossing branch,
  removing positive count lifetime and redundant negate. H1024
  152 fresh changed objects,-1774 words,-132950516 ticks,0 stack
  delta and zero absolute regressions vs V1154.
- [x] G462 exact assembly; V1166 existing V202 observer12 cells,
  192 intervals,576 ordered requests PASS. V1163 private candidate.
- [ ] KCC48/814, Os18/256, O2 156/256. Continue coordinate and
  mixed pointer layout opportunities. V1143 layout policy and
  clean/legacy DAS/remaining production gates open.
  Manifest PDP6-GCC-PHASE-H-CROSSWORD-SHIFT-REUSE-20261210-V1167.json
  SHA256 4eecd0887ef276f3e3dbeccb579e635dd5589081bbdb0be7b3ecd8b2a20a3d61.

## V1158 - Complementary full-word crossing masks

- [x] V1154 reuses the first low mask as second keep mask in
  pdp10_physical_scalar for optimized full-word stores. Aligned
  stores and narrower widths retain previous lowering.
- [x] H1024:152 fresh changed objects, -1022 words,-98763954 ticks,
  -28 summed stack words, zero absolute regressions vs V1134.
- [x] V1157 existing V202 observer:12 cells,192 marked accesses,
  576 exact requests. G462 assembly exact to V1134.
- [ ] V1154 new private candidate; KCC52/814, Os18/256, O2 156/256.
  Continue crossing coordinate/count optimization and other KCC gaps.
  V1143 layout policy and clean/legacy/remaining production gates open.
  Manifest PDP6-GCC-PHASE-H-CROSSWORD-MASK-REUSE-20261210-V1158.json
  SHA256 aea26ebeeff93b73543fe580b9748a6eda4cef02db7a1e97e045e1906cbe7537.

## V1153 - S1 stream execution and layout timing diagnosis

- [x] V1147 strict actual storehi printer:1008 lengths,0 deviations.
- [x] V1148 V681 oracle:102 cells,3456 positive checks,12 negative
  checks, both emulators PASS. V1149 repeat slopes12 contexts,
  216 guest runs; V1142 10.69-11.12% faster, V1143 31.45-32.72%.
- [x] V1150 layout-only diagnosis32/32 exact reference ticks/stack
  after restoring old locations; padding diagnostic only.
- [x] V1152 existing V202 observer:60 cells,912 marked stores,
  exact ordered target/slot requests; V1151 marker collision fixed.
- [ ] Policy decision on layout-only absolute runtime losses; no waiver
  or padding in compiler. V1134 remains candidate; V1143 not promoted.
- [ ] KCC52/814, Os18/256, O2 156/256; clean/legacy DAS and remaining
  production gates open. Continue independent KCC opportunities.
  Manifest PDP6-GCC-PHASE-H-BITSTREAM-EXEC-LAYOUT-20261210-V1153.json
  SHA256 442a279de06d99a6d542b0f63187193b63341345dddf00bbb6cd4fe6c269e563.

## V1146 - Note isolation and bitstream rotation

- [x] V1140 note only vs V1134 H1024: -140 words,-2293784 ticks,
  +24 stack words,12 stack regressions; rejected.
- [x] V1142 rotation: -448 words,+390880 ticks,8 regressions;
  V1143 rotation+IDPB: -928 words,+1437136 ticks,12 regressions.
  Both H1024 functional PASS, rejected. No ROT or IDPB executed
  in the changed cells: dedicated bitstream coverage is missing.
- [x] Isolate layout timing and test S1 stream: V1153, local PASS,
  absolute elapsed-time gate remains open.
- [ ] Continue KCC comparison:52/814 positive spans; largest remaining
  change +24, fill +13, crossword +13. V1134 remains candidate.
- [ ] Later rank audit: Os18/256 and O2 156/256 lose against another
  measured level. Clean build, legacy DAS, production gates open.
  Include a short remaining-work report at the end of each work round.
  Manifest PDP6-GCC-PHASE-H-NOTE-ISOLATION-BITSTREAM-20261210-V1146.json
  SHA256 c12c83dca73d76d6f6b7b1c47b9dae95a544decde7ae80eca2183a388e34b9ae.

## V1139 - Pointer CSE lifetime and equivalence notes

- [x] V1128 narrow memory cost only: H1024 assembly/object exact to
  V1119. V1129 same adjustment on V1125: H1024 exact to V1125.
- [x] V1132 expiry of dead pointer equivalences at basic-block boundary
  removes all stack regressions but retains54 size/time regressions.
- [x] V1134 original RTL plus REG_EQUAL and expiry: H1024,12 changed
  objects fresh AAP/SIMH PASS,-148 words,-3434408 ticks,-8 summed
  stack words,zero absolute regressions vs V1119. KCC shorter 52/814.
- [x] G462 objects exact to V1112,22 assembly-only differences;
  V1136 selector wrap12160 PASS. V1134 new private candidate.
- [x] Isolate note from expiry: V1140 rejected by stack policy (V1146).
- [ ] Continue KCC gaps. Clean/legacy/remaining production gates open.
  Manifest PDP6-GCC-PHASE-H-POINTER-CSE-LIFETIME-20261210-V1139.json
  SHA256 bcfaea8c0cee00957cdb47e6d95e93c1896a4020b833e70fbbfc0c41dcf039cf.

## V1127 - Pure pointer CSE and pre-allocation split trials

- [x] V1123 limited V1055 pure RTL to short native 9-bit residuals;
  H1024 functional PASS, -107 words, +5084692 ticks,100 absolute
  regressions. Rejected.
- [x] V1125 pre-allocation split with explicit expansion-time scratch;
  H1024 functional PASS, -252 words,-2601060 ticks,66 absolute
  regressions. Rejected; primary change O1 98 vs114 instructions,
  stack +2. Preserve V1119 baseline.
- [ ] Investigate register lifetime/placement costs, not blanket
  re-enabling pure pointer RTL. Existing late reuse remains valid.
  Manifest PDP6-GCC-PHASE-H-PURE-POINTER-SPLIT-20261210-V1127.json
  SHA256 7664b21a9ddeb852810ca0698d6baf22b69afffd31831cdaa43f95dbfaefcb7f.

## V1122 - Consecutive native carrier reuse

- [x] V1119 H1024 versus V1112: 12 changed objects, all fresh AAP/SIMH
  PASS, -20 summed resident words, -381688 ticks, no stack regression.
- [x] Exact emitted sequence replay via existing V142b oracle: 3540
  case checks, both emulators PASS, both pointer results and Y wrap.
- [x] V1118 rejected because it displaced existing reuse; V1119 orders
  the new peephole after the established V1065 rules.
- [ ] Continue remaining KCC gaps; retain V1119 as private candidate.
  Clean/legacy/extra G and production gates still open; no installation.
  Manifest PDP6-GCC-PHASE-H-CARRIER-REUSE-20261210-V1122.json
  SHA256 4d8ecb2363cfaa0e1897b45ada698b9efaca97384aacecfa52b911acac02e34e.

## V1116 - Recovered known native selector

- [x] V1112 H1024,-1562 words vs V1096,-5898 vs V1038;
  zero absolute regressions; KCC shorter52/814.
- [x] Extra G462 exact, V1096 boundary64/observer1792 PASS;
  V1112 runtime Y wrap12160 PASS.
- [ ] Clean production build and remaining legacy/boundary gates.
- [ ] Revisit V1002 slot-set proof and late dynamic pointer
  optimization without extra live ACs; no relative rank gate.
  Manifest PDP6-GCC-PHASE-H-RECOVERED-SELECTOR-20261210-V1116.json
  SHA256 1d49ebd4b70f2017def0f16d2f70c4b174bb82f1de4d06153bbbdd11d1743bdf.

## V1099 - Relative rank policy clarification

- [x] V1096 H1024, -1872 words vs V1078, no absolute regression;
  KCC shorter52/814. Relative ranking remains a goal, not a gate.
- [ ] Rebase V990/V1002 independently; inspect V987 overlap and
  earlier superseded candidates for remaining useful changes.
- [ ] V1096 extra G, boundary/observer and clean qualification.
  Manifest PDP6-GCC-PHASE-H-RANK-POLICY-REVIEW-20261210-V1099.json
  SHA256 206e770acf1e01bc3748fd27e0fd7d8abaa94be1e43d64f457aec69b18af2ad9.

## V1095 - Clean rebuild and SIMH rebind

- [x] Existing Type166 SIMH repair 7211d5a rebuilt and verified;
  8832 oracle cases per emulator, V77 156 guests, G18/36 PASS.
- [x] Clean V1078 compiler H1024 exact,200 fresh, G462 exact.
- [ ] Qualify 14 changed math/stdio files independently if installing
  rebuilt runtimes; legacy-DAS and remaining boundary/smoke open.
- [ ] Continue remaining 59 KCC sequence opportunities.
  Manifest PDP6-GCC-PHASE-H-CLEAN-REBUILD-SIMH-REBIND-20261210-V1095.json
  SHA256 ba2bf5d41f6973e9442e2844f0f8214bf064e8f038901fb3b82c051bcafd96bf.

## V1087 - Compound native byte address and REAL padding

- [x] V1078 H1024,-288 words vs V1065, no absolute/rank losses;
  KCC shorter59/814, compound boundary32 PASS.
- [ ] Investigate pre-existing V77 SF identity AAP/SIMH discrepancy.
- [ ] Clean build and full floating/runtime/legacy DAS qualification.
  Manifest PDP6-GCC-PHASE-H-COMPOUND-BYTE-REAL-PADDING-20261210-V1087.json
  SHA256 ec280bda070d0f8b15b03e861b4af1624b5c01bd2a463d77c44decb60b59fa76.

## V1071 - Late native pointer reuse

- [x] V1065 H1024,-40 words vs V1060, no regressions;
  G462 audit, six changed objects requalified on AAP/SIMH.
- [ ] Clean build and legacy-DAS/boundary qualification.
- [ ] Improve dynamic pointer recomputation across loops and
  remaining KCC gaps; retain existing liveness/Policy proofs.
  Manifest PDP6-GCC-PHASE-H-LATE-POINTER-REUSE-20261210-V1071.json
  SHA256 3ca8d6273ffd49ec1f3a083178ce2b203962bba5759f62b5612e5f6101ca91cc.

## V1063 - Fixed native pointer advance

- [x] V1060 H1024,-112 words vs V1052, zero regressions;
  V1062 fixed slot wrap2560 PASS.
- [ ] Qualify V1060 together with O1 late peephole, extra G
  and clean build. KCC shorter61/814.
- [ ] Pure pointer RTL improves code, but pressure regressions
  remain; investigate late reuse and existing cost/liveness.
  Manifest PDP6-GCC-PHASE-H-NATIVE-FIXED-POINTER-20261210-V1063.json
  SHA256 bec6d3055748adf0aba57b562001187474e9c57b74876195dfe0bdbce370363c.

## V1054 - KCC sequence optimization first pass

- [x] V1052 O1 late peephole2, H1024,-2024 words, zero
  absolute/rank losses; KCC shorter spans65->61.
- [ ] Qualify V1052 extra G/boundary and clean build.
- [ ] Continue canonical native pointer progression, IDPB
  with register-held pointer proof, compare folds, stack pressure.
  Manifest PDP6-GCC-PHASE-H-KCC-PEEPHOLE-20261210-V1054.json
  SHA256 4dd04e0a16d198e18bd71d5cbeaa56287af714a9569ed01ef0f9ea3680bd2575.

## V1043 - KCC sequence audit, next optimizations

- [x] Inventory all80 matched pairs, all production optimized
  levels + V1023 O1; all1024 GCC text cells scanned for templates.
- [ ] Prioritize canonical byte-pointer progression/CSE and
  S1 DPB/IBP to IDPB, exact SOJ/AOJ recognition, dead copy and
  compare folds; keep physical transaction and wrap semantics.
- [ ] Resolve V1023 rank deficits, division pair pressure and
  KCC layout/helper differences using existing Policy.
  Manifest PDP6-GCC-PHASE-H-KCC-SEQUENCE-OPPORTUNITIES-20261210-V1043.json
  SHA256 e4f17b74e5174a2927bfd454d8904660cd44cbf0457e61be2bbeab92132fa0bd.

## V1038 - Installed production intermediate V1022

- [x] V1035 promotion, dual DAS H1024 and extra462 qualified.
  Source commit c22505ee794f2bd919755fc9df0aa6b3a03f2154.
- [ ] V1023 still experimental; Phase H ranks remain open.
  Manifest PDP6-GCC-PHASE-H-VOLATILE-HALFWORD-PRODUCTION-20261210-V1038.json
  SHA256 32370a697ec9ef6a830846c93dafb8828b9bd4a64b3b7f7d83694bf2ee3820b6.

## V1029 - Even array coordinates and compact halfword loads

- [x] V1022 H1024,-974 words,no absolute/rank losses; V1025
  boundary32/observer1792 PASS.
- [ ] V1023 H1024,-2890 words,zero absolute regression,2 O2
  rank losses; GCC O1 smaller80/80 KCC. V1024/V1027 rejected
  for absolute regressions. V1022 private build qualification.
  Manifest PDP6-GCC-PHASE-H-EVEN-ARRAY-COORDINATES-20261210-V1029.json
  SHA256 a5b141a9a6183f9d3068c257953d4221b5858ce48bf2248757050abd2b1654ed.

## V1021 - Extra no-fold qualification and native volatile stores

- [x] V1013/V1016 extra G462:436 exact/26 changed/52 guest PASS.
- [ ] V1019 native stores: H1024,-942 words,120 smaller/faster,
  zero absolute regression, four Os rank deficits (+2 words).
  V1020 boundary32/observer1792 PASS. KCC O1 smaller79/80.
- [ ] Production DAS transition still user-owned; V1011 private
  folds qualified, complete archive-member coverage open.
  Manifest PDP6-GCC-PHASE-H-VOLATILE-HALFWORD-STORES-20261210-V1021.json
  SHA256 85a19f5c0d8a84bdd22f5b0e7e0523ffc4f8affc94ac366580683e21661abe9c.

## V1011 - Private halfword folds qualified

- [x] V1007/V1008 clean build1024 candidate objects exact;
  V1009 additional462 object-identical with same new DAS;
  stdio156 and five boundary fixtures160 guest PASS.
- [ ] Production install after user DAS transition; old-fold
  additional G and complete runtime-member qualification open.
  Manifest PDP6-GCC-PHASE-H-HALFWORD-FOLDS-PRIVATE-20261210-V1011.json
  SHA256 d5f105807bad2aa538bbd4ff05f4119f08b5e34b9e11f796310fad92f4ac831d.

## V1006 - optimizer-free DAS transition verified

- [x] New DAS exact1024 no-F objects; KCC80 PASS; private
  rebuilt archives retain1104 images/maps; stdio156/libc21 PASS.
- [ ] V1003 independent folds H1024 PASS,-252 words,no regressions;
  clean build and extra G pending.
- [ ] V996 full matrix -17472 words but20 stack regressions;
  V1002 known slot proof focused -2690 words,8 new Os deficits;
  V1005 12160 boundary checks PASS.
  Manifest PDP6-GCC-PHASE-H-NO-FOLD-TRANSITION-20261210-V1006.json
  SHA256 98c94eceadffea903a7c1dd75f8824490f5b19f11e359c4ccc6f44f9556ba4b6.

## V991 - Phase H without DAS folding

- [x] V985 full no-F reference:1024 PASS, +1690 words, unchanged
  rank counts. Existing installed runtime retained.
- [ ] V990 candidate192 focused: -2316 words, no absolute
  regressions, six O2 rank losses; full qualification open.
- [ ] Rebase measurements on final optimizer-free DAS; remove
  explicit -F assumptions, requalify runtime and KCC comparison.
  V979 remains installed. Manifest PDP6-GCC-PHASE-H-NO-DAS-FOLD-20261210-V991.json
  SHA256 dde181a5e9532402561db52d28a03c992d97864223c9ace63b46b7dc2f10771b.

## V979 - Phase H short folds installed

- [x] V971/V976 installed;116 smaller/faster H cells,4 lower
  stack,-964 words, no absolute/rank regressions,4 O2 rank gains.
- [ ] Short-window RTL folds: HRRZ/TLO, redundant copies,
  native byte-pointer coordinate formation. V970 ineffective.
  Remaining three KCC O1 image advantages,19 stack gaps;
  146 O2 deficits,12 ties;18 Os deficits,30 ties.
  Manifest PDP6-GCC-PHASE-H-SHORT-FOLDS-20261210-V979.json
  SHA256 81cbc2d5a2eeb0586cd75ad4c1e221c283a7b2b99f22b8523c48494be5bd1beb.

## V965 - Phase H stack slices installed

- [x] V957/V958/V963 installed;112 smaller/faster H cells,12 lower
  stack,-1580 summed words, no absolute or rank regressions.
  Addressed-stack ties resolved, GCC O1 smaller77/80 vs KCC.
- [ ] Remaining three KCC O1 size advantages and stack gaps;
  18 Os size deficits,30 ties and150 O2 timing deficits,12 ties.
  Manifest PDP6-GCC-PHASE-H-STACK-SLICES-20261210-V965.json
  SHA256 450a61125b76d942b4a38351f2a28306d3fa220bed11fc388ac6a6360fcec93f.

## V952 - Phase H indexed speed installed

- [x] V945/V946/V950 installed;70 changed H cells,50 smaller,56
  faster,6 lower stack; -112 words, no regressions, eight strict
  rank improvements. V948/V949/V951 qualification PASS.
- [ ] Rebase V923/V928 stack-halfword and loop candidates on V952;
  resolve addressed-stack Os ties and remaining KCC O1 size gaps.
  Manifest PDP6-GCC-PHASE-H-INDEXED-SPEED-20261210-V952.json
  SHA256 218d54ce366bced3b26a96d6cafcef017da575f14d1c7ee80bd62783396769f5.

## V944 - Phase H indexed-speed experiments

- [ ] V943 eliminates the four targeted O2 rank deficits from V929,
  but ten scalar-transaction O2 profiles gain one stack word.
  Investigate live ranges and remaining relative size deficits.
  V940/V941/V942/V943 retained, V939 still installed.
  Manifest PDP6-GCC-PHASE-H-INDEXED-SPEED-20261210-V944.json
  SHA256 6fafd89dacf9ffa5a6611712e748d5ea9e0c329b8c9fa0a8638be81cd19c4662.

## V939 - Phase H native halfword zero stores

- [x] V933/V937 installed,24 smaller/faster H cells, -40 words,
  unchanged ranks; V935/V936/V938 and V202 observer PASS.
- [ ] V928/V929 indexed slice candidates retained, no absolute
  regression; resolve new O2 speed deficits and addressed-stack ties.
  Manifest PDP6-GCC-PHASE-H-CLEAR-HALFWORD-20261210-V939.json
  SHA256 c60a83ad440c3ddfe1f22efb826ddc6dc2079a27b15e80309a2db9c4136e13c8.

## V924 - Phase H independent spill regression and pressure candidates

- [x] V919 32 dual-model guest runs, four actual O2 spills and
  four V910 negative controls; V920 registered8/8 PASS.
- [ ] V923 112 smaller/faster, -1548 summed words, no absolute
  regressions. Resolve strict O2/Os rank deficits without weakening
  policy; no installation of V922/V923.
  Manifest PDP6-GCC-PHASE-H-DOLOOP-PRESSURE-20261210-V924.json
  SHA256 ce5a7be706465727a47f2af1a12df50780be14295eeb361334c8674b88cb8876.

## V918 - Phase H doloop spill correctness

- [x] Isolated V915/V917 fix installed; V916 1024 H/462 G exact.
- [ ] V911 halfword proof and V912/V914 loop optimization remain
  unpromoted: resolve strict ranks and register-pressure regressions.
  Independent forced-spill regression now completed by V924.
  Manifest PDP6-GCC-PHASE-H-DOLOOP-SPILL-20261210-V918.json
  SHA256 62aa2f6ccc820a6604a46afa09cb74026a9a6cfa446403b43d48b9ca8cf08e13.

## V910 - Phase H KCC-guided volatile packed halfword reduction

- [x] Phase G finite V54 closure V586; V898/V908 installed, V910
  qualified. GCC Os smaller than optimized KCC in all80 comparable
  candidates, O1 faster in all80. Mixed-align Os 1079->1032 words.
- [ ] Continue KCC-guided O1 resident/stack reductions and remaining
  strict H ranks (O2 152 deficits/12 ties, Os20 deficits/34 ties).
  Keep volatile physical-word policy, ABI and G regression gates.
  Manifest PDP6-GCC-PHASE-H-VOLATILE-HALFWORD-20261209-V910.json
  SHA256 1acb4db524a2fb8b77cd3a76bae4dc6865e78377ece41280cefe11b103c6cf70.

## V572 - Phase G policy consolidation and unsigned-divisor cost repair

- [x] V564-V566: all440 static template contracts, all121 dynamic
  policy roots; 8910 contexts and144 actual AP elimination witnesses.
- [x] V567: all508 original obligations, all450 static dispositions,
  all630 MD definition references (533 candidates,91 excluded,
  6 metadata), nine omission/stale controls. Two scalar IDs and
  three old source-ID labels reconciled. V568 four separate V225
  narrow floating roots,32 fresh model runs,10112 checks.
- [x] V570 corrects unsigned division/remainder price classification
  using the existing target-width positive-divisor predicate.
  V569 64 V531 discrepancies,272 current checks PASS. V571 all1386
  target objects unchanged. Commit db4f7b08 pushed, V570 installed;
  272 postinstall checks PASS.
- [ ] Final finite-domain EA/operand/cost applicability and G6/G7
  acceptance. V567 is V531 evidence; use V572 exact source impact
  and target object identity, not a new whole guest sweep.
  Manifest PDP6-GCC-PHASE-G-POLICY-CONSOLIDATION-UDIV-COST-20261209-V572.json
  SHA256 e14c16ca7660a7f74e2dce038b1317cec7ff52f73849eaf5bd61d15586a096d4.

## V561 - Phase G static path and register-field policies

- [x] V558: 82 exact static profiles; V541 four integer profiles.
  V559 binds all 450 static dispositions: 440 executable,
  five zero/split, five retired. No historical-only static printer
  profile remains.
- [x] 357 exact V233 template/constraint contracts, eight current
  narrowed constraint contracts. V560 applies shared policies to
  62 further register-field paths, 1240 contexts, 1600 encoded
  instruction words and 15 synthetic literal words. No new timing
  measurement or guest execution.
- [ ] Remaining 13 added/changed static template contracts,
  context-specific EA/cost applicability including dynamic forms,
  and final G6/G7 acceptance. V531 unchanged.
  Manifest PDP6-GCC-PHASE-G-STATIC-FIELD-POLICY-20261209-V561.json
  SHA256 ff788ec534a0828c946b467117858161fc01c009afc18af756c2ffbf0f28fc44.

## V557 - Phase G dynamic family rebind

- [x] V551/V553 exact current printer evidence for 36 historical
  family profiles and 26 range/TLZN profiles. 4478 additional
  accepted observations, 150 rejected contexts.
- [x] V555 2328 no-library images reconstructed with current DAS
  and DLINK; retain 4656 model outcomes (314 expected negatives).
- [x] V556 current bounded references for all 121 dynamic roots:
  21 direct, 93 printer/image families, seven elision/natural.
  No historical-only root remains. V217 cost family routing and
  unchanged cost source bound.
- [ ] Review individual EA/operand/cost-policy applicability,
  remaining static context evidence, G6/G7. Do not equate
  family routing with full qualification. V531 unchanged.
  Manifest PDP6-GCC-PHASE-G-DYNAMIC-FAMILY-REBIND-20261209-V557.json
  SHA256 3c24793519f54c7f63650ceedea9506a318c70160f45d0e81372a8a780a27c0f.

## V550 - Phase G V531 current family and producer rebind

- [x] V537 all 48 dynamic profiles, V548 4432 direct results,
  4306 watched request and 126 no-data-core policy contexts.
- [x] V538 119955 length boundaries; V541 540 accept/24 reject.
  V542 1386 generator profiles, V543/V545/V546 176 model runs,
  all 104 roots (103 PDP-6). V547 current inventory and V548
  508 obligations, omission/duplicate/stale negatives PASS.
- [x] V539/V549 all 924 producer profiles, zero V489 deltas
  after source-site remap. Natural 1673 cost forms retained.
- [ ] Remaining: 63 historical-only and 37 natural-only
  dynamic-root family policy/EA/cost joins, static identity
  review (six V540 profiles complete), G6/G7. Avoid a new full
  guest sweep. V531 unchanged, no KA10 transition.
  Manifest PDP6-GCC-PHASE-G-CURRENT-FAMILY-PRODUCER-20261209-V550.json
  SHA256 e0b6b32ccc10973ec564efc75164ac4586d7b1596b2efa6168944df37c27d837.

## V536 - Phase G5 residual context coverage and absolute byte address repair

- [x] V525/V526/V532: all 2338 remaining direct contexts on V489;
  V535 total 4432 direct results and 4306 watched request contexts.
  Remaining 126 register/immediate-address contexts have explicit
  no-data-core policy. V530 incorrect raw-HI oracle retained.
- [x] Numeric local byte-pointer printing and HI S=1 selection fixed.
  V489 fails assembly in all 16 typed profiles; V528/V531 each pass
  32 model runs, 1920 vectors. V534 all 1386 corpus objects unchanged.
  Commit 091065d48fae6c773199700be97c06ddfcd8a836 pushed to master.
  Clean V531 installed; postinstall 32 runs PASS.
- [ ] Rebind V489 evidence to V531 source/producer/printer identities.
  Finish applicable EA/cost policy joins and G6/G7. All 508 obligations
  remain explicit; no KA10 transition yet.
  Manifest PDP6-GCC-PHASE-G-ABSOLUTE-BYTE-CONTEXT-20261209-V536.json
  SHA256 0f5100d3d709e58312a183c1fedc3d90488efb2ad8eb02b161213c2ea9738493.

## V524 - Phase G5 current producer and signed/store context evidence

- Installed V489 unchanged. V521 remaining 908 producer profiles pass, V523 merge with 16 V502 profiles: 924 current, 703420 annotations, 13568 derived/1404 scalar/297224 late events, 23 source-bound sites. Historical intermediate gap closed in existing scope.
- V522 600 signed HI/store contexts, 328 groups, 656 expected model outcomes (56 negative), 12032 positive checks, 6016 intervals/29344 ordered data and pointer-slot requests.
- V523 all 283 semantic groups shared family references, all508 obligations retained; 2094 positive dynamic guest and 1968 request contexts. No acceptance flag promoted.
- Next: 120 typed signed constant contexts; BLT/extv/movdi/extract and remaining register/stack contexts; operand/EA/request/cost policy joins, G6/G7. No KA10 transition.
- Manifest PDP6-GCC-PHASE-G-PRODUCER-CONTEXT-20261209-V524.json SHA256 453c4b604d21d49b730c906170b313f60a055974c7ea83d85d7d5775c4a2f7d6.

## V520 - Phase G5 exact-word and stack gaps closed (2026-12-09)

- Installed V489 unchanged. V511 all68 exact natural cost gaps closed (9792 timing samples, 6528 guest checks). V513 actual controlled AP elimination: 48 contexts, 144 executable cases, 320 model outcomes, 8064 positive checks. V514-V518 all104 generator roots rebound, 103 applicable PDP6; 1386/1386 ordinary/observer object matches.
- V519: 508 obligations, 1516 positive dynamic guest contexts, 1368 request contexts. 634 model outcomes including34 expected negatives. No acceptance flag promoted.
- Next: 908 historical intermediate producer profiles, remaining per-context operand/EA/request/cost joins, G6/G7. No KA10 transition.
- Manifest PDP6-GCC-PHASE-G-CONTEXT-GAP-CLOSURE-20261209-V520.json, SHA256 15b33df55c31d03ed13bb5a78ef221a40db9dfd3e80545dc9081a727ba920b0f.

## V510 - current Phase G5 context evidence (2026-12-09)

- V489 remains installed; no compiler changes. Narrow/width and nine residual semantic paths rebound, 624 executable halfword contexts passed, 48 forced <ap> stack contexts await final witnesses.
- V509: all 508 obligations accounted for; 1468 positive guest contexts, 1320 ordered-request contexts. No acceptance flag promoted. Current final annotations and lengths verified.
- Next: V508 exact cost gaps (9 ADDM, 59 HLLM, 158 occurrences); current generator reach and remaining intermediate producer evidence; remaining operand/EA/cost joins, G6/G7. KA10 remains deferred.
- Evidence: PDP6-GCC-PHASE-G-CURRENT-CONTEXT-20261209-V510.json, SHA256 b143c075c1b94ff254ac1d1b9aedd95b5d5cf40372abd2d72920662108e6343d.

# Todo

This is the single todo list for this PDP-10 GCC fork. It consolidates the
project todo list and PDP-10-specific unfinished work described in source
and documentation.

Generic GCC 3.2 comments for unrelated targets are not repeated here. They are
upstream historical maintenance notes rather than work specific to this fork.

## PDP-10 memory subreg/reload units (Phase G V494)

- [x] V470/V480 confirmed CSE/Combine wrong physical lowpart
  addressing and metadata; V472 shared memory subreg selection.
- [x] V481/V482 confirmed fixup_memory_subreg, eliminate_regs
  and alter_reg spill reuse wrong addresses; V483-V485 repair
  uses shared word/field selector, canonical aligned word slot
  and allocated C-unit extent, correct underlying MEM in
  make_memloc. V491/V492 both builds480 subreg/56 spill cases
  PASS. Clean800 lowpart cases, fixup32 outcomes/3648 checks,
  lowpart24/5616, alias32 PASS. Private relink pressure32/6272
  PASS. V493 all1386 target objects identical to V191, 16 packed
  images/maps exact/32 retained outcomes, 11 generated files exact.
- [x] V494 committed eight exact source files and pushed master
  5c706d2ccbffec9c92a7ae10364e445cc937263b; remote head checked.
  Installed exact clean V489 cc1 SHA256
  85ca282cf72c0f0b3c4f6e7b41f220090bb3a046111a4216bcce172c0cf81dd5.
  47 other installed files unchanged; alias postinstall32/32 PASS.
  Backup HOME/tmp/gcc-phase-g-reload-repair-v483.I8GulIQh/promotion-v494.
  Manifest PDP6-GCC-PHASE-G-RELOAD-PROMOTION-20261209-V494.json
  SHA256 fee75b4dff556ff86bd80fe86d1688920ca2d3f91e0262bcf7e87b999542c25f.
- [ ] Resume G5 narrow/width/residual and current source/producer/
  context/request/timing joins on installed V489. This repair
  checkpoint does not close G5/G6/G7 or qualify all generic
  callers. No new full guest sweep or KA10 integration.

## Blocking correctness: PDP-10 alias storage units (DSH V190, 2026-12-09)

- [x] V191 qualified the DSH-discovered V190 correctness repair and
  promoted the working host compiler. Source commit
  ecf953f8b944842a3d1daa2aad1df34f14077d0e, installed cc1
  ea61988580308912054b85bfd212d20f90c61d153d762d85f98c5c151a161b4a.
  Frozen V432 corpus1386:1336 exact assemblies,34 identical objects,
  16 changed O0 packed objects, all32 fresh model outcomes PASS;
  -1124 resident words/-28564 AAP steps in changed images. Both ABIs,
  base/PDP6, four optimization levels and both models32/32 PASS.
  Actual DAIMOS KCORE/KINIT/boot words and DSH22 objects/map identical;
  unchanged DSH gate rejects. Postinstall8/8 alias, V189/V192 native4/4
  each. Backup HOME/tmp/sixmd-bundle-v192.9dzbVFLd/gcc-promotion-v191.
  Phase G final acceptance still open; rebind historical evidence to
  new compiler where required. No runtime/native compiler rebuild.
  Original defect and initial qualification details below. Installed v429 (f268c7a2) loses a local
  array field-clear store at -O1/-Os; -O0/-O2 preserve this witness.
  RTL .15.cse2 contains same physical FP+12 address with read MEM_OFFSET
  12 and store MEM_OFFSET 48; .16.life eliminates the clear as dead.
  `adjust_address_1` mixes physical word offsets and 9-bit C units.
  Candidate converts direct address adjustments to C units for MEM_ATTRS,
  retains metadata-only caller units, uses BITS_PER_UNIT for alignment,
  and scales declaration-base displacements in nonoverlapping_memrefs_p.
  Exact installed baseline untouched. Candidate 8/8 expanded local and
  nested array controls (-O0/1/2/s x SIMH/AAP); SIXMD packed decoder
  native GCC/KCC x SIMH/AAP passes. Broad alias/packed/narrow/wide,
  ABI and Phase G corpus requalification still required. No claim that
  all related generic byte/word offset call paths are fixed.
  Patch applies cleanly to current source; SHA256
  311d0c410968c8c9db492bcb8fa1fbaf76e68f1ec69461e7b6bf6baf3e5c4d75.
  Evidence HOME/tmp/sixmd-descriptor-v189.mYxRsXmB, candidate cc1
  ea61988580308912054b85bfd212d20f90c61d153d762d85f98c5c151a161b4a.
  Permanent pdp10-testkit tools/test-gcc-pdp6-alias-storage-units-v190.py.
  Do not disable DSE or change the DSH C expression as a workaround.

## Current processor integration boundary (2026-12-08 v389)

PDP-6 supported bare-target integration and Tasks A-F are complete.
Task G alone gates KA10. User approved v382 as system GCC. The exact
v384-qualified cc1 is installed; source consolidated in 550d35f5,
including v361 pointer optimization and v382 native71 arithmetic.
v389 is the installed intermediate baseline, not final G6/G7 acceptance.
The two integer ABIs and base/native166 runtime selections remain distinct.

- [x] v385 installed compiler identity and six selector checks; 48
  live arithmetic configurations, 96 AAP/SIMH runs, 66144 positive
  checks and all 48 prior v382 images exact.
- [x] v386 current-source runtime rebuild: 14 archive identities match
  v361; eight corrected GCC heap/stdio archives and listings installed,
  plus the shared KCC allocator archive/listing. Retain KCC-specific
  stdio, host tools and DAIMOS OS libc unchanged.
- [x] v387 recompile all 220 libgcc member recipes: four archives
  exact. Rebind 102 optional callers: 98 exact image/maps (196
  retained model results), four changed console cells pass both
  models. v388 KCC allocator: four PDP-6 model runs, archive
  extraction and missing-provider negative PASS.
- [x] v390 current-system residual lowering replay: both v372/v373
  fixtures in all 32 cells; observer/plain exact assembly and all
  32 prior image/maps exact, 64 retained model outcomes. Rebind the
  14 v372 and five v373 additions to installed v382. Combined with
  historical v371, 87/104 generators have bounded nonnull evidence;
  remaining codes 496,497,503,534,560,577,597,598,599,601,602,604,
  612,617,619,620,623. Earlier 1354-TU corpus still needs v382 rebind.
  No full context closure or unreachable inference.
  Manifest PDP6-GCC-PHASE-G-SYSTEM-LOWERING-20261208-V390.json,
  SHA256 7bd112fda6f93330071b952607896887e5f0d5ed1e07d7be6705403c1b1d8b1d.
- [x] v391 independent clean build and current 1386-TU corpus rebind:
  11 generated files and four libgcc archives exact, 44/48 installation
  files exact; four host executable differences, no target object
  differences. 1374 exact assemblies, 12 debug-only object-identical.
  87/104 bounded nonnull generator witnesses are current.
  Manifest PDP6-GCC-PHASE-G-SYSTEM-CLEAN-CORPUS-20261208-V391.json,
  SHA256 dd3eae5751a4d8416282ebbeaa3dc9eec79984c9b57628f91f747b6ee8d14991.
- [x] v400 private repair/reach checkpoint: 48 untyped-call cells,
  96 AAP/SIMH runs PASS, including variable stack size and split wide
  argument/return. Fix byte/word offsets, argument boundary and pretend
  homes, exact stack allocation, raw SP save and typed scalar return.
  All 16 formerly unobserved generators now reached: 15 through actual
  host RTL matcher/splitter/optab, DFSC only via KI10 compile-only.
  Fix split 503 word displacement, stale 597 shift RTL and missing
  619/620 scratch clobbers. All positive peephole input/output patterns
  recognize and constrain; negative controls pass. Code 612 native166
  only; DFSC correctly rejected on PDP-6.
  Across checkpoints all 104 original generator codes reached, 103
  applicable to PDP-6. No claim that all 104 naturally occur in C or
  that the direct RTL windows were executed on a guest.
  Manifest PDP6-GCC-PHASE-G-REPAIR-20261208-V400.json,
  SHA256 6401f419e65eae6beeb97c13731337bfb5816d41582d365166a38b81e943dbea.
- [x] v401 patch packaging correction: Git-generated source-v401.patch
  applies cleanly to archived HEAD and reproduces all five tested
  sources byte-for-byte. Manifest
  PDP6-GCC-PHASE-G-PATCH-CHECK-20261208-V401.json.
- [x] v408 further ABI qualification and complete generator rebind.
  v402 exposed three-word aggregate return failure (16/16 profiles);
  v403 saves the four ABI result accumulators as physical words.
  Indirect integer/DF, void wrappers, legacy varargs, three/four-word
  register results, five-word memory results and VLA/alloca pass.
  Original 48 + extended 64 configurations pass on both models;
  extended matrix with observer adds 128 passes. Corpus 1386/1386:
  1354 exact assemblies, 24 object-identical, 8 changed VLA objects
  exactly matched and executed on both models (16 passes).
  All former 87 observations retained, 597 now natural. v407 directs
  remaining roots on exact v403, negative controls pass. Union 104/104
  reached on one candidate (103 PDP-6, one KI10-only). 368 fresh
  final model runs. Manifest
  PDP6-GCC-PHASE-G-ABI-CORPUS-20261208-V408.json,
  SHA256 4d4703abd8874ddd879fcf4892afda4348e3ff84a0ac0b851b7258e29d0d2424.
  Git patch source-v408.patch reconstructs all five tested files.
- [x] v425 directed execution, new unsigned-divisor repair, clean
  candidate and rebind. v409 independently rebuilt v403. v412-v415
  actual branch-shortened backend printer fragments for 13 peepholes
  and split 503 pass AAP/SIMH. v416 combined optab 534 exposed
  host-sign constant divisor error (12/16 cells fail, normal control
  passes). v417 corrects all three word unsigned div/mod expanders
  and the positive DIV recognizer; retire unproven register/memory
  alt 0 of code 187, renumber immediate/literal 0/1.
  v419 all 16 profiles PASS, 64 model runs, 110 independent pairs,
  160 recognition controls. v420 1386/1386 target objects identical
  to v403, all 88 natural roots retained. v421/v424 224 ABI passes;
  v422/v423 directed rebind, 648 cases per model, 16 runs PASS.
  Union 104/104 on v417, 103 PDP-6-applicable; all 15 directed
  applicable residual roots have bounded guest execution. 304 fresh
  v417 model runs. Clean build, 44 target files unchanged. v425
  eight VLA linked-image cost rows: -28 resident words, +36 AAP
  steps total; four native71 -8/+8 each, four raw72 +1/+1 each.
  Manifest PDP6-GCC-PHASE-G-DIRECTED-GUEST-20261209-V425.json,
  SHA256 97dd910b057a365fb7540a6ee6191b85b0567a3ffbd99c928ea755ba6a88e86a.
  source-v425.patch reconstructs all seven tested sources exactly.
- [x] v444 native/raw wide coefficient precision repair and system
  promotion. v426 32 natural configurations/64 model runs, 131072
  checks and zero low-sign discrepancies. Directed v431 finds
  12 wrong folds on v417 around host bit 63; v434 reproduces in
  16/16 forced guest profiles. v429 uses full target-word limbs
  for modular coefficients and shared physical constant packer.
  v431 now 746 correct folds/98 retentions/0 wrong (844 cases).
  v434 32 guest passes; v433 64 passes/131072 checks; v440
  64 signed/residual passes/29184 checks. v432 1386 exact
  target objects vs v417, 88 natural roots and 963893 events.
  v435/v436/v437/v438 rebind 304 directed/division/ABI model runs.
  v441 code 187 immediate/literal 120 printer cases, 2160 oracle
  checks, 32 expected model outcomes. 496 fresh candidate outcomes.
  v439 630 definitions/625 codes/64 profiles; v442 508 source
  obligations, 450 original paths (449 current, 1 retired), 104
  lowering roots (103 PDP-6). Eight changed definitions mapped.
  Current final context evidence still open.
  v429 installed after six selectors, 12 exact assemblies, 128
  fresh installed ABI passes. All 44 non-host files unchanged.
  Source commit f268c7a277750d5d088bd3b58afc1484a530913b.
  System manifest PDP6-GCC-PHASE-G-SYSTEM-COMPILER-20261209-V444.json,
  SHA256 b6052a50b3bd93cabbaa0b232597a3cce759659b5ace202771ed7110978f6042.
  Installed cc1 a29a058cd279d1f4922ec9b9fb6bfb11fcd248238c0552dcaebc0ed65bf6656f.
  v382 backup HOME/tmp/gcc-phase-g-system-v444.ay5Smq40/cc1-before-v444.
- [x] V457 current bounded evidence against installed v429: 924
  producer profiles, 704380 annotations, 56 printer profiles and
  119955 length boundaries, zero under/over; 924 exact relinked
  roots/images/maps (1848 retained outcomes); 96 packed/SC profiles,
  4464 requests and 192 rejected negative controls. All 803698
  natural-root instances in 1673 forms have bounded cost joins,
  including 12 newly measured exact words. V456 preserves 508
  obligations and 449 current/one retired static paths.
  Manifest PDP6-GCC-PHASE-G-CURRENT-EVIDENCE-20261209-V457.json,
  SHA256 65f46933251d3bd965f43c499a1117f846dc8793d7d4033dffd4fd8b524571ce.
- [x] V464 rebind current static/dynamic contexts to v429: 82
  exact static profiles plus four corrected DIV profiles (540
  surviving cases, 24 retired rejected). All 450 original paths
  accounted for: 440 bounded observed, four retired guards, five
  source-only, one retired DIV. 48 dynamic profiles/5104 cases/80
  rejects exact; 68 reconstructed guests and 136 retained outcomes.
  Fresh byte matrix 696 contexts/13056 positive checks/288 model
  outcomes (32 expected negatives), all PASS. V463 binds 4432
  strict printer contexts (zero inline length mismatches), 672
  elisions, 80 rejections and 844 positive guest-context joins.
  Manifest PDP6-GCC-PHASE-G-CONTEXT-20261209-V464.json,
  SHA256 3cd5a60aebd7d71a271100bbd7c9651a490882ed87e726ccc14bdfc931d6e8c2.
- [x] V469 static/semantic guest and byte request joins: V465
  586 exact reassembled/relinked historical guests (1172 retained
  model outcomes); V466 837 further exact guests (1674 retained
  outcomes, 7056 retained Boolean intervals). Exclude 12 historical
  positive-DIV guest groups; current constant alternatives V441.
  V467/V468 all696 byte contexts, 6528 watched intervals, 8576
  ordered requests, 288 rejected negative controls; 256 fresh
  model outcomes and 128 observer runs validated. Initial marker
  parser rejected RMW markers; corrected audit reuses exact traces.
  V469 binds each interval to its V463 operand context.
  Manifest PDP6-GCC-PHASE-G-SEMANTIC-CONTEXT-20261209-V469.json,
  SHA256 9eb85428e82835ce1fb77e9f2705a275073b09bc5639fc4ac853de4406875b1d.
- [ ] PRIORITY: remaining narrow/width and residual semantic guest
  families; remaining supported operand/EA/alias and result
  contexts, exact producer and ordered request/timing joins.
  Bounded observations alone cannot close acceptance.
  No new full PDP-6 sweep; no KA10 work until G6/G7 complete.
- [ ] G6/G7 final acceptance and release. No KA10 work yet.

Manifest: pdp10-testkit/manifests/PDP6-GCC-PHASE-G-SYSTEM-COMPILER-20261208-V389.json
SHA256 a68d800885255d7333e58a525cb3fcc96b991fa394c9ce9ef6a8ac37c009db49.
The v351-v384 entries below describe historical checkpoints, not the
current installed compiler. Do not rerun or overwrite frozen evidence.

Physical machines are unavailable. Use historical documentation,
independent software models, and targeted AAP/SIMH execution. Formal
verification, exhaustive operand values and physical hardware calibration
are excluded. No new full PDP-6 sweep; defer the full cross-CPU GCC/KCC
regression until processor integration is complete. RAM first, speed second.

### Authoritative active Phase G work queue

- [x] A-F: signed division costs, host DAS review, exceptional RTL
  costs, shared libc, BLT crossover, native Type 166 floating arithmetic.
- [x] G0/G1: finite source inventory and direct profile guard baseline.
  Rebind changed source and generated definitions under G2/G5/G6.
- [x] All 121 original dynamic roots have bounded tests; six affected
  roots repaired and 302 length discrepancies reconciled in v322.
  v335 reproduces 48 historical dynamic profiles (5104 cases, 80
  rejects); v336 reassembles 136 object instances and relinks all 68
  associated no-library guests byte-identically with live DAS/DLINK,
  retaining 136 historical outcomes including 28 negatives.
  v335/v336 repair batch complete: 2914 printer cases and 2800 new
  model runs including 230 expected negatives; all eight stages PASS.
  This is not global dynamic-context closure.
- [ ] G2/G5: rebind the original 387 semantic/lowering obligations,
  producer reachability, exact metadata domains, source/operand/context
  ledgers and ordered memory-request/form/timing joins to v322. v333
  maps all 508 original obligations and 450 static paths to the current
  630 definitions / 625 codes and verifies 64 profile states. This is
  source identity only. v334 restores all 441 nonempty static path
  observations, with four retired guards and five split/zero-output
  dispositions. All 86 static printer profiles and 72 encoded probe
  objects match exactly. Ten natural witnesses restore 34 natural-only
  paths. All 130 historical lowering configurations pass both models;
  586 no-library guest links are identical. These bounded observations
  do not close the 283 semantic and 104 lowering context obligations.
  v339 rebinds the existing 30 v257 halfword alternative proofs (2814
  bit checks), four printer profiles / 1096 records, 224 semantic
  and eight request guests. All 232 images/maps identical; 464 prior
  model results retained. Eight fresh observer runs match 688 marked
  intervals, all 4816 ordered request records and HALT/result markers;
  eight extra-read controls reject. No new classification. All 232
  links also match DLINK v126. Other semantic/context and timing
  obligations remain open.
  v340 rebinds six further historical semantic printer families:
  66 unchanged alternative witnesses, 24 profiles / 2952 records,
  625 exact guest images/maps, 1250 retained model outcomes (220
  intentional negatives) and 7056 retained Boolean request intervals.
  Together with v339, 96 distinct alternative witnesses cover all
  paths of 76 of the original 283 semantic groups previously qualified
  at v261. This is bounded evidence, not full context/cost closure.
  v341 rebinds the remaining ten previously closed v261 narrow/scalar
  groups: eight profiles / 856 cases (80 expected rejects), 324 exact
  guest image/maps, 648 retained model outcomes (104 negatives), and
  16 natural C configurations with 32 fresh model PASS outcomes. All
  16 current C objects match v260 exactly. All 86 previously closed
  v261 groups now have bounded current evidence. v342 processed all
  other 197 original groups (199 original paths, 200 current paths
  including a successor alternative). Seven historical machine-context
  families: 140682 fresh selected host AAP probe samples exact;
  compare/minmax: 212 retained guest-model outcomes, exact images/maps.
  v343 closes the nine missing bounded result joins in six groups
  (134-136, DIV alt2, 424/427): 50 guest groups, 100 fresh model runs
  including 32 intentional negatives, 5620 positive checks. All 197
  groups now have bounded oracle/retired-guard evidence (196+4 current
  paths). Combined with v339-v341, all 283 original semantic groups
  have bounded current evidence. Full operand/overlap/metadata, natural
  producer, ordered request and per-context cost acceptance remain open.
  No new full semantic closure is claimed.
  v344/v346 natural producer/annotation rebind COMPLETE: 924/924
  cells, 376 scalar observers, 23 exact source sites, 723985 resolved
  RTL annotations; all v325 encoded roots exact. All 13628 derived,
  1404 scalar and 317183 late events match v306; zero split events.
  Twelve cells differ only in the corrected code 89 alt0 length
  (72 occurrences, three to two words). Historical observer domain
  rebound; full operand/metadata and ordered request/cost joins open.
  Do not treat prior PASS evidence as current without identity/replay checks.
- [ ] G3: retain bounded assembler/linker coverage; reconcile remaining
  live DAS/KCC, OBJDUMP/P10FOLD and relevant generated forms. v337/v338
  found stale installed DLINK/DARC (Dec 4): relative LH18 silently lost,
  26 wrong archive reader results and two writer extent acceptances.
  Current DAIMOS sources already contain the corrections. Source-built
  binaries installed transactionally: 201 exact objects, 378 relocation
  cases including 72 rejects, 48 reader and three writer cases PASS;
  72 GCC cells / 144 model runs, 20 archives / 263 members exact.
  Twelve live GCC/KCC smoke runs PASS. No compiler or archive changes.
  Rebound 2700 complete guest images/maps (5400 retained model outcomes),
  612 dependency links, two genuine console links and six negatives.
  v339: DAS/DAS2 exact current rebuild; P10FOLD/OBJDUMP/P10SUPER
  exact historical rebuild with unchanged direct-object sources and
  unused archive API changes. Six host phase, 53 DOBJ1 and 58 DOBJ3
  live checks, ABI (101 live/candidate commands) and fold regression
  pass. Install KCC c183018 TLZ operand correction from current
  3f7bc1f; 39 immediate checks, 468 AAP/SIMH result checks and
  12 runtime smoke runs pass. Old/new mask objects identical.
  Independently installed DLINK v124/v126 MRES changes carry exact
  v338 identity rebind reports; v126 source build matches live and
  the 232 new halfword guest links. Current v339 manifest supersedes
  v338 tool identities. Remaining G3 generated-form evidence and
  any further source/build drift require targeted checks, not wholesale
  reclassification of previously qualified instructions or operands.
- [x] G4 bounded installed execution and dependency rebind: v330
  rebuilt and executed 176 core/optional configurations. v331 rebuilt
  the other 470 runtime configurations with 940 identity-retained model
  outcomes. All 182 C caller dependency sets match the retained historical
  compiler/header prefix. Both genuine console links and both missing
  veneer controls pass. All 20 archives / 263 members / 362 exports
  reconciled; 326 callable exports have current execution witnesses,
  36 static/excluded exports remain unchanged. All 306 member profiles
  pass independent links at two bases (612 links; four negative cases).
- [x] G4 installed build provenance: v332 rebuilds all 220 libgcc
  members from current sources and recorded recipes, with exact four
  archive matches. All 16 optional archives reproduce: six from current
  inputs and ten from identified historical source/compiler inputs.
  All 263 installed member instances have exact archive provenance.
- [x] G4 current common libc deployment: v333 installs both GCC ABIs
  and the KCC native view, plus ten corresponding assembly listings.
  Twelve live smoke executions pass. Rebind all 646 caller images,
  263 members / 362 exports and all 612 dependency links, plus four
  external negatives and both genuine console links/negatives.
  Current installed identities are bound in the v339 manifest; all
  previous runtime and dependency links remain byte-identical.
- [ ] G4 remaining current-build identity: eight heap/stdio archives
  grow with v322. The increase matches the v142d typed local pointer
  wrap repair; do not revert the correct P/S/I/X/Y handling. Preserve
  smaller installed archives pending G5 size-quality investigation.
  v352 private bounded experiment COMPLETE: destructive ADD/HLL in
  typed residual merge saves 160 TEXT words across eight archives.
  116856 synthetic checks plus ten expected old mismatches; 72 C
  cells/144 model runs and 102 optional caller pairs/408 model runs
  PASS. 90 smaller/fewer-step images, no regression, aggregate 2722
  resident words and 234940 steps saved. v353 private successor uses
  the sum Y and restores original LH, with explicit overlap guard.
  Saves a further 36 TEXT words (196 vs v322); DATA/BSS unchanged.
  v353 bounded experiment COMPLETE: same full wrap/C/optional matrices
  PASS, aggregate -3212 resident words and -316186 steps vs v322;
  no individual word or step regression vs either v322 or v352.
  v354/v355 clean build and natural delta COMPLETE. Canonical host
  build flags and generated configure scripts used in third attempt.
  All 11 generated pattern files and four libgcc archives exact;
  all 14 rebuilt runtime archives match v353. 924 clean/experimental
  assemblies exact, 304 retained roots and 620 changed roots PASS
  (1240 fresh model runs). Aggregate -19070 resident words and
  -1320659 AAP steps vs installed v348; four +2-word images and
  28 step increases require cost review. All 96 affected packed/SC
  observers PASS, 1536 intervals/4464 requests/96 negatives. Freeze
  existing classification. v356: all 59 additional normalized form
  keys, all 578 exact linked words (6039 instances) have bounded
  result/timing evidence, 72255 intervals and identical repeats;
  15 negative controls PASS. v357 private experiment restores known
  symbolic local pointer LH with HRLI, eliminating redundant literal
  load. All 16 targeted v60t profiles/64 model runs PASS; four O2
  size regressions eliminated, aggregate -40 resident words/-160
  steps vs v354 in this matrix. No new pattern or classification.
  v358: 924 natural cells PASS, 792 retained and 132 changed roots;
  264 fresh model runs, 396 fixed-base links and 94782 RH-only LH
  preservation checks at bases 020, 01000 and 020000. Eight O0 cost
  regressions from register-only HRLI on spilled values. v359 selects
  the existing memory-capable expansion at O0 and restricts symbolic
  immediate LH restoration to canonical local P/S with zero I/X.
  924 exact assemblies/objects vs v354 O0 or v358 optimized; all 1848
  model outcomes and 96 request profiles retained. Aggregate -598
  resident words/-72116 steps vs v354; no individual increase.
  All 14 rebuilt archives exact v354. v360 prices two new keys/three
  exact words, 253 intervals and repeat, three negatives PASS.
  Freeze v359 optimization scope. Clean v361 all-gcc build PASS;
  11 generated pattern files, four libgcc archives and 14 rebuilt
  runtime archives exact prior references. v362: 924 natural root
  assemblies/objects exact v359; all 300 FP TUs exact v226/v306.
  v364 corrects v362 lowering assembler invocation to historical
  p10run -c and preserves original result markers. All 130 lowering
  cells PASS: 118 exact images and 12 changed images/24 fresh model
  runs. 4306 artifact checks at consolidation. v363 final printer
  length replay 56 profiles completed, evidence
  HOME/tmp/gcc-phase-g-clean-v361.qpFFtRxa/length-v363/status.json.
  v365 producer/RTL replay completed, all 924 profiles;
  equal machine code alone does not bind intermediate RTL. v366 corpus
  ledger COMPLETE: -19668 resident words, -1392775 AAP steps, zero
  size increases; 16 slower cells save 220 words for 35940 extra steps.
  Eight optional archive candidates +482 words vs installed historical
  archives, -196 vs corrected v322; deployment decision remains open.
  v367 FP image rebind COMPLETE: 426 roots, 126 exact images/maps,
  252 retained results, 472 selected archive member instances.
  v368: v363/v365 COMPLETE. 56 final-length profiles, 119955
  printer calls, no under/over; 924 producer profiles, 704380 resolved
  annotations, 13628 derived and 1404 scalar events, 297704 late
  events, 6804 artifact checks. 226 derived delta cells; 620 annotation
  and late delta cells; no scalar or split delta. v369 acceptance
  index binds all 508 original obligation IDs and definition hashes
  (283 semantic, 121 dynamic, 104 lowering), retaining bounded evidence
  and exact final annotation/length joins separately. No full closure.
  v370/v371: private generated-emitter observer wraps the 104 existing
  lowering functions, preserving their original bodies. All 1354 TUs
  (924 natural, 130 lowering, 300 FP) retain exact executable output;
  1342 assembly files exact, 12 host CONST_DOUBLE comment deltas only
  with exact historical-profile DOBJ identity. 938441 returned calls,
  nine null returns, 68 observed generators with nonnull results
  (60 expands, eight peephole2). 36 unobserved (22 expands, 13
  peephole2, one split); preserve guard states, do not infer unreachable.
  4086 artifact checks. Next target those 36 with existing fixtures
  or bounded guard/source review, then remaining operand/request/cost
  joins and runtime deployment tradeoff, G6/G7.
  v372: 16/16 residual profiles, 32 fresh model runs, 10456
  generator returns, 48 null, 14 additional nonnull generators.
  82/104 bounded, 22 still open. v373 expanded fixture detects six
  native71 division failures. v374/v376/v378 partial candidates
  rejected; v380 signed PASS but unsigned v381 detects multiply
  coefficient error (2^35+1). v382 private expmed/simplify-rtx/combine
  repair passes unsigned 16/16 and signed v383 32/32. 96 fresh model
  runs, 66144 result checks; 42 prior passing images and costs exact.
  v384 evidence manifest PDP6-GCC-PHASE-G-WIDE-ARITH-CONSTANT-20261208-V384.json.
  Next: review shared constant helpers/host precision, complete clean
  build and necessary wide/ordinary context rebind; no deployment yet.
  Source not merged or installed; no full qualification claimed.
  Changed-member instruction/data and timing qualification remains
  in G2/G5.
  v345: current DAS source rebuild exact; instrumented output and
  independently decoded bodies match all 263 installed archive members.
  18359 instruction, 369 literal and 328 other TEXT words. Eight
  uninstalled heap/stdio candidates grow by 678 TEXT words in aggregate
  (670 instructions, eight literals), with unchanged DATA/BSS. 935
  distinct unlinked forms, 22 absent from the v261 normalized ledger.
  v347 independently replays 612 dependency links and 646 actual runtime
  caller images; 935 distinct fixed-base linked member forms, 62 absent
  from v261 (41 relocated direct core, 21 others). All 22 unlinked
  gaps join to linked forms. All 62 missing normalized linked forms now
  have bounded independent timing/result evidence, including each
  representative linked Y: 18925 intervals plus exact repeat, 27
  negative controls. Base-zero relocatable images do not establish
  runtime residency. Full dynamic address/operand/request domains and
  all concrete placements remain open. No archive replacement or
  optimization yet.
- [ ] G5: finish cost and emitted-length reconciliation, address
  supported-form gaps, and investigate correct-but-larger/slower code
  (including the stdio size regression). Fix compiler/assembler bugs
  before optimization or any new architecture work.
  v348: all 924 natural C roots reassembled with current DAS observer;
  historical and live images independently reconstructed. 876 exact
  images retain 1752 model results; 48 changed libc-linked images pass
  96 fresh model runs. 1679 normalized compiler forms, 823297 emitted
  instructions; 43 selected runtime forms, 3312 instructions. Five
  additional form keys (six exact words, 280 occurrences) match prior
  v292-v294 oracle populations exactly. 8030 fresh host timing samples,
  37085 ILDB ordered requests match; 16 historical family negative
  controls retained. No missing bounded form-level joins in this natural
  domain. v349: 52 final-printer profiles (24 historical, 28 natural),
  120664 printer intervals across 168 observed alternatives, zero under-
  or overestimates of final emitted lengths. This is a bounded sample,
  not complete length reconciliation. v350: all 48 SCmode root profiles
  bound to exact current images/maps and historical independent request
  oracle; 48 fresh observers, 768 marked intervals (384 SCmode), 2112
  ordered requests and 48 extra-read negative controls PASS. All 96
  prior guest outcomes retained. v351 replays the remaining 48 v202a,
  v203a and v205 packed dynamic request profiles against current images;
  40 historical images/maps exact, eight changed O0 roots. All 768
  intervals / 2352 ordered requests and 96 extra/missing-request
  negatives PASS. Together v350/v351: 96 historical packed/SC profiles,
  1536 intervals, 4464 requests and 144 negative controls; 192 prior
  current guest outcomes bound. Historical matrix rebind complete;
  remaining per-path operand/metadata/request and cost joins, other
  source domains and heap/stdio optimization remain.
- [ ] G6: compute a complete source-bound acceptance ledger with zero
  unresolved supported entries and negative controls.
- [ ] G7: reconcile the actual installed toolchain against G6; perform
  targeted final checks and record a completed release. No KA10 work
  until Phase G is closed.

Latest accepted comparative release: 924/924 natural C configurations
PASS, versus 308 PASS / 612 wrong results / 4 ICEs before repair.
Common passing subset: linked words +0.24%, AAP steps -1.47%; 133
images and 168 step counts individually grow. No hardware timing claim.
G4 installed caller, dependency and exact build provenance rebind is
complete in the bounded historical domain. Current-source deployment
reconciliation and size optimization remain open.

v330 current installed revalidation: 24 TLZN, six strict natural
field-copy and 176 G4 configurations passed on both models (412 model
runs, excluding the initial redundant natural test). All ten installed
compiler files match v325. The strict v330 runner fixes the obsolete
expected-failure dispatch without modifying frozen historical tests.
Script ownership: 1352 scripts, zero issues. No target code or installed
files changed. Evidence: pdp10-testkit/manifests/
PDP6-GCC-PHASE-G-CONSOLIDATION-20261208-V330.json.

v331: all 470 remaining caller images/maps match qualified references;
no new emulator execution needed. All 182 reconstructed C dependency
sets match, with no changed resolved header bytes. Rebuild two console
links and both missing-veneer controls. Reconcile all 263 installed
members (243 identical, 20 changed versus historical v163 archives)
and every export. All 612 independent member links pass; four missing
external controls reject. Script ownership: 1356 scripts, zero issues.
No compiler backend or installed file changes. Evidence:
pdp10-testkit/manifests/PDP6-GCC-PHASE-G-RUNTIME-20261208-V331.json.

v332: all 20 installed archives reproduced exactly (10 current inputs,
10 historical inputs). Current common libc native/raw72 archive TEXT
886->857 / 770->741 words. Candidate 74 GCC cells PASS (52 fresh,
22 identical images), two KCC cells PASS. 108 fresh model executions,
44 retained. Aggregate resident words 87220->86392; AAP steps
67417342->67025746; 36 smaller and faster, none larger or slower.
Heap native/raw72 TEXT 285->301 / 283->301; stdio remains larger.
No installed file or backend changes. Three new test scripts; 1359
scripts, zero ownership issues. Manifest:
pdp10-testkit/manifests/PDP6-GCC-PHASE-G-BUILD-20261208-V332.json.

v333: install optimized common libc with backup and live smoke tests
(12/12). All 646 caller links pass (60 new model runs, 1232 retained).
All 263 member instances and 362 exports rebound; ten members changed.
612 dependency links, four external negative cases, two console links
and two console negatives pass. No compiler or DAIMOS libc change.
Regenerate MD tables, verify 64 profile states, map all 630 definitions,
625 codes, 508 obligations and 450 static paths. Nine changed MD bodies
(five length-only), two additional printer-only fixes (56/57). No
implicit semantic or cost closure. Ownership 1363 scripts, zero issues.
Evidence: pdp10-testkit/manifests/
PDP6-GCC-PHASE-G-DEPLOYMENT-20261208-V333.json.

v334: static observation rebind complete (450 paths: 441 observed,
four retired, five source dispositions). 64 strict / 14 tail / eight
focused profiles, 40432 bounded printer/recognition records, 72 exact
encoded objects. Exclude 556 forced retired IMUL records; retain 104
tail rejects. Ten natural witnesses cover 34 natural-only paths.
130 current lowering configurations pass on both models (260 new
runs); 64363 natural annotations across 140 configurations, none
unresolved. 586 live no-library links match exactly; retain 1172
model outcomes including 104 intentional negatives. No full semantic,
lowering, ordered request or timing closure. Installed files unchanged.
Next: bind the remaining dynamic and semantic/lowering contexts to
the actual operands, producer reachability and ordered request/cost
ledgers. G3 live tool qualification and size-quality work remain open.
Ownership 1368 scripts, zero issues. Manifest:
pdp10-testkit/manifests/PDP6-GCC-PHASE-G-STATIC-20261208-V334.json.

Sources: pdp10-doc/TOOLCHAIN/GCC-PDP6-COMBINED-REPAIR-INSTALL-20261208-V325.MD,
DAIMOS-PRIMARY-GCC-20261208-V326.MD and
PDP10-STDIO-IMPLEMENTATION.MD#source-consolidation.

## Historical integration checkpoints (not an active work queue)

The dated sections below retain evidence and superseded plans. Their
unchecked boxes and old compiler/deployment identities describe their
original checkpoints, not current work. The queue above is authoritative.

### Task F: source review and implementation plan (2026-12-04 v60)

Planning baseline: GCC 1966cc54, with Tasks A-E closed. This section
supersedes the optional-mode/default wording in the historical v53
native-floating feasibility study and v55 A-G status document. No
compiler or runtime implementation has been changed by this review.

Architecture contract: explicit `-march=pdp6` and `-march=166` select
the same native instruction set and floating representation. `-mcpu`
must select the same architecture where used as its shorthand; `-mtune`
must not change the representation, macros, or archives. Preserve the
default/base D-format and all other CPU profiles. No independent
`-mpdp6-float` mode; retire the warning-only placeholder rather than
turning it into a second selector. Decide and test diagnostics for
obsolete/incompatible options (including `-mgfloat`); do not silently
select a conflicting representation. `-mlong-long-72bit` remains an
independent integer ABI, not a floating-point option.

#### Source findings

| Source | Current implementation / affected surface |
| --- | --- |
| `gcc/config/pdp10/pdp10.c`, `pdp10.h` | `cpu_alias` maps `pdp6` to `166`; `pdp10_override_options` resolves CPU; `TARGET_166_NATIVE` distinguishes explicit native from base even though both use CPU_166. `OPT_PDP6_FLOAT` only warns; `TARGET_ANY_FLOAT` is zero. `CPP_CPU_ARCH_SPEC` spells `166` but not `pdp6`; driver and cc1 must agree, including conflicting `-mcpu`/`-march` and normalized aliases. |
| `gcc/real.c`, `real.h`, `config/float-pdp10.h` (under gcc) | Static PDP10 format family; `pdp10toe`, `etopdp10`, `topdp10`, `pdp10negate`, `asctoe53`, `asctoeg`, `emdnorm`, mode-significand selection and `earith_mode` assume existing D-format encoding/62-bit DF precision or KI10 division behavior. Public `float.h` reports D-format limits. Native precision, exponent and rounding need an independently established contract before edits. |
| `pdp10.c` constant handling | `pdp10_const_double_ok_for_letter_p`, operand printing, immediate recognition, and `pdp10_expand_move_2`/`_4` consume packed `REAL_VALUE_TO_TARGET_DOUBLE` output. SF operand emission also extracts the high word of that conversion. Audit every caller, literal, initializer, and split; SF must not accidentally acquire native DF semantics. |
| `pdp10.md` | `movdf` uses a pre-KI10 pair transfer; SF arithmetic already selects FADR/FSBR/FMPR/FDVR. DF add/sub/mul/div/neg hardware patterns require KI10 or later; pre-KI10 arithmetic uses helpers. `cmpdf` calls `__cmpdf2` except the zero case. `extendsfdf2` copies the D-format sign and `truncdfsf2` drops the low word (rounding already deferred). QI/HI-to-DF and SI/DI conversion expanders also embed representation assumptions. Review compare/skip/branch, signed zero, abs/neg, constant constraints and generic optabs. |
| `libgcc1.s`, `pdp10-softdf*.c`, `pdp10-raw72-{fixdf,floatdf}-v37.s`, `t-none` | Existing D-format add/sub/mul/div/neg, comparison and integer conversions are representation-specific; raw72 has distinct DI conversions. The current build forces `-march=base` for libgcc2 and has only default/raw72 multilibs. Do not feed native pairs to D-format helpers. |
| `none.h`, `gcc/gcc.c:find_file`, `build.sh` | Assembly emits only integer `.abi`; links pass only `--integer-abi`; missing raw72 libgcc is diagnosed but no floating variant exists. Installation builds common KCC-owned libc plus GCC-specific stdio/math and raw72 variants. Driver lookup and builds must be architecture-aware. |
| `../das/das.c`, `../daimos-tools/{dobj.c,dobj.h,dlink.c,p10run.c,pdp10-objdump.c}` | Current `.abi`, DOBJ header and linker compatibility checks encode only integer ABI. p10run selects raw72 archives and passes integer ABI separately. Floating incompatibility needs end-to-end metadata and archive selection, not just cc1 changes. Audit DARC and other DOBJ readers/writers/transformers. |
| `../kcc/runtime/libc` and GCC `freestanding/` | Shared `p10math-df-v1.h`, floor/pow and stdio float formatting assume D-format; review all floating varargs and public interfaces. KCC `ccout.c` simdfop/outdmovn and its float.h remain D-format. Keep representation-independent members shared where verified; preserve KCC compatibility, do not implement a KCC native mode as part of F. |
| `../pdp6/emu/apr.c`, `../sims/PDP10/kx10_cpu.c` | AAP `IR_FP_REM`/`SAC2` selects the additional AC; prior v53 review identifies SIMH PDP6-specific MQ handling. These do not alone prove a complete native double arithmetic sequence. |
| `pdp10.c:pdp10_pdp6_softdf_ticks_v42`, `pdp6-prices-v43.h` | Existing DF timing is based on sampled D-format helper costs. Native arithmetic, literals, pair transfers and helper calls must be repriced according to actual sequences, preserving existing SF and base costs. |

#### Representation decision (v70; supersedes format-split assumptions below)

Select the existing canonical packed 62-bit D-compatible stored double
for the PDP-6 architecture, not raw Type 166 MQ. Native selection means
native arithmetic lowering/runtime, not a gratuitously different data
format. Two 36-bit words, copied sign, excess-128 positive exponent and
71-bit two's-complement negative encoding remain unchanged. The new
54/62-bit full signed MUL/DIV prototypes have identical resident sizes;
54-bit precision saves no RAM and cannot justify breaking existing
constants, varargs, libc, KCC or mixed translation-unit compatibility.
The 62-bit prototypes preserve canonical D-format results and rounding
and use native MUL, DIV and combined shifts. F2 must verify the ABI
contract and driver selection before exposing it, including scalar SF
rounding, explicit -march aliases and conflicting options. Keep the
base/default portable implementation. Do not invent a separate floating
ABI identity or change DOBJ/DARC layout unless an actual incompatibility
is demonstrated; F6 still must qualify architecture-aware runtime
selection, both integer ABIs, and mixed-object compatibility. Four
logical architecture/integer-library combinations can share members.
F3/F4/F7 retain audits and fixes but need no second constant encoding,
float.h layout, conversion or libc variant merely for native DF.
F5 must minimize and integrate actual separate helpers, qualify ADD/SUB
and NEG and remaining noncanonical behavior, not ship the feasibility
prototypes unchanged without review. Native long-result instructions
remain candidates only when independently correct and profitable.

#### Ordered subtasks and acceptance gates

Use the pdp10-testkit for compiler/assembler probes (existing
`test-gcc-softdf-v43.py`, `test-gcc-raw72-float-v37.py`,
`test-gcc-multilib-v39.py`, `test-gcc-object-abi-v40.py` and v59 private
prefix as controls); DAIMOS OS integration tests belong in daimos-testkit.
Use versioned fixtures and private prefixes under TMPDIR (HOME/tmp if
unset). Task G remains open until F's additional reachable forms and
runtime members are fully classified. The next implementation step is F1,
not an option flag or a premature change to real.c.

#### F1 progress, v63 (2026-12-04)

AAP 8bb0fea, SIMH source 264563e, installed SIMH reports fc6a8e0a
+uncommitted-changes. The installed binaries were used for the initial
diagnostic; candidate is a fresh private build of the current SIMH tree.
Reviewed AAP IR_FP_REM, SAC2/ST6, FAC2, FAT, FMT, DST, FDT and NRT
paths and corresponding SIMH floating cases. The DEC-derived reference
models in pdp10-testkit/misc/compat/pdp6-fp-{price,addsub-price}-v1.h
and existing F-67 vol. 2 research (FP166/FPADD v1 documents) are the
historical basis. A fresh retrieval of F-67 and SAIL 10TO6.TED was not
successful; no fresh manual reading or physical-hardware result is
claimed. The historical documentation check remains open.

All eight long/rounded-long encodings (141/145/151/155/161/165/171/175)
were assembled and run on identical images. AAP does not fetch AC+1 for
these operations (FAC2 covers shifts and integer DIV). It stores the
physical MQ register into AC+1, not a separately normalized floating
number. No exponent displacement belongs to that raw MQ register.
The two initial AC+1 seeds affect neither successful result in the
examined cases; divide failure preserves the destination pair.

Selected AAP results (octal):

| Operation | AC | AC+1 |
| --- | --- | --- |
| FADL 1 + 2^-27 | 201400000000 | 200000000000 |
| FADRL 1 + 2^-27 | 201400000001 | 200000000000 |
| FMPL 1 * (-1) | 576400000000 | 400000000776 |
| FDVL 1 / 3 | 177525252525 | 000200000000 |

Rounded long addition retains the low fraction across NRT5 and the
normalization return, even after incrementing AC. Multiply retains
sign-extension residue in the low word (E negative; eight bits before
normalization, shifted left once in the example). Division's MQ
contains shifted quotient/remainder state, not the low bits of an
ideal extended quotient: a canonical truncation of 1/3 to 27+35
fraction bits would have low word 125252525252. Thus treating raw long
results as universal canonical doubles is incorrect. A storage-format
decision and precision guarantee remain open. No GCC code changed.

New permanent diagnostic: pdp10-testkit/tools/test-pdp6-long-fp-v61.py
(manual entry in SPECIAL_TESTS.tsv). Two matrices: 128 initial cases
(8 opcodes x 8 operand pairs x 2 AC+1 seeds) and 88 rounded add/sub
cases (11 exponent separations x 4 sign combinations x 2 opcodes).
The independent Python Fraction oracle checks exact unrounded results
in its stated domain; signed fixed-point model checks both words and
flags of rounded add/sub from documented FAT/EMNF rules. Unpriced
fields remain outside the independent oracle; neither emulator is
accepted solely by agreement. Final counts per emulator:

| Matrix | Installed pair agreement | v63 pair agreement | AAP oracle | v63 SIMH oracle |
| --- | ---: | ---: | ---: | ---: |
| Initial | 114/128 | 116/128 | 274/274 | 258/274 |
| Rounded ADD/SUB | 32/88 | 88/88 | 264/264 | 264/264 |

Both images HALT and match byte-for-byte in each backend pair.
Three SIMH rounded ADD/SUB errors corrected in PDP10/kx10_cpu.c:
1. Already-physical MQ was shifted again by generic packing.
2. NRT2 left shifts retained a displaced bit in the redundant sign
   position. Use CMASK, not FMASK, for both register shifts.
3. Alignment beyond 63 kept sign-extension residue instead of taking
   the FAT discard path. Set the smaller fraction to zero.
The first experiment (v61, skipping packing alone) exposed the second
error and was not accepted; v62 corrected the sign mask but left
12/88 sweep differences; v63 resolves all 88. No guest workaround.
Remaining 12 initial disagreements are FDVL/FDVRL only: negative exact
powers of two use a noncanonical high word in SIMH; zero divisor writes
both ACs rather than retaining them and setting overflow. SIMH long
division's old path also reads AC+1 before immediately discarding it;
its remainder reconstruction and normalization require full review.

Reproduce using the staged executable:
`SIMH_PDP6=$HOME/tmp/pdp6-simh-long-v63.Rj6CyTUf/pdp6-v63 python3 tools/test-pdp6-long-fp-v61.py --rounded-sweep`
and the same invocation without --rounded-sweep, with --report-only
to collect the known division failures. Strict mode intentionally
fails while division disagrees. Testkit ownership: 732 scripts, zero
issues. SIMH register sanity checks PASS; production installation
unchanged. Candidate SHA256:
d4c47d4f8ae85f2ab775b5eecff6b7632f33a67b450a3a84590ac975ac54e79a.
Evidence: HOME/tmp/pdp6-long-fp-v61.iyvgesd8 (installed initial),
HOME/tmp/pdp6-long-fp-v61.ufursnj_ (installed sweep),
HOME/tmp/pdp6-long-fp-v61.i23aibqy and .fyob7pck (final v63 matrices),
HOME/tmp/pdp6-simh-long-v63.Rj6CyTUf (build and candidate).
F1 remains OPEN. Next: F1b. Do not select or expose a C double ABI yet.

#### F1b progress, v64 (2026-12-04)

F1b CLOSED within the focused qualification domain. F1c remains open.
Reviewed the existing independently checked DST quotient/remainder model
in pdp10-testkit/misc/compat/pdp6-fp-price-v1.h, the AAP DST0-DST21,
FPT/FDT and EMNF/NRT paths, and both SIMH PDP6 division implementations.
The v1 price reference previously checked the 30-step non-restoring
division and finite quotient/remainder against AAP for ordinary inputs.
No fresh original manual retrieval or physical-hardware verification.

All eight Type 166 FDV forms now share one SIMH arithmetic path.
Let x,y be the magnitudes of the signed 27-bit encoded fractions,
including the negative sign-only fraction magnitude 2^27. The initial
DST failure condition is y=0 or x>=2*y; no AC, AC+1 or E is stored,
and the arithmetic overflow flag is set. Otherwise the finite quotient
and remainder are divmod(x<<28,y), with quotient sign from the two
operand signs and remainder sign from the dividend. The physical AR/MQ
registers then undergo FDT1/NRT0 right shifts, NRT2 normalization
(including the FP HALF condition), NRT3 exponent overflow and, for
rounded forms, the one NRT5/NRT5A return preserving MQ. The exponent
before normalization is the decoded exponent difference plus 129.
Raw MQ is not an extended mathematical quotient. All forms use one
operand word in each input; only long forms store AC+1. Remove the
obsolete PDP6-specific scalar and long paths, keep later CPU code
unchanged, and reuse existing instruction-specific store dispatch.

New permanent regression: pdp10-testkit/tools/test-pdp6-fdv-v64.py,
registered in SPECIAL_TESTS.tsv. The independent Python oracle forms
the exact integer quotient/remainder and models the normalization in
one signed fixed-point integer rather than duplicating the SIMH
register shifts. Four physical result fields per case: AC, AC+1, E,
and JSP flags. Both emulators HALT and the linked images match exactly.

| Matrix | Cases per emulator | AAP pass | SIMH v64 pass |
| --- | ---: | ---: | ---: |
| All eight division forms, 154 operand pairs | 1232 | 1232 | 1232 |
| Address/seed sweep, all forms | 640 | 640 | 640 |
| Original v61 long-result diagnostic | 128 | 128 | 128 |
| Rounded ADD/SUB sweep | 88 | 88 | 88 |

The first matrix includes 64 signed representative mantissa pairs,
44 signed exponent-endpoint/crossing pairs, 14 zero and selected
noncanonical pairs, and 32 reproducibly seeded random pairs per opcode.
The address sweep uses eight operand pairs, five address forms (direct,
indexed, indirect, indexed-indirect and fast AC), and two AC+1 seeds.
Both division matrices have zero cross-emulator disagreements and
7488/7488 physical-word/flag checks per backend. The old v63 SIMH
passes only 1096/1232 first-matrix cases (136 failures across all eight
opcodes). Final v64 reproduces all first-matrix results after adding
address/seed fields to the fixture. The adjacent v61 initial and
rounded-sweep independent oracle checks pass 274/274 and 264/264 per
backend; the IDIV v49 fixture passes 150/150 across both emulators.
SIMH register sanity checks PASS. Preprocess the original 264563e
and current CPU source with actual KA10/KI10/KL10/KS10 make flags:
all four outputs identical after normalizing the source filename.
This establishes source isolation, not a new later-CPU runtime sweep.
Testkit script ownership 733, zero issues.

Reproduce from pdp10-testkit with the private simulator:
`SIMH_PDP6=$HOME/tmp/pdp6-simh-fdv-v64.xGbn9GJ9/pdp6-v64 python3 tools/test-pdp6-fdv-v64.py`
and repeat with --address-sweep. Strict mode is the default.
Evidence directories under HOME/tmp:
pdp6-fdv-v64.asc1lbn3 (initial AAP), .3qg88fj7 (v63 baseline),
.gzc5pzto (final 1232 cases), .94y9odt7 (640 address/seed cases),
pdp6-long-fp-v61.fw7gxkh9 and .f3pab1jt (adjacent long regressions),
pdp6-idiv-test-v49.7msapdta (IDIV),
pdp6-fdv-isolation-v64.yllvWtVc (four CPU preprocessed comparisons),
pdp6-simh-fdv-v64.xGbn9GJ9 (build log and candidate).
Candidate SHA256:
c75f2b881e0383f1d702c362150d9461450133ce28a2ac3a46ff61ba10c3775b.
Final division table SHA256:
56ecea52be743fe1a139629f6bc82a6da51239752ebc796a22136b386d750f1f.
Address table SHA256:
6a7d613bdfa976424c13efd31d5948c34f20db29a0cf3f8730c86048f21f8c89.

Production unchanged; no GCC implementation changes. No exhaustive
enumeration of raw operands or arbitrary EA claim. F1c must complete
the native representation investigation (including FMPL residual bits,
unrounded ADD/SUB, full exceptional domains and supporting instructions)
and historical documentation before fixing C double storage/precision.
Next: F1c.

#### F1c progress and conclusion, v65-v70 (2026-12-04)

F1c CLOSED within the bounded machine-semantics and representation
feasibility domain. See pdp10-doc/TOOLCHAIN/
GCC-PDP6-NATIVE-DF-REPRESENTATION-20261204-V70.MD for evidence,
algorithm descriptions, footprint/timing comparison and constraints.
The completed F1 characterization does not qualify a compiler release.
New permanent testkit fixtures: fam-v65, fp-support-v65, df-limbs-v67,
df-digit-v68, df-rounded-v69, df-profile-v70 (all registered manually).
AAP and SIMH pass 6192 ADD/SUB/MUL cases (v65), 1920 address/seed cases
(v66), 1232 FDV cases (v66), 768 FSC/shift cases (v67), and 640 FDV EA
cases and 128 original long-result cases (v67). FAM and FDT use shared
Type 166 EMNF; FSC and shift boundary corrections complete. KA/KI/KL/KS
preprocessed CPU source identical to original 264563e; not full runtime
regression. 136 four-MUL and 124 native DIV cases, 284 digit estimates,
384 rounded normalized quotient cases, 1708 signed canonical full
MUL/DIV cases pass per backend; all 108 v69 DXRs match. Independent
reference checks and preserved callee-saved ACs/SP. v70 timing: 121/122
words for MUL/DIV at both 54 and 62 bits vs 277/216 installed portable
words. 62-bit sample average 613796/694436 ticks vs 3521014/7768093.
Retain canonical 62-bit D-compatible storage, with architecture-selected
native arithmetic. No new floating ABI split solely for instruction use.
No physical hardware, exhaustive raw operands or fresh full F-67 manual
retrieval. Full ADD/SUB optimization, noncanonical runtime equivalence,
raw72 integration, actual archive selection, compiler folding/lowering,
full costs and cross-profile acceptance remain F2-F9. No GCC code or
production installation changes. F1 CLOSED; F2 next.


#### F2 result, v71-v73 (2026-12-04)

F2 CLOSED in the focused architecture/ABI domain. Shared canonical CPU
name/capability table in pdp10-cpu-names-v71.h. Driver normalizes and
retains the last value per CPU option before specs/multilib selection;
cc1 validates the same names. Explicit -march and -mtune independently
override -mcpu defaults irrespective of ordering. CPP gets a single
architecture macro (including all existing aliases and SC/KL profiles).
Unknown effective names fail instead of silently selecting the base.
Retire -mpdp6-float; reject it (and its negative spelling) at the driver
and as unsupported in direct cc1. Reject explicit -mgfloat with native
166, even if a trailing -mdfloat appears (existing sticky G policy).
Other G-format, KA10/no-float policies unchanged. Existing
TARGET_166_NATIVE remains the selector; no new option, runtime switch,
constant encoding, float.h or floating ABI metadata. Native/portable
still use the existing helper members pending F5/F6.

F2 ABI probe found a pre-existing compiler defect: full-word address
unit (36 bits) was mistaken for a double/long-long storage extent
(72 bits), and ordinary native scalar record classification excluded
these fields and REAL_TYPE. Static member pointers and offsetof after
a double were one word short; static record constructors also added
an extra tail-padding word. v73 uses actual multiword scalar extents
in initializer and expr helpers, and declared native layout for
ordinary real/integer records and qualifying word-aligned native
subrecords/arrays. Packed/non-native field paths retained. No guest
or header workaround; DOBJ/DARC unchanged.

Private build and strict regressions: 162 architecture/alias cases
and 162 byte-identical canonical assembly controls vs v59, 24 bad
option/phase diagnostics, 32 mixed native/base TU ABI executions
(71/72, O0/O1/O2/Os, both directions, AAP/SIMH; identical paired DXRs).
Native double = 8 9-bit bytes, alignment 4 bytes, 62 significant bits;
float = 4 bytes, 27 bits. Default regparm=4; pair returns AC1:2,
ordinary arguments/stack/varargs unchanged. Multiword member and v61d
adjacent regression each 48/48 (base and native PDP6, KA10/KI10/KS10,
both ABIs, four opt levels); existing 48 negative diagnostics pass.
Testkit 741 scripts and inventory 2697 matrix sources, 595 special
entries, zero issues; corrected pre-existing das-relative-layout-v46
manual execution profile (not a DAS code change). New fixtures
arch-v71 and multiword-member-v72 registered; new semantic source
registered for qualified GCC profiles. Permanent result:
pdp10-doc/TOOLCHAIN/GCC-PDP6-ARCH-ABI-20261204-V73.MD.

No production installation, commits, pushes or new libgcc members.
F3 next: audit D-compatible constants/folding and scalar Type 166
hardware rounding (including nonideal historical results), do not
invent a second DF representation. F4-F9 and Task G remain open.


#### F3 result, v74-v78 (2026-12-04)

F3 CLOSED in the bounded canonical finite domain. Keep the existing
27-bit SF and 62-bit D-compatible DF formats, without an alternate
encoding or ABI. Shared real.c repairs remove the inappropriate denormal
rounding shift at the minimum exponent, perform exact decimal conversion
using 40 integer and 192 fractional decimal places plus sticky, and
round software DF arithmetic directly to 62 bits. Out-of-range literal
conversion is deterministic (flush below minimum, saturate above maximum),
not a claim of hardware exceptional arithmetic equivalence. Correct the
five-element packed output initialization and exact DBL_EPSILON (2^-61).
Native SF folding follows Type 166 FAT/FMT/FDT/EMNF, rather than ideal
nearest-even arithmetic. Strict native SF tree/RTL identities and exact
reciprocal substitutions are restricted where the hardware changes
finite boundary results; portable/unsafe-math policies retained.

Final private v78: 5988/5988 exact assembled constant checks each on
PDP6, base and KA10; 3016/3016 finite real-to-integer constant casts.
156/156 guest configurations (78 identical paired AAP/SIMH DXRs):
1380 SF arithmetic cases (both ABIs, four opt levels), 336 directed DF
cases (both ABIs, O2), 400 native SF identity cases and 409 DF literal
return cases (both ABIs, four opt levels). 29824 folded/runtime operation
comparisons and 6544 additional DF literal returns across both emulators.
162 architecture assembly controls identical to v73. Testkit ownership
744 scripts; inventory 2697 matrix sources, 598 special tests, zero issues.
No target runtime changes or new storage. C++ header correction not built.
Exceptional arithmetic flag equivalence, noncanonical operands and full
later CPU qualification not established by F3. F4 next: native movement,
comparisons and runtime conversions, including DF-to-SF rounding and both
integer ABIs. F5-F9 and Task G remain open. No production installation,
commit or push. Permanent result:
pdp10-doc/TOOLCHAIN/GCC-PDP6-CONSTANT-FOLDING-20261204-V78.MD.

#### F4 result, v79-v85 (2026-12-04)

F4 CLOSED for the canonical finite PDP6 domain. Replace DF-to-SF word
truncation with a shared independently extracted nearest-even assembly
helper (23 text words including literals, zero data/BSS/local stack,
no calls). It ignores the redundant continuation sign and saturates
rounding overflow consistently with F3. Correct narrow unsigned SF/DF
casts: mask the narrow value, install exponent 0233, normalize by
FADRI 0; FSC does not normalize on Type 166. Select existing exact
unsigned DI helpers directly for native71 as well as raw72.
No alternate representation or user option.

Final v83 compiler, v85 archives: 752/752 native integer conversion
runs, 143048 conversions; 160/160 pair operation runs, 613 distinct
pairs. Final narrowing 1714 patterns, 224/224 PDP6, 224/224 base,
112/112 KA10, 112/112 KI10 runs; 6856 direct helper calls with register
and stack preservation and link replay. 48/48 compact semantic
regression runs. All paired PDP6 executable images identical.
Base integer controls 188/188; KA10 94/94. KI10 82/94: the unchanged
hardware DFAD normalization path clears the low sign for negative
integer conversions. Minimal -1 witness yields 576400000000:000000000000
rather than canonical 576400000000:400000000000, identical v78/v83
assembly and observation. Record for KI10 hardware representation audit;
no simulator change or unsupported canonicalization assumption made.

Three registered special regressions and ordinary semantic matrix
case gcc-pdp6-conversion-rounding-v84.c. Ownership 747 scripts;
inventory 2698 matrix sources, 601 special entries, zero issues.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-CONVERSIONS-20261204-V85.MD.
F5-F9 and G open; private staging only, no install/commit/push.

#### F5.1 result, v86-v87 (2026-12-04)

Native MUL/DIV source pdp10-166-df-muldiv-v86.s is included by libgcc1.s
with distinct L_166_muldf3/L_166_divdf3 selectors. Actual separately
extractable canonical helpers staged in private archives only; other
members unchanged from v85. No architecture-aware selection until F6.
Shared source, separate assembled members; six callee-saved ACs, direct
product or two quotient digits, no static temporaries/dependencies.
MUL 277 -> 112 words, DIV 216 -> 116 words; combined 265 words saved
(53.8%). Same footprint in both integer ABIs. Twelve matched AAP V2
inputs per member and ABI: mean MUL ticks 3521126 -> 555612, DIV
7766363 -> 663559. Stack sentinel high-water writes 38 -> 8 and
22 -> 8 words; sample lower bounds, native source bound eight words.
33888/33888 direct calls, 272/272 guests, 136 identical paired DXRs,
independent archive extraction and image replay, preserved AC10-16/SP.
28/28 compiler-generated directed DF guest configurations. Zero and
zero divisor return zero; normalized finite magnitudes, exponent wrap,
nearest-even and both redundant continuation sign states qualified.
Arbitrary noncanonical magnitudes remain F5.3. F5.2 ADD/SUB/NEG next.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-NATIVE-MULDIV-20261204-V87.MD.
Testkit ownership 749 scripts, 2698 matrix sources, 603 special entries,
zero audit errors. No production installation, commit or push.

#### F5.2 result, v88-v91 (2026-12-04)

Native ADD/SUB/NEG source pdp10-166-df-addneg-v88.s, included by
libgcc1.s with L_166_adddf3 or L_166_negdf2. ADD/SUB shared 132-word
member (302 before); NEG independently extractable 29 words (46
before). Both ABIs, zero data/BSS/dependencies. Two callee-saved ACs
for ADD/SUB, no saved ACs for NEG. Normalize decoded magnitude, sort
by exponent and magnitude, align by native combined shifts with
sticky, round once to nearest even; preserve sticky on carry shift.
Exponent wrap and redundant continuation sign handling unchanged from
F5.1. Selected noncanonical fractions and zero included. No claim of
processor status flag equivalence; ASHC/ADD may affect integer flags.

35728 direct calls, 288/288 guest configurations, paired DXRs and
independent link replay. Adjacent compiler-generated 28 arithmetic
and 160 pair-operation runs pass. Native 12-input AAP V2 matched
mean ticks 605693 ADD, 513531 SUB, 108217 NEG. Stack high-water writes
4/4/1 (source bounds including return), portable 16/16/1 on sample.
Native complete arithmetic suite now 389 words, down from original
841 (452 words saved, 53.7%). No architecture-aware selection yet.

Portable softdf carry normalization discarded bit zero, incorrectly
turning above-halfway into a tie. Confirmed old result
202400177777:377777777776 instead of 202400177777:377777777777 for
201777777777:377777777774 + 170400000000:000000001003 on both emulators.
Fix in pdp10-softdf.c preserves sticky during right normalization.
Rebuilt portable member 306 words, both ABIs; corrected portable
suite 845 words. 152 native + 152 corrected portable carry-specific
runs, 18880 calls per archive combination. Compact semantic regression
48/48 corrected, 24/24 intended old failures. Portable 28/28 adjacent
DF runs. Repaired portable means 1552059/1336558/148344 ticks; native
speedups 2.56x/2.60x/1.37x on sample only. No hardware timing claim.

Permanent regression gcc-df-add-sticky-v91.c and manual scripts
native-addneg-v88/addneg-profile-v89 registered. Inventory 751 scripts,
2699 matrix sources, 605 special entries; zero issues. Permanent
result: pdp10-doc/TOOLCHAIN/GCC-PDP6-NATIVE-ADDNEG-20261204-V91.MD.
F5.3 next: arbitrary noncanonical MUL/DIV domain and mixed-operation
qualification, useful native long-result instruction review.
No production installation, commit or push.

#### F5.3 result, v92-v94 (2026-12-04)

F5 CLOSED in the software arithmetic result-bit domain. Native MUL/DIV
normalize any nonzero decoded fraction before arithmetic, retain signed
exponent until packing, and return zero for zero fractions/divisors.
The original normalized-input kernels and both portable MUL/DIV C
members lacked this normalization; fixed in both paths. Portable
ADD/SUB now normalizes before alignment, fixing noncanonical
cancellation. Witness 201000000000:000000000001 minus
104400000000:000000000001: old 703400000000:400000000000,
correct 770400000000:400000000000 (AAP/SIMH). Native NEG and ADD/SUB
unchanged. Full native text 395 words (132/29/115/119), final portable
903 (327/46/295/235); no static data/BSS or dependencies. Six words
added to native v88, 508 fewer than corrected portable (56.3%).

254064 direct calls, 2016/2016 guest executions: native original
MUL/DIV 33888, native/portable noncanonical 47648 each, native
cancellation 35136, portable ADD/SUB/NEG 70864, portable carry 18880.
Paired native machine DXRs identical and independent link replay.
Mixed C SF/DF/DI arithmetic 96/96 native and 96/96 final portable,
61440 intermediate checks; compact noncanonical helper case 48/48.
Both integer ABIs and all four optimization levels for C matrices.

Final matched AAP V2 12-input mean ticks native/portable:
ADD 605693/1616518, SUB 513531/1401017, NEG 108217/148344,
MUL 584787/3589137, DIV 692694/7839492. Stack writes 4/4/1/8/8
vs 16/16/1/38/22; identical model results both ABIs. Native stack
bounds include return words. No hardware timing claim.
Raw F1 model long-result SF-input exact DF matches FADL 214/230,
FSBL 212/230, FMPL 93/192, FDVL 90/224; not valid as general DF
operations. No specialized shortcut or inline duplication added.
Runtime exponent wrap and zero-divisor-zero are preserved explicit
helper policies. Out-of-range C arithmetic and physical FP flags
are not promised equivalent to folding/hardware; no new fenv ABI.
Noncanonical arithmetic helper inputs are accepted, not a second C
storage format or a promise of noncanonical compare/cast semantics.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-ARITHMETIC-DOMAIN-20261204-V94.MD.
Expanded direct regression defaults, new mixed script and compact
semantic case gcc-df-noncanonical-v94.c registered. Inventory 752
scripts, 2700 matrix sources, 606 special entries; zero issues.
Native and portable archives still private, F6 architecture-aware
selection next. F6-F9 and G open; no production installation,
commit or push.

#### F6.1 result, v95-v96 (2026-12-04)

User decision: architecture-specific static linking only; no runtime
processor detection, two resident implementations or dispatch code.
Canonical march=166 (pdp6 alias) selects pdp6/libgcc.a, plus raw72
subdirectory when requested. Default/base and other architectures
retain portable archives in . and raw72. Effective mcpu default is
materialized as march only absent explicit march; tune-only neutral.
Missing required multilib or archive is fatal, not cross-variant
fallback. No additional target option or floating ABI tag.

Normal GCC multilib generation and mklibgcc rules build exactly one
arithmetic implementation per archive; generic LIB2ADD_EXCLUDE mirrors
existing per-directory assembly exclusion. Standard install-libgcc
installs four byte-identical build outputs to a private destination.
Build script checks all four staged archives and installs native
assembly include sources. Stale generated specs required normal
specs target regeneration; rebuilt driver and specs agree.

57/55 members (native71/raw72), 65 public symbols each. Arithmetic
395 native vs 903 portable words; exact v94 arithmetic and narrowing
member identity. All portable members identical to v94; native raw72
all identical to v92; native71 only __addvdi3 (76 -> 72 words) and
__subvdi3 (82 -> 80) differ among other members. Trapv 768/768 passes.
p10run queries libgcc with the same machine-derived architecture and
extra options as compilation; shared raw72 libc still selected from
portable raw72 directory, no library duplication. F7 owns later libc
qualification. Assembly inputs require appropriate explicit architecture
when machine default differs, as for the portable PDP6 control.

162 architecture selections, 24 expected rejections; 192 mixed
arithmetic guests (96 native, 96 portable), 61440 intermediate checks.
New static multilib test 8 GCC/direct-link identical images plus 4 old
compiler object links, 24 guest runs, 8 incompatible-ABI rejections,
2 missing-native archive rejections. Independently reconstruct linked
image; exactly one arithmetic body plus required startup member.
Relocated-tool checks all four links; prior multilib v39 selection
5/5 compiled ABI probes pass. Standard install-libgcc only, not full
fresh production install. F6.2 remains open: older raw72/software DF
cost/replay fixtures still assume old archive layout, and complete
partial-link and legacy object checks remain. No install/commit/push.
Permanent build/selection result: pdp10-doc/TOOLCHAIN/GCC-PDP6-STATIC-MULTILIB-20261204-V96.MD.

#### F6.2 result, v97-v99 (2026-12-04)

F6 CLOSED for the supported static link/install contract. No production
source change from F6.1, same private standard-built v95 compiler and
four archives. Update legacy raw72 division/float/runtime/cost, softdf,
DF cost, native archive replay and ordinary semantic runner to select
and independently audit the intended architecture/ABI. In particular,
base assembly executed on PDP6 must not silently use native libgcc.
Historical softdf-v43 expected results reproduced pre-F5 alignment and
rounding defects; retain physical input inventory, use independent
exact rational nearest-even oracle with helper exponent wrap instead.
Keep historical portable cost sampling explicitly base until F8.

Raw72 division 16 direct + 20 compiled, float 20 compiled, runtime
52 direct, constant arithmetic 20, DF cost compiler 24, softdf 232
(28080 direct arithmetic calls), all pass. Runtime ABI v30 28/28
(852 calls), tables v32 2/2. Checked archive v31 768/768 with correct
base/native selection, libc 21/21; v39 42/42 neutral libc controls,
both ABIs. Ordinary semantic matrix 16/16, eight each correct archive
path. No full later-CPU or complete legacy-suite sweep claimed.

Object ABI v40: 101 command checks, tagged/untagged image identity,
DOBJ2A/3A host extended relocation controls, integer ABI mismatch and
MRES tag preservation. Expanded v96 fixture: 12 links (including four
old compiler objects), 24/24 guests, four GCC/DLINK byte-identical MRES
packages with independent member/image replay, twelve incompatible ABI
rejections, two missing-native archive rejections. Generic GNU -r not
implemented by DLINK; all four requests reject without output. Do not
introduce a general partial linker as part of this task. Supported
closed relocatable MRES packages retain selected arithmetic and ABI.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-STATIC-LINK-20261204-V99.MD.
Inventory 753 scripts, 2700 matrix sources, 607 special tests, zero
issues. F7 floating-dependent libc/optional library integration next;
F8 prices and F9 fresh full private build/integration remain open.
Future shared-library load-time CPU selection separately deferred in
DAIMOS TODO.MD P7. No production install, commit or push.

#### F7.1 result, v100-v102 (2026-12-04)

Rebuilt optional formatter v1/v2/v3, native71 DAIMOS console adapter,
math floor/pow/errno and raw72 heap using ordinary build scripts and
canonical KCC source checkout. Every rebuilt archive and assembly file
byte-identical to previous portable outputs (10 archives, 14 assembly
files). Retain one optional build per integer ABI, no processor-specific
copy. Shared arithmetic representation; formatter v1/v2 integer-only,
v3 full finite D-format output; math uses link-selected DF helpers.
Native71 console adapter remains native71 only. Raw72 OS support is
not inferred from raw72 freestanding optional library qualification.

Updated optional-v46 direct archive fixture to select the intended
libgcc independently of common freestanding archive location, both
AAP/SIMH on exactly the same independently replayed linked images,
all four optimization levels. 40 native + 40 portable configurations
(160 guest runs), all pass; 20 negative links per selection rejected.
Initial AAP subset 60/60 and 40 negative links also passed. Math
independent member extraction 4/4; stdio v1/v2 archive extraction
and 12 existing script negative controls pass. No changes to canonical
library C/assembly sources needed for this milestone.

DAIMOS userland/Makefile queries libgcc with GCCFLAGS and rejects
missing archives. Boot KCORE query uses matching GCCFLAGS for GCC
builds, retains portable archive for KCC builds; fail on query/file
error. Existing unrelated boot/module-table edits preserved. Userland
make database resolves all four GCC archive combinations; actual
native71 init and KCORE fresh links for base and PDP6 pass. New
DAIMOS testkit test-daimos-gcc-static-libgcc-v102 records exact archive
argument to real DLINK, 4/4 PASS. No complete guest boot or raw72 OS
qualification claimed. Use a fresh build tree after changing compiler,
architecture or ABI; existing make rules do not invalidate every object
on GCCFLAGS changes.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-OPTIONAL-LIBRARIES-20261204-V102.MD.
F7.2 next: mixed TU floating varargs, conversions and public headers;
F7.3 DAIMOS-specific formatting and console interfaces. F7 not closed.
F8-F9 and G open; no production installation, commit or push.

#### F7.2 result, v103-v105 (2026-12-04)

Independent archive replay and identical DXR execution on AAP/SIMH:
32 separately compiled caller/bridge configurations, both base/PDP6
architecture directions, native71/raw72, O0/O1/O2/Os. 64/64 guests
pass on the final corrected-header prefix, 45 finite SF/DF pairs per
guest (2880 rows). Check narrow argument promotion, SF->DF physical
words, interleaved full-width unsigned DI and pointer arguments,
forwarded va_list into actual vsnprintf, exact Decimal output and
truncated buffer bounds, exact rational floor, pow range/domain errno,
and public SF/DF limits. Retain the F7.1 broader formatter and math
fixtures. No claim of universally correctly rounded pow or support
for arbitrary noncanonical math inputs. No new long-double ABI.

Shared KCC-private conversion inventory: core native71 DI member
116 words (2 exports), FP36 member 168 words (6 exports), signed DF
member 32 words (2 exports, depends on FP36). All untagged, no data
or BSS, byte-identical KCC/GCC common archive copies. Raw72 core
excludes the native71 DI member; optional KCC private conversion
archives are not installed in the raw72 view; no KCC-private exports
in any libgcc combination. 1417 canonical in-range operand vectors,
56 actual links and 112/112 guest executions, 5668 exact conversion
calls including AC10..AC16 and SP preservation. No shared conversion
source changes or retagging. Untagged members do not themselves
promise raw72 compatibility. GCC conversions already qualified F4.

Header defect: FLT_DIG 8 -> 7, D-format DECIMAL_DIG 18 -> 20;
C++ single precision digits10 declaration 8 -> 7. G-format
DECIMAL_DIG formula 17 -> 19, not a G-format runtime qualification.
Exact counterexamples: 9.9999997f rounds back to 9.9999996 at eight
significant digits; 1+2^-61 formats as 1 at nineteen digits and
1.0000000000000000004 at twenty, with exact decimal parse back.
KCC header already correct. Fix Makefile stmp-int-hdrs dependency on
selected target float header; normal header build regenerates it.
Existing disabled LDBL declarations remain disabled, C++ target
library itself not rebuilt. No libgcc or optional archive changes.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-LIBRARY-ABI-20261204-V105.MD.
Testkit 755 scripts, 2700 matrix sources, 609 special entries, zero
issues. F7.3 next: DAIMOS formatter/console ABI and migration. F7,
F8-F9 and G remain open. No production install, commit or push.

#### F7.3 result, v106-v108 (2026-12-04)

F7 CLOSED for existing supported library interfaces. DAIMOS libc
printf/sprintf retains explicit %.0f/%.0F, optional GCC console v1
retains integer formatter v2, optional buffered v3 remains separate.
No feature extension, duplicate formatter, runtime dispatch or BC
change. DAIMOS dformat-f0-v33.s accepted exponent <=35 despite its
published unsigned 36-bit magnitude contract. Correct limit to 36;
AOJE rejects rounding carry beyond 2^36-1 instead of wrapping to zero.
TEXT remains 95 words, DATA/BSS zero, same calling convention and stack.
Test canonical positive/negative 2^35, 2^36-1, overflow at 2^36-0.5,
2^36 and ties-to-even. No KCC compiler or common library body changes.

Fresh real DAIMOS libc archives built separately with KCC, GCC base
and GCC PDP6. New daimos-testkit test-daimos-float-libc-v107: nine
caller/library pairs, two optional console links, actual boot and
login on corrected Type166 SIMH, all 11/11 guest probes pass. Verify
actual printf/vprintf/sprintf/vsprintf/converter exports and selected
libgcc helper symbols for dynamic GCC DF arithmetic. Compile-time
caller/library architecture selects native static archive if either
is PDP6; otherwise portable. Same compiler owns va_list forwarding;
no cross-compiler va_list layout claim. Check actual native syscall
console output and exit status; no substitute recording sink.

Initial guest 11/11 pass; expanded test edit accidentally shortened
raw octal literals (9 failures at first check); restore from exact
rational oracle and rerun 11/11 with dynamic arithmetic. Initial
SDL environment stall resolved by normal headless video/audio drivers
and isolated media; no guest boot change. Three old formatter scripts
now query libgcc with matching march=pdp6; syntax checked, not rerun
individually. Other legacy OS test scripts not migrated wholesale.
Fresh build tree when compiler/architecture/ABI changes remains required.
No raw72 OS, full later-CPU or C++ qualification implied.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAIMOS-FORMAT-20261204-V108.MD.
F8 cost calibration next, F9 final clean integration and G open.
No production install, commit or push.

#### F8.1 result, v109-v110 (2026-12-04)

Reprice actual native and corrected portable arithmetic members using
existing v42 exact-rational matched-call/control fixture, selected
archive independently audited. 257 canonical/in-range samples per
ABI/implementation (56 ADD, 56 SUB, 56 MUL, 55 DIV, 34 NEG), 1028
matched pairs, 2056 guest executions, all pass. Complete AAP V2 opcode
histograms reconcile. Both integer ABI totals identical. Generated
separate native/portable v109 headers, regenerated byte-identically
from saved sample JSON. Native sample maxima ADD536374 SUB1366245
MUL647784 DIV798955 NEG117951; portable ADD1424921 SUB3658662
MUL3795223 DIV9182342 NEG154148. These are sample estimates, not
worst-case bounds. The two MOVE/POPJ matched-control body and PUSHJ
prices use the existing v42 nominal correction convention. Preserve
historical v43 estimates for non-bare environments; native choice
requires the bare target and effective march=166, not mtune alone.
Retain existing register copy and guarded memory/constant load
allowances. Size-mode and unsupported comparison/conversion costs
unchanged; no new DF inline expansion or runtime body changes.

Final v110 cc1, previous v105 and intermediate v109: each 24/24 compiled
arithmetic cells (257 exact results per cell), byte-identical assembly
and DXR, aggregate resident 72146 words and AAP 8897658636 ticks per
build. 32/32 KA10/KI10/KL10/KS10 assembly-only comparisons identical
between v105 and v110. Four libgcc archives unchanged. Fresh v87/v89
profiles of normal-built archives reproduce v94 call-inclusive means
and stack sentinel observations exactly: native 4/4/1/8/8 vs portable
16/16/1/38/22 words for ADD/SUB/NEG/MUL/DIV. Native arithmetic TEXT
395 vs portable 903 words; count ADD/SUB shared member once. No new
code-size or runtime performance gain from repricing alone claimed.
Initial native fixture assertion incorrectly referenced portable archive;
fixed before successful measurement. Full natural RTL price use across
all forms and composed costs remain open; historical sample maxima not
universal, and later-CPU execution not retested here.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DF-PRICES-20261204-V110.MD.
F8.2 conversion/comparison and size/address pricing next; F8.3
composed resident/stack and Task G inventory remain open. No production
installation, commit or push.

#### F8.2 result, v111-v114 (2026-12-04)

Actual static helper measurements: 18 conversion/comparison entries,
782 matched exact call/control pairs (1564 AAP executions) before and
again after the runtime improvement. Independent DOBJ/DARC/DXR replay,
physical results, preserved registers/SP and model histogram checks.
The generic __fixunsdfsi performed DF subtraction to handle the upper
unsigned half, extracting the signed conversion, comparison and DF
arithmetic. The existing signed magnitude extraction handles all 36
bits directly in the representable unsigned domain. Bare DOBJ exports
__fixunsdfsi and __fixdfsi at the same entry in libgcc1.s; exclude the
old generic member. No extra instructions, DATA or BSS, no arithmetic
helper dependency. Isolated extraction 216 native / 411 portable ->
40 words; sample maxima 1266079 / 2896005 -> 123180 ticks (both ABIs).
Signed conversion body unchanged, C defined conversion domain only.
All four normal-built archives lose one member (57->56 or 55->54),
65 exports preserved, all unaffected decoded objects identical.

Five measured inline forms: unsigned QI/HI->SF 19878 ticks (3 words),
unsigned QI/HI->DF 23629 (4), SF->DF 13147 (3). 225 exact matched
pairs, 450 AAP executions; reproduced on final compiler. Generated
pdp6-inline-float-prices-v113.h matches the measurements. Price these
forms through RTX_COSTS and existing speed-active guard, bare D-format
only, ordinary SET expression, register inputs with possible MOVE,
or guarded SF full-word memory load with existing address allowance.
Volatile/unsupported addresses, packed/narrow memory and other
conversion modes retain fallback. Size-mode and non-bare policy
unchanged. Wide casts and nonzero DF comparisons lower to calls before
this hook, not fabricated inline prices; SF comparison model retained.
__cmpdf2: 15 words, sample max 40997 call-inclusive ticks; narrowing
23 words, 108144 ticks. No whole-member cost charged per call site.

19 independently compiled function forms, two architectures, two
integer ABIs, four opt levels = 304 DOBJ inventories with literal
words, relocs, imports and independently replayed resident sections.
v112/v114 all 304 assembly outputs and inventories identical (sum
5140 linked words across separate functions). Native71 O2 isolated
unsigned cast 2 caller + 40 helper words; nonzero DF register comparison
5+15, literal 8+15, indexed 11+15; zero sign comparison 2 words with
no helper. SF widening 4 register/5 memory/6 indexed words including
return and surrounding code. No new size gain from price adapter alone.
Final v114 compiled conversions 94/94 (35762 checks); DF pair suite
80/80 paired batches (9808 cases), AAP and SIMH. Static multilib 12
links, 24 guests, four MRES packages, 12 ABI, four unsupported -r and
two missing archive rejections. Native arithmetic TEXT stays 395 vs
portable 903. Testkit fixtures v111/v113 registered, static multilib
asserts shared conversion member. No blanket later-CPU regression
or natural optimizer consumption of every form claimed. F8.3 retains
composed resident/stack measurements, actual hook-use inventory and
final policy review. F9 clean-build integration and G remain open.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-CONVERSION-COST-20261204-V114.MD.
No production install, commit or push.

#### F8.3 result, v115-v117 (2026-12-04)

F8 CLOSED within the bounded Type166 cost domain. No production source
or archive changes beyond v114. New composed-cost-v115 runs independent
mixed SF/DF/DI arithmetic, measurement casts and combined programs,
separately compiled, exact rational vectors, v110/v114, base/PDP6,
both ABIs and O0/O1/O2/Os. 96 real links, 192/192 AAP/SIMH executions,
identical paired DXRs and independent symbol/relocation/archive replay.
Each workload uses 16 input rows (combined uses both sets), 10 mixed
intermediates or 3 cast results per row. Full resident sections and
unique archive extraction recorded, 128 sentinel stack words reserved;
observed high water is a lower bound, not a proven stack requirement.
For all 24 current native/base pairs, native TEXT/ticks no greater.
Native71 O2 current mixed TEXT 1194 vs base 1702, BSS30 each,
stack33/63, ticks 99281859/280767397. Cast pipeline TEXT287 each,
BSS11, stack15, ticks16909986 each. Combined TEXT1478/1986,
BSS39, stack34/64, ticks116172066/297643352; DATA0 excluding stack.
Native combined saves 508 TEXT words, 2.56x modeled speed. v114/v110
unchanged mixed, cast saves 176 native/371 base TEXT words, observed
stack 6/18 words, combined saves 29 TEXT words across every ABI/opt
cell (all arithmetic already extracted), no observed stack difference.
No code growth from cost-only adapter claimed. Preserve size policy;
charge per-call instructions/literals/copies, one-time archive closure
once, stack separately. Do not equate modeled ticks with hardware.

New floating-price-hooks-v116 observes actual unmodified debug cc1
with GDB. 16 natural traces and 384 synthetic price/fallback checks
pass. Both integer ABIs, native O0/O1/O2/Os, portable O2/Os tuned166,
KA10 tuned166 and PDP6 tunedKA10. 474 successful price evaluations;
all five DF arithmetic operations and all five inline conversion
forms reached naturally at O2, both active architecture selections;
SF memory/reg widening and SF comparison observed. Correct distinct
native/portable prices, disabled size/other CPU/incompatible tune
profiles no speed-hook entry. Synthetic probes verify copy/core-load
allowances, unsupported and volatile/unaligned fallback, early-lowered
calls not falsely priced. Initial synthetic harness used a debugger
register name as a variable and default memory attribute encoding;
fixed with unique variables and explicit 18-bit alignment. No target
compiler failure. Natural reachability only for these finite inputs.

New source-form supplement in pdp10-testkit manifests/
PDP6-GCC-FLOAT-FORMS-20261204-V117.json, reproducible by
inventory-gcc-pdp6-floating-v117.py, byte-identical replay. 24 source
hashes, 240 lexical source candidates, 158 emitted assembly files,
38 emitted mnemonics with lexical operand shapes, 85 executed numeric
opcodes, all have historical direct samples. Unique archive member
inventory, natural hook traces, reviewed bounded/context/excluded
floating forms. Lexical names not proof of actual operand residency;
numeric opcode sample not proof of all address forms. Keep historical
V11 review and supplement it, not claim Task G closed/deployment ready.
760 scripts, 2700 matrix sources, 614 special entries, zero issues.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-COMPOSED-COST-20261204-V117.MD.
F9 next: fresh private build and focused integration; Task F remains
open until F9 acceptance. Task G current source-based review remains
open. No production installation, commit or push.

#### F9 result, v118-v120 (2026-12-04)

Task F CLOSED for the supported bare Type166 canonical D-format ABI.
Two independent empty-directory normal C compiler builds/installations,
v118 with autotools regeneration and v119 after a driver-only fix.
Neither destination inherited old GCC code, headers or libgcc. All four
normal-built installed libgcc archives, all freestanding archives and
float.h byte-identical to qualified v114; v119 cc1 TEXT, DATA and
relocated read-only data identical to v118, ordinary rodata differs
only in nine configured path characters. Bootstrap DAS/DLINK/KCC/AAP
and corrected SIMH retained, p10run rebuilt from current source.

Fresh v118 exposed relocated driver fallback to original configured
libgcc despite a missing selected archive in the relocated tree.
Fix bare compiler-owned libgcc search with dedicated libgcc_prefixes:
active explicit/relocated GCC_EXEC_PREFIX or configured root and
explicit -B prefixes; no ordinary startfile/LIBRARY_PATH fallback.
Other startfile search unchanged; architecture and integer ABI
selection remains strict. Fresh v119 rebuild passes 12 actual driver
links, 24 guests, four MRES packages, 12 incompatible ABI and four
unsupported -r rejections, eight missing archive rejections covering
all four variants with/without LIBRARY_PATH, eight explicit overrides
(-B and GCC_EXEC_PREFIX). Relocated tool selection PASS. 162 alias/ABI
selection and identical assembly controls, 24 invalid-option phase
rejections, 32 mixed architecture guests PASS on both clean builds.

Focused v118 arithmetic/constant tests: 5988 constant cases per arch
PDP6/base/KA10, all pass; v77 78 paired batches (156 guests), SF22080,
DF1344, identity6400 and pool6544 exact observations. v37 272 helper
batches, 8430 direct calls per backend, 20 compiled cells x768 checks;
v43 232 batches, 3510 calls per ABI/backend, all pass with later CPU
KA10/KI10 controls. v40 101 tagged/untagged command checks pass;
v103 32 real links, 64 guest runs, 45 finite rows each pass. These
suites use v118; the v119 driver fix leaves cc1 executable sections
and installed archives unchanged. Both clean builds pass 24 compiled
arithmetic cost cells x257 exact results. Final v119 composed 48
links/96 guests reproduce v114 and v118 DXRs and every section/stack/
timing record byte-identically; 16 natural traces/384 synthetic cost
checks pass. v39 five compiled ABI-selection checks pass. Installed
common core/ctype/FP36/signed DF/heap parity and split/common build,
two-view install, hardlink and missing-member checks pass on v119.

DAIMOS final v119 fresh native/portable INIT and KCORE 4/4 links and
actual SIMH boot, 11/11 mixed KCC/GCC formatter/console probes PASS.
Initial isolated prefix omitted platform headers and then KCC headers;
restore bootstrap headers/runtime, no guest or compiler workaround.
No change to DAIMOS raw72 boundary. Preserve prior unrelated dirty OS
changes. F8 native TEXT/stack/cost savings retained, no target code
change from the driver fix. No production installation, commit, push.

Reconcile F8 source supplement: manifests/
PDP6-GCC-FLOAT-FORMS-20261204-V120.json regenerates byte-identically;
only source_sha256 field differs from V117 (gcc.c). All 85 observed
numeric opcodes have direct samples, but no all-address-class or
assembler-rewrite proof. Keep historical V11 and V117. Task G remains
open: full current source-bound ledger and deployment gate, including
unsupported/disabled/other CPU branches. G-format execution, C++
library, later-CPU physical sign/DF compare discrepancy and full
cross-processor regression remain separate; no noncanonical cast or
comparison contract, no hardware timing or tests. No runtime dispatch.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-TASK-F-ACCEPTANCE-20261204-V120.MD.
Next: Task G, current source-based coverage and final bounded audit.

### Task G: initial source inspection and work plan (2026-12-04 v121)

Task F is closed. Task G is a finite supported-domain coverage and
deployment gate, not another full compiler sweep or an ISA extension.
Baseline: GCC HEAD 1966cc54 plus the existing uncommitted F changes;
the retained clean F9 candidate is prefix-v119 in
HOME/tmp/pdp6-task-f9-v118.pEGzwUJV. Preserve the current worktree.
The initial survey below is complete; per-alternative review is not.

#### Current source findings

| Source / evidence | Inspection result and remaining obligation |
| --- | --- |
| `gcc/config/pdp10/pdp10.md` | 8422 lines; 434 define_insn, 97 define_expand, 10 define_peephole, 27 define_peephole2 and one define_insn_and_split (`*extzv_di_mem_low9`). 698 lexical constraint alternatives in define_insn (699 including the split); 25 insn blocks call output_asm_insn. These are candidate counts, not reachable forms. Review unnamed and disabled definitions as well as named patterns, constraints, guards, output alternatives, splits and replacement RTL. |
| `pdp10.c`, `pdp10.h`, `pdp10-cpu-names-v71.h` | 21981 and 2444 lines in C and H; respectively 140 and 4 lexical output_asm_insn sites (MD: 42). `pdp10_override_options`, `TARGET_166_NATIVE`, `TARGET_71BIT`, addressing/model and tuning guards determine profile reachability. Native/base both use CPU_166, but must not be conflated. `pdp10_legitimate_address_p`, `pdp10_legitimize_address`, operand/address printers, move/byte/halfword/bitfield emitters, block expansions and branch/call/return output can introduce distinct forms independently of literal MD templates. Review frame and reorg output, computed mnemonic suffixes, assembly directives and executable literal words too. |
| `pdp10_speed_cost_v6`, `pdp10_operand_cost`, `pdp10_address_cost`, move costs, `pdp6-cost-model-v7.h` and price headers | Native/portable and inline-FP tables added by F; speed adapter is guarded and may return -1 for fallback. Retain the 32 exceptional RTL classifications and eight cost-consumer reviews from V11 where still valid; distinguish complete pattern prices, compositional costs and deliberate heuristics (e.g. branch/constant costs). Revalidate current predicates and context, not only mnemonic samples. |
| `gcc/real.c`, `fold-const.c`, `simplify-rtx.c`, `expr.c`, `config/float-pdp10.h` | F changed folding/representation/conversion paths. Review their effect on the emitted literals and RTL families; reuse F3-F5 exact-result evidence. A literal pool or jump table is not automatically executed code. |
| `libgcc1.s`, raw72 and Type166 assembly includes, `pdp10-softdf*.c`, `abort.asm`, `gcc/libgcc2.c`, `t-none`, `t-pdp10`, `mklibgcc.in` | Four static libgcc variants. Base uses portable DF; explicit 166 uses native DF members; raw72 changes integer helpers independently. Inventory actual selected build sources, preprocessor branches, generated generic helpers, exports/imports, relocations and independently extractable members, including rarely selected helpers. |
| `build.sh`, `freestanding/`, `../kcc/runtime/libc` | Common libraries have KCC source ownership; GCC-specific stdio and ABI wrappers remain local. The retained v119 GCC directory contains 20 target archives: 4 libgcc (56/56/54/54 members for base71/166-71/base72/166-72), 10 native71 optional archives (24 members) and 6 raw72 optional archives (19 members): 263 member instances by DARC header counts, before deduplication. Reconcile all payloads and variants, not just the members extracted by the old benchmark. Exclude host libiberty and duplicate KCC installation views from the GCC archive count; shared code remains in scope. |
| `none.h`, `gcc/gcc.c`, `../das/das.c`, `../daimos-tools/{darc.c,dlink.c,p10run.c}` | Normal GCC assembly uses `-c` (DOBJ), ABI metadata and static selection. DAS has separate encoding, directive/literal processing and layout-sensitive optimizer paths. Inspect `pass1_line`, `pass2_stmt`, `opt_drop_line`, `opt_move_literal_immediate`, jump/skip and memory folds; classify normal object output versus explicitly supported DXR optimization paths. Review relocation, literal pools, indexed XCT and skip barriers; do not assume every DAS optimizer runs on GCC DOBJ output. DLINK final relocation and archive extraction must be included. |
| `../pdp10-testkit/tools/{inventory-p10perf-source-v2.py,audit-pdp6-gcc-price-forms-v8.py,inventory-gcc-pdp6-floating-v117.py}` | Existing collectors count mnemonic occurrences, and audits verify retained execution, price evidence and archive/image replay. Neither enumerates every source alternative or computes the final deployment gate; the V8 audit sets deployment_ready=False unconditionally. Reuse rather than discard these evidence channels. |

Recomputed source SHA256 comparisons: V11 has 77 bound sources, of
which 16 differ (14 GCC, p10run.c and SIMH kx10_cpu.c). V120 has 24
bound sources, all matching. V120 has 240 lexical mnemonic candidates,
158 assembly files, 38 emitted spellings and 85 executed numeric
opcodes with historical direct-sample evidence; it does not establish
all operand/address classes. V11's 928-cell evidence and V120's F
evidence remain historical, not a fresh test of the combined source.
Keep both manifests immutable and reconcile each changed dependency
against its actual evidence. Do not copy old PASS status onto new hashes.

#### Subtasks and acceptance

- [ ] G2 - Review dynamic emission and lowering. Walk every reachable
  MD output/template and C/H emission site, including prologue/epilogue,
  reorg, call/return, byte pointers, packed fields, wide carries, float
  constants, control flow, block copy/fill and generic helper lowering.
  Expand computed mnemonics and distinguish instruction words from
  data/relocation records. Exit: each supported branch maps to finite
  normalized form IDs or an explicitly equivalent reviewed family.
- [ ] G5 - Close form, semantic and pricing gaps. Join G1-G4 against
  ordinary fixed forms, special formulas, exceptional RTL and F evidence.
  Normalize opcode/result variant, operand residency, immediate/literal
  vs AC/core, index/indirection depth, overlap/alias, skip/jump outcomes,
  pair/byte pointer boundaries, flags when observable, and variable
  latency domains. Review cost hooks and documented fallback policy;
  size optimization remains primary. Test only missing/changed classes
  using independent oracles, AAP modeled timing and SIMH semantics.
  Fix compiler/assembler bugs before proceeding; add focused regressions.
  Exit: no unresolved supported form or unsupported observed instruction.
- [ ] G6 - Integrate the current source-bound acceptance ledger. Version
  the manifest and audit in pdp10-testkit; bind exact source, compiler,
  DAS/linker, archive, emulator and model identities. Require inventory
  reconciliation, per-form evidence links, exact archive/image replay,
  explicit exclusions and zero unresolved supported entries. Negative
  controls: omitted form/member/rewrite, changed source or tool identity,
  unsupported emitted opcode, wrong ABI/runtime. Replace the historical
  always-false gate only with a computed finite-domain result. Exit:
  reproducible audit PASS and independently failing negative controls.
- [ ] G7 - Final candidate and deployment gate. Reconcile any fixes,
  rebuild privately as needed, verify actual selected tool/archive
  identities and targeted regression/installation controls. Record RAM
  and modeled speed effects where changed. Produce permanent completed
  results in pdp10-doc and update project status. No production install
  until acceptance and explicit deployment decision. No KA10 work until
  G is closed; full cross-CPU sweep remains deferred.

Dependency order: G0 -> G1 -> G2; G3 and G4 can proceed after G1 in
parallel with G2. G5 consumes G2-G4; G6 consumes G5; G7 consumes G6.
Any source fix invalidates affected inventory/evidence entries and loops
back to the relevant subtask. Keep tests in pdp10-testkit (DAIMOS guest
integration tests in daimos-testkit). Begin with G1, not broad new tests.
The v54 7-14 development-day estimate is historical; reassess after G1
reachability classification rather than assuming all candidates reachable.

Exclusions: arbitrary inline assembly, unsupported extended/G-format/
string/hosted/C++ features, later CPU integration, noncanonical cast and
comparison domains outside F, exhaustive numerical enumeration, formal
verification, physical machines and hardware timing claims. Supported
base/native variants share canonical D storage, not necessarily native
instruction sequences. DAIMOS remains native71; no raw72 OS promise.
Coverage requires finite reviewed forms, not every possible C program.

Planning only: no compiler, runtime, DAS, test or installation changes;
no new guest executions. DAIMOS PROJECT-STATE already records G open.
The working plan stays here until individual qualification results are
complete; permanent documentation is updated on completion.

#### G1 result (2026-12-04 v122)

Completed the structural MD inventory and direct profile-guard
classification for the current supported bare local small D-format
domain. All 575 top-level definitions accounted for, including six
metadata definitions, unnamed instructions and the implicit split.
The actual v119 genoutput and gencodes regenerate insn-output.c and
insn-codes.h byte-identically. All 570 generated rows reconcile in
order, operand and alternative counts; all 220 named codes agree.
There are 693 explicit instruction constraint alternatives (five
additional expansion alternatives) and 16 implicit output paths,
including the old-style peepholes: 709 output paths total. 584 remain
candidates and 125 are excluded by their enclosing guards.

64 initialized cc1 states match the two architecture, two integer
ABI, eight implicit/explicit tuning and two size/nonsize profiles.
The implicit tune must not be conflated with explicit -mtune=166:
the speed predicate distinguishes the NULL tune name in base mode.
355 source definitions have true guards throughout the profile grid,
127 are conditional/profile-specific, 87 are excluded throughout
(including ten literal-disabled definitions). Ten attribute profile
predicates and seven contextual attribute expressions retained.
66 context-dependent guard atoms remain deliberately unevaluated;
no unresolved direct architecture/tune/bare/size/speed guard atoms.
An enabled guard does not prove a realizable RTL operand alternative.
G2 must resolve the dynamic action branches and G5 must qualify
operand/address reachability and semantics. Non-small code models,
extended, G-format, hosted and later-CPU execution are outside this
bounded ledger; non-small local overrides have not been qualified.

Tool: pdp10-testkit/tools/inventory-gcc-pdp6-md-v122.py (registered
manual). Manifest: PDP6-GCC-MD-INVENTORY-20261204-V122.json. Ten bound
source identities; compiler and generator SHA256 identities recorded.
Three deliberately invalid generated table controls (omitted row,
altered alternatives, stale unnamed location) rejected. Ownership
audit: 761 scripts, zero issues. Two complete independent manifest
generations are byte-identical. Manifest SHA256:
79273530f0488fb3e4e70558a49ce1b6828d8608655251828cb4eada16e82e4e.
Evidence: HOME/tmp/gcc-task-g1-v122.nY1BZWAy.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-MD-INVENTORY-20261204-V122.MD.
No compiler/runtime/assembler code or installed tool change; no guest
sweep. G1 complete for inventory and direct guard classification only;
G2-G7 and deployment remain open. Next G2: enumerate dynamic emission
families using the v122 definition/alternative IDs; G3/G4 can proceed
independently on this same baseline.

#### G2 interim result (2026-12-04 v123)

- [ ] G2.3: review lowering and non-MD output. All original 106 candidate
  generated lowering functions (82 expanders, 23 peephole2, one split)
  have exact genemit bodies and call expressions recorded. After the
  v131 POP repair, all 104 surviving roots are source-family mapped
  (v132); transitive generic lowering and semantic obligations remain.
  Retained insn-emit.c regenerated byte-identically. Queue 147 direct output calls
  (143 C, four H; includes asm_fprintf) and 254 stream/label/data writer
  calls for reachability and semantic classification. These counts include
  diagnostics, inactive branches and noninstruction output.

Actual staged host DAS encodes all 187 spellings to the expected full
36-bit words at one direct numeric probe operand each. JCRY0 fixed
AC=04; 14 supported SF spellings carry the DAS historical strict-base
flag, which is not an authoritative Type166 exclusion. No semantic
execution, all-address-class or rewrite qualification claimed by this
probe. Six negative controls reject omitted/duplicate paths, unknown
mnemonic, unknown literal payload and unknown suffix operand. Two full
manifest runs byte-identical; ownership audit 762 scripts, zero issues.
Manifest: pdp10-testkit/manifests/PDP6-GCC-EMISSION-20261204-V123.json.
Tool: pdp10-testkit/tools/inventory-gcc-pdp6-emission-v123.py.
SHA256: 5f03ce24ad29ccb0a4501e75a9a7ab62f44f3d3395927c075722df1180126cf1.
Evidence: HOME/tmp/gcc-task-g2-v123.rGWcBHQT.
Permanent G2.1 result: pdp10-doc/TOOLCHAIN/GCC-PDP6-EMISSION-20261204-V123.MD.
G2 remains open. Next review the 67 unresolved dynamic roots, starting
with the shared byte/halfword/bitfield emitters, then wide arithmetic,
pointer adjustment and conditional control. Continue with lowering and
direct output review; G3/G4 can proceed independently. No compiler or
assembler implementation change, guest sweep or production installation.

#### G2.2 byte/halfword/bitfield review (2026-12-04 v124)

Completed the next bounded dynamic-emission subset: 34 additional MD
roots / 38 alternatives, through 16 shared helper families and 87
parameterized branch descriptions. The source-bound supplement records
132 output/helper/format sink expressions mapped to branch IDs and 21
additional direct printer/label calls. It retains exact C helper bodies,
operand adaptations, guarded alternatives, abort/decline dispositions,
computed halfword mnemonic stems, local POINT data and bounded IBP
repetitions. The exact16 packed logical pointer path emits a 16-bit
stream, including scratch saves/restores, selector dispatch and a
native-pointer branch. Do not equate this path with one LDB/DPB.

The staged DAS word-encoding probe accepts all 36 spellings in this
subset, five additional to V123 (CAIE, HLLE, HRLE, IDPB, ILDB). The
halfword generator's spelling envelope is conservative, not a proof
that each combination is realizable. Across V123/V124: 192 distinct
spellings / 191 numeric opcodes. An exhaustive local POINT data-word
probe passes all 666 valid (size,position) pairs, each with a direct
and indexed numeric address, 1332 cases. Compare all 36 bits of the
literal words and the referencing instruction placeholders; relocation
target linkage and instruction execution remain G3/G5 work.

G2.2 now 86/119 dynamic roots and 104/190 alternatives reviewed;
33 roots / 86 alternatives remain. Across the static and reviewed
dynamic paths, 498/584 have a template/family mapping. G2.3 remains
open. Next review the residual word/pair move and integer arithmetic
emitters, wide carries/shifts, pointer adjustment and conditional
control families. G5 must verify metadata-sensitive addressing,
operand feasibility, scratch/overlap, extension and bitstream semantics.
No new compiler bug established by these encoding tests; no compiler,
assembler, runtime, installation or guest execution change.

Tool: pdp10-testkit/tools/inventory-gcc-pdp6-bitfield-emission-v124.py.
Manifest: pdp10-testkit/manifests/PDP6-GCC-BITFIELD-EMISSION-20261204-V124.json.
SHA256: 15afb5bb6cefe16c47cf840fb8600af945816866488e1c277fdd2993ce87b9ee.
Two complete independent generations byte-identical; ownership audit
763 scripts, zero issues. Evidence: HOME/tmp/gcc-task-g2-v124.0ScogZNk.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-BITFIELD-EMISSION-20261204-V124.MD.
V122/V123 unchanged. source_complete=false, deployment_ready=false.

#### G2.2 integer arithmetic and pair movement (2026-12-04 v125)

Nine additional MD roots / 44 alternative paths reviewed, including
movsi_nocache, movdi, addsi3, native71 add/subtract, raw72 subtract and
multiply, and native71 wide left/right shifts. Four C helper bodies,
39 helper branch descriptions, 30 MD branch descriptions and 65
mapped helper sink expressions retained. Native71 CRY1 and replicated
sign repair remain distinct from raw72 CRY0 and full low-word payload.
Portable versus native166 subtraction, same/distinct pair, dead-word
suppression with volatile protection, packed-field byte extraction,
minimum-value MUL paths, and constant/variable shift forms retained.
The cache-only inline constant and later-CPU branches are excluded
within the V122 domain. Actual staged DAS encodes 39 spellings, five
new relative to V123/V124: ADDM, HRLOI, HRROI, SETOM, TLZE. Combined
envelope: 197 spellings / 196 numeric opcode fields.

Focused existing independent physical-word oracle replay at -O2:
native71 carry and shifts/rotations; raw72 arithmetic and shifts;
base/native166 on AAP and SIMH. 16/16 guest cells PASS. Exact tool,
fixture and assembly hashes retained. This is not a full matrix or
an exhaustive operand/cost qualification. No compiler implementation
change or installation. Three negative inventory controls reject
omitted/duplicate root and missing wide template. Two independent
inventory generations byte-identical; ownership audit 765 scripts,
zero issues.

G2.2 now 95/119 roots and 148/190 alternatives; 24 roots / 42 paths
remain, or 542/584 static+dynamic candidate paths mapped. Next review
pointer adjustment and shared conditional-control emitters. Prioritize
investigating the negative memory-alternative constant ADJBP emitter's
fixed host buffer and count bounds: source inspection raises a concern,
but no supported C reachability witness or failure was established.
Do not classify that branch as safe or close G2.2 until reviewed.
G2.3 and G3-G7 remain open.

Tool: pdp10-testkit/tools/inventory-gcc-pdp6-arithmetic-emission-v125.py.
Replay: pdp10-testkit/tools/test-gcc-pdp6-arithmetic-emission-v125.py.
Manifests: PDP6-GCC-ARITHMETIC-EMISSION-20261204-V125.json and
PDP6-GCC-ARITHMETIC-REPLAY-20261204-V125.json in pdp10-testkit/manifests.
Inventory SHA256: 9cede124ea6a86584d4fdaeaba4e556149d66a7696b46d9ef36d9d123fd155ba.
Replay SHA256: 82739215a5383a1c25ba2266cea07f11803f6838af9007dc7113827669ff946a.
Evidence: HOME/tmp/gcc-task-g2-v125.U4owyi8C.
Permanent bounded result: pdp10-doc/TOOLCHAIN/GCC-PDP6-ARITHMETIC-EMISSION-20261204-V125.MD.
V122-V124 unchanged. source_complete=false, deployment_ready=false.

#### G2.2 ADJBP repair and source-family rebase (2026-12-04 v127)

G2.2 remains open: 23 dynamic roots / 39 alternatives (conditional
control); check the raw dynamic ADJBP nonpositive-count guard/caller
domain before final source completeness. No negative dynamic C failure
was established here. G2.3/G3-G7 remain open. No production installation,
commit or DAIMOS source change. V122-V125 retained unchanged.
Tools: pdp10-testkit/tools/test-gcc-pdp6-adjbp-v127.py and
rebase-gcc-pdp6-md-v127.py. Manifests in pdp10-testkit/manifests:
PDP6-GCC-MD-INVENTORY-20261204-V127.json,
PDP6-GCC-MD-REBASE-20261204-V127.json,
PDP6-GCC-ADJBP-REPLAY-20261204-V127.json.
Rebase SHA256: 82900972527936e5aca9e7d3e65443c1c81d7185fc65bf53e5c983709a9c1f5e.
Private evidence: HOME/tmp/gcc-task-g2-v127.ulMUZtgB; failed predecessor
candidate retained at HOME/tmp/gcc-task-g2-v126.ShCr7Qvw.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-ADJBP-REPAIR-20261204-V127.MD.
Ownership audit: 767 scripts, zero issues.

#### G2.2 signed dynamic ADJBP and conditional-control closure (2026-12-04 v128)

G2.2 CLOSED within the bare local small canonical D MD template-family
scope; G2.3 remains open (106 generated lowering roots, shared helpers,
147 direct and 254 stream/label/data writer sites). G3-G7 remain open.
Prior execution evidence remains historical unless replayed on v128.
source_complete=false, deployment_ready=false. No production install,
commit, assembler/emulator or DAIMOS source change.

Tools: pdp10-testkit/tools/inventory-gcc-pdp6-control-emission-v128.py,
test-gcc-pdp6-dynamic-adjbp-v128.py, test-gcc-pdp6-control-emission-v128.py,
test-gcc-pdp6-signed-adjbp-abi-v128.py. Versioned MD inventory, control
ledger, constant/dynamic/ABI and control guard replays in manifests.
Control SHA256: 9474702828569fe7664baa76133f39c39316004ac2da4bef026fc05939a1c128.
Private cc1 SHA256: 3281f1a8a6a818ca66c824d80ec08303812bfc1dc9d4bf6637c1f1d2ea049e1b.
Evidence: HOME/tmp/gcc-task-g2-v128.0oC6701s.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-CONTROL-EMISSION-20261204-V128.MD.

#### G2.3 comparison and conditional peephole lowering (2026-12-04 v129)

Reviewed 29 of 106 candidate generated lowering roots at the source
constructor level: ten setcc expanders, three compare-state expanders,
ten bcc expanders and six conditional/unconditional increment/decrement
peephole2 rules. 38 branch descriptions, nine supporting C function
bodies and links to 38 conservative downstream output families.
Exact generated bodies and IDs reconciled with V123 and V128; actual
genemit regeneration byte-identical. No compiler implementation change.

Generated insn-opinit.c dispatches the ten relation codes via setcc
and bcc expanders and SI/SF/DF compare-state setup. No combined cbranch
optab handler is installed. Unsigned expanders construct signed RTL
relations after XOR of bit 35 in both operands; constants fold, other
operands use xorsi3. DF zero retains compare state, nonzero DF uses
__cmpdf2 on pre-KI10, later DF subtract excluded. bne's DI helper
returns zero. DF setcc FAIL path delegates to generic expansion.
Conditional peepholes preserve the updated value, branch target and
relation; copy forms require nonzero destination AC. Local pointer
ordering has distinct sign/position transformation from unsigned scalar
ordering. Generic cbranchsi predicate accepts more conditions than the
printer; the reviewed source routes and observed final RTL are consistent
with the six supported codes, but generic optimizer-wide absence of
unsupported conditions remains unproved (G2.3/G5). Downstream family
links are conservative, not exhaustive reachability assertions.

Independent host integer oracle: 121 ordered pairs of 36-bit values,
both signed/unsigned materialized and branch masks, all six relations.
16 compiler cells x AAP/SIMH = 32/32 guest PASS on retained v128
(base/native166, native71/raw72, O0/O1/O2/Os). 340 final cbranchsi
occurrences in machine RTL dumps, exact counts reconciled: EQ 64,
NE 72, LT 40, LE 60, GT 40, GE 64. No unsupported observed code.
Three inventory negative controls reject omitted/duplicate roots and
missing sign flip. Two inventory generations byte-identical.

G2.3 remains open: 77 lowering roots still to review at this level,
plus the non-MD writer inventory (147 direct and 254 stream sites,
overlapping with already reviewed helpers). Next group: movement,
packed fields and pointer construction, then arithmetic/FP and frame/
call/stack/block lowering. G3-G7 remain open. No new compiler defect
established. Earlier semantic evidence stays historical where not replayed.
source_complete=false, deployment_ready=false. No install or commit.

Tools: pdp10-testkit/tools/inventory-gcc-pdp6-compare-lowering-v129.py
and test-gcc-pdp6-compare-lowering-v129.py. Manifests in testkit:
PDP6-GCC-COMPARE-LOWERING-20261204-V129.json,
PDP6-GCC-COMPARE-LOWERING-REPLAY-20261204-V129.json.
Inventory SHA256: 8019e2e92ef53f771a19f3eeabe45de4e71f773c4c0397a62d34103b249445b8.
Replay SHA256: d235bb6006a7b5f9ea03485d393118e9ff0242c020608faa1d535f60ce37c0b1.
Evidence: HOME/tmp/gcc-task-g23-v129.iYPAJUyq.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-COMPARE-LOWERING-20261204-V129.MD.
Ownership audit: 773 scripts, zero issues.

#### G2.3 movement and packed-field lowering (2026-12-04 v130)

20 additional source-constructor roots mapped (10 expanders, one
split, nine peephole2), 39 branch descriptions, 18 supporting C
function bodies, 59 candidate downstream output families and 15
generic expr.c pointer-construction call sites. Cumulative 49/106
lowering roots; 57 remain. Exact generated bodies and current MD
identities retained, genemit regeneration byte-identical.

Preserve packed parameter field positions before CSE, signed versus
unsigned extracts, full-word versus partial insertion, native71
truncation sign reconstruction and pair overlap ordering. Distinguish
constant logical S=1 pointers, runtime selector dispatch, native
typed byte pointers and raw signed ADJBP. Typed adjustment uses
explicit RTL loops or quotient/remainder and IBP, not the hidden
raw fallback. Local symbolic Y adjustment preserves pointer fields.
Short16 C-unit scaling differs from short18 element scaling.

Focused native71 replay of five existing fixtures (packed convert,
packed by-value extract, indexed physical bitfields, packed physical
pointer words, short16 scaling): 30/30 compiler cells, 60/60 guest
checks PASS, base/native166 AAP/SIMH O0/O2/Os on v128. Preliminary
failures were harness errors (startup duplicate __test_exit and
missing support/gcc and support/common include paths); accepted
replay corrects the harness without changing the fixtures or GCC.
Three inventory negative controls reject omitted/duplicate roots
and unknown output family. Two inventory generations identical.

Semantic questions remain explicitly open: prioritize POP combines
(547/548) for temporary liveness, destination/address alias and
observable left-half update; check scalar-slot whole-word store
invariants (436/439), assignment-combine liveness/alias (541/542/
544/545), split pair MEM metadata and volatility (448/450), typed
full-word pointer ADD at raw address wrap, and constant ADJBP fold
count narrowing. No new compiler failure established by the current
replay. Source family mapping is not semantic equivalence. Investigate
possible POP defects before advancing to arithmetic lowering.
The 147 direct/254 other stream-writer inventory remains open.
G2.3/G3-G7 open; source_complete=false, deployment_ready=false.

Tools: pdp10-testkit/tools/inventory-gcc-pdp6-movement-lowering-v130.py
and test-gcc-pdp6-movement-lowering-v130.py. Manifests in testkit:
PDP6-GCC-MOVEMENT-LOWERING-20261204-V130.json,
PDP6-GCC-MOVEMENT-LOWERING-REPLAY-20261204-V130.json.
Inventory SHA256: 1064ca2c6be31b08ffc9699a409c130989ed5d005153985d37ac8dfbd678d03c.
Replay SHA256: 534f637145dc30e7ea83cadf7a800a1c99ca9c6992a51801892180356eab8bce.
Evidence: HOME/tmp/gcc-task-g23-v130.Q6SmizGi.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-MOVEMENT-LOWERING-20261204-V130.MD.
Ownership audit: 775 scripts, zero issues. No install or commit.

#### G2.3 invalid scalar POP repair (2026-12-04 v131)

Reproduced both incorrect ordinary pointer decrement and loss of a
live loaded value through supported C at -Os, on AAP and SIMH. The
local PDP-6 POP updates both halves of a pushdown pointer, not a
scalar address, and may signal pushdown overflow. The old three-SET
peephole also discarded the load temporary without proving it dead.
Remove the two invalid SI/SF combines and their two recognition
patterns, rather than guard only the liveness symptom. Genuine
stack POP and the existing stack adjustment mechanisms remain.
No additional runtime helper or permanent writable storage.

Fresh private v131 build: all three isolated old-compiler negative
controls reproduce on both emulators (6/6). New compiler passes
32/32 guest checks (base/native166, native71/raw72, AAP/SIMH,
O0/O1/O2/Os). Packed-pointer stack guard passes 4/4; four actual
POP 17 instructions in each of two compiled size-mode fixtures.
No general-register POP in the new regression assembly. The
ordinary load/copy/decrement needs three words rather than one;
this is necessary for correctness, not a size optimization.

G1 refreshed: exactly four definitions removed, 571 surviving
definitions and 566 generated rows; all 64 actual profile states
unchanged. Stable ID mapping verifies all 132 surviving dynamic
output bodies and 123 generated lowering bodies byte-identical
under renumbering (including excluded definitions). G2.2 remains
mapped at 580/580 paths (391 static, 189 dynamic, 119 dynamic roots).
G2.3 now 47/104 reviewed surviving roots, 57 remaining. The two
removed lowering roots were already included in v130's 49/106.
Old ledgers are immutable; execution evidence is historical unless
replayed on v131. Two rebase runs identical; two negative controls
reject omitted survivor and retained invalid pattern.

Next: investigate remaining v130 semantic obligations (scalar-slot
stores, assignment combines, pair metadata, typed pointer wrap,
constant ADJBP count narrowing), prioritizing actual compiler bugs;
then continue arithmetic lowering. Non-MD writers and G3-G7 open.
source_complete=false, deployment_ready=false. No production install,
commit or DAIMOS source change.

Tools: pdp10-testkit/tools/rebase-gcc-pdp6-pop-v131.py and
test-gcc-pdp6-pop-scalar-v131.py. Regression:
tests/semantic/regression/gcc-pdp6-pop-scalar-decrement-v131.c.
Manifests: PDP6-GCC-MD-INVENTORY-20261204-V131.json,
PDP6-GCC-POP-REBASE-20261204-V131.json,
PDP6-GCC-POP-REPLAY-20261204-V131.json.
Rebase SHA256: 04eed4a537649a96fd44d72d11383f797259f1ae2dbe70bc7cd4aa1f71fed8ff.
Evidence: HOME/tmp/gcc-task-pop-v131.7Yg0QHs7.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-POP-REPAIR-20261204-V131.MD.
Ownership audit: 777 scripts, zero issues.

#### G2.3 remaining generated lowering roots (2026-12-04 v132)

All 57 remaining surviving roots mapped: 17 integer/logical, 10 shift
and rotate, 10 FP, two block, five control/call, five frame, and eight
peephole2 roots. Cumulative 104/104 after removal of two invalid scalar
POP rules in v131. 86 branch descriptions, 21 shared helper bodies,
105 distinct candidate output families. Stable-ID code-map reconciliation
with the actual v131 generated C, source and binary identities; genemit
regeneration byte-identical. Direct runtime symbol edges distinguished
from generic FAIL/fallback paths and excluded later-CPU branches.

Integer lowering retains the native71/raw72 distinction, signed Type166
division and low-word product canonicalization, and unsigned divide
one/positive/general routes. Shift lowering distinguishes native71 pair
sign copies, raw72 sign fill and variable negative hardware counts.
Canonical D-format conversions use bare libgcc helpers; pre-KI10 DFSC
declines and needs a generic fallback trace if selected. Block transfers
retain exact byte-copy loops versus local whole-word BLT and scalar/seed
clear policy. Calls, casesi absolute table dispatch, genuine frame PUSH/
POP, fixed/BLT register saves, return-address relocation and dynamic/
constant ADJSP are mapped separately.

Focused v131 replay of eleven existing fixtures/generators: 68/68
compiler cells, 136/136 guest checks (72 native71, 64 raw72), base/
native166, AAP/SIMH, O2/Os. No compiler implementation change or new
failure established in this replay. Two inventory generations identical;
three negative controls reject omitted/duplicate roots and the removed
scalar POP output family. Earlier evidence stays historical where not
replayed. This is not exhaustive execution coverage of each constructor.

Outstanding obligations: legacy BLT peephole (old code 543) requires
dataflow, liveness, volatility and overlap proof, not just address
adjacency; AOS/SOS copy combines need address/interference checks;
raw72 constant ASHR mask has signed host shift concerns. Preserve the
remaining v130 obligations and generic condition-code reachability.
Review non-MD writers and transitive generic lowering next (147 direct
and 254 stream sites, overlapping earlier helpers). G2.3/G3-G7 open;
source_complete=false, deployment_ready=false. No install or commit.

Tools: pdp10-testkit/tools/inventory-gcc-pdp6-remaining-lowering-v132.py
and test-gcc-pdp6-remaining-lowering-v132.py. Manifests in testkit:
PDP6-GCC-REMAINING-LOWERING-20261204-V132.json,
PDP6-GCC-REMAINING-LOWERING-REPLAY-20261204-V132.json.
Inventory SHA256: 7f63f9e3a3361c43b3b2acd36df66e0720d2fe63483473e379e503c8c2e44bdd.
Replay SHA256: 49fb526795898c6201fdeffafbce7676f6cde29896dcb27731563085ad81307c.
Evidence: HOME/tmp/gcc-task-g23-v132.Ai0MulQC.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-REMAINING-LOWERING-20261204-V132.MD.
The two tools added by this checkpoint are registered. The separate
POP-focused v132 work is now reconciled below; its five frame roots
overlap this ledger and must not be added to the 104-root count.

#### G2.3 priority POP and frame audit (2026-12-04 v132)

Raw register-count ADJSP replicates the count's right half and adds.
For negative counts, carry from the right half gives the wrong left
half even for an in-range stack. Current identified runtime callers
allocate nonnegative word counts; constant negative frame adjustment
uses SUB. No supported C negative-register witness established.
Prove the full producer domain or repair and qualify before G5 closure.

The separate remaining-lowering v132 ledger appeared during this audit.
Verified its parent/source identities, compiler and replay hashes, and
104 stable root IDs; the five overlapping roots match current codes,
MD hashes and generated-body hashes. The 52/104 subtotal in the stack
ledger is based on v131; the union is 104/104, not 109. Do not count
overlapping execution as additional coverage of distinct roots.
G2.3 remains open for non-MD writers, generic transitive lowering and
semantic obligations. No compiler implementation change in this audit,
production install or commit. Ownership audit: 782 scripts, zero issues.

Tools: pdp10-testkit/tools/inventory-gcc-pdp6-stack-lowering-v132.py,
test-gcc-pdp6-pop-frame-v132.py, test-gcc-pdp6-stack-lowering-v132.py.
New frame fixture: tests/semantic/regression/gcc-pdp6-pop-frame-v132.c.
Manifests: PDP6-GCC-STACK-LOWERING-20261204-V132.json,
PDP6-GCC-POP-FRAME-REPLAY-20261204-V132.json,
PDP6-GCC-POP-SCALAR-REPLAY-20261204-V132.json,
PDP6-GCC-STACK-LOWERING-REPLAY-20261204-V132.json.
Inventory SHA256: 4d477a8e44db7fc297d52f2a2dfc94e2e057640ca280b66cfbb48160142d5d13.
Evidence: HOME/tmp/gcc-task-pop-v132.EUmgohxy.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-POP-FRAME-AUDIT-20261204-V132.MD.

#### G2.3 stack-adjustment domain and obsolete repack removal (2026-12-04 v133)

ADJSP source audit: four actual pdp10_gen_stack_adjust callers. Frame
prologue/epilogue supply positive/negative constants. allocate_stack
and variable-sized outgoing argument allocation supply nonnegative
word counts for valid allocations within local stack capacity. Generic
stack restoration moves a previously saved SP, not a negative runtime
adjustment. No supported C negative register-count producer identified.
Retain this bounded domain, not arbitrary signed raw ADJSP correctness.
Independent arithmetic control: SP 777000,,001000, count -1, current
replicated-half ADD gives 777000,,000777; correct within-stack decrement
gives 776777,,000777. Revisit if a new lowering introduces such counts.

Removed obsolete aggregate-repack BLT peephole (stable ID
define_peephole2:a3dd9e4b51b925fc, v131 code 541 / original 543)
and four late word-repack recognizers plus seven associated helpers.
The v60s get_inner_reference repair already retains physical BLKmode
for complete aligned aggregate subobjects. The removed transformations
were insufficiently constrained by shape/address adjacency, without
general dataflow, liveness, volatility or overlap equivalence. Removal
is source-level cleanup of an obsolete workaround, not a newly reproduced
C miscompilation. Normal BLT expansion, clobber and aggregate repair
remain; no speculative guard added to the old transformations.

Fresh private v133 build: seven fixtures including original v60s,
nested copy, struct local/array copies, register record, BLT crossover,
new volatile two-word aggregate/self-copy/sentinel oracle. 84/84 cells
byte-identical assembly versus v131 (base/native166, both ABIs,
O0/O2/Os), 168/168 AAP/SIMH guest checks PASS. 502 BLT occurrences
remain; all 20 target archives byte-identical. No sampled target
instruction or storage regression. Native71 test prefix uses the existing
freestanding libc alias as in v132; production prefix unchanged.

Rebase: exactly one MD definition removed; 570 surviving definitions,
565 generated rows, all 64 actual profile states identical. 132 dynamic
output bodies and 122 generated lowering bodies (including excluded
roots), 63 previously reviewed C helper bodies unchanged. 391 static
and 189 dynamic output paths remain mapped, 103/103 surviving generated
lowering roots mapped. Two rebase generations byte-identical; omitted
survivor and retained-repack negative controls rejected. Earlier execution
evidence historical where not replayed. Ownership audit 784 scripts,
zero issues. No commit, production install or DAIMOS source change.

Next: AOS/SOS copy interference and raw72/native71 shift-mask host UB
review; reconcile non-MD writer and transitive lowering inventory.
G2.3/G3-G7 remain open; source_complete=false, deployment_ready=false.

Tools: pdp10-testkit/tools/rebase-gcc-pdp6-repack-v133.py and
test-gcc-pdp6-repack-removal-v133.py. New test source:
tests/semantic/regression/gcc-pdp6-aggregate-copy-v133.c.
Manifests: PDP6-GCC-MD-INVENTORY-20261204-V133.json,
PDP6-GCC-REPACK-REBASE-20261204-V133.json,
PDP6-GCC-REPACK-REPLAY-20261204-V133.json.
Rebase SHA256: 38c64bf6352fa7d3e7c8f95a16ab895d336046dbe9bc70fadfaf93896d030e20.
Evidence: HOME/tmp/gcc-task-repack-v133.GoyqeMvq.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-REPACK-REMOVAL-20261204-V133.MD.

#### G2.3 AOS/SOS clamp and shift-mask repair (2026-12-04 v134)

Four legacy AOS/SOS min/max peepholes accepted all constants because
their range predicate used OR rather than AND. Templates support
only -1, 0, 1. Supported C ++*p followed by max(value,5) generated
AOSGE/SETO and returned 1 for input 0 instead of 5; memory became 1.
Reproduced expected guest failure on both AAP and SIMH with v133.
Correct all four range guards. Keep valid small-constant fusions and
the previously qualified live-result/retarget AOS/SOS optimization.

Four sequential update/compare peephole2 rules now explicitly reject
volatile memory operands. A separate volatile read cannot be replaced
by the value returned by the prior update. This is conservative guard
strengthening; no separate old volatile miscompilation demonstrated.
Nonzero result AC condition remains; single-instruction preincrement
and dead-result retarget preserve EA-before-AC-write semantics. The
general optimizer alias/interference domain remains a G5 obligation.

Remove signed host shift UB in LSHC_right_71 using unsigned right-shift
complement mask for -18 <= n <= 0. Raw72 ashrdi3 uses unsigned
HOST_WIDE_INT for sign-fill calculation, masks to 36 target bits before
conversion to gen_int_mode. Legal supported C count domain unchanged.
Initial build failed because GCC 3.2 lacks MEM_P; corrected guard to
GET_CODE != MEM and rebuilt successfully. No failed build accepted.

New 28-function clamp oracle: seven bounds (-5,-2,-1,0,1,2,5),
17 input values (-8..8), 476 clamp/update cases per guest plus 68
volatile and address-live checks. Both ABIs, base/native166,
O0/O1/O2/Os. Together with existing preincrement and native71/raw72
physical-word shift oracles: 48/48 compiler cells, 96/96 guest checks
PASS on AAP/SIMH. 32/32 preincrement/shift cells assembly-identical;
10 clamp cells changed, six unchanged. 648 AOS/SOS occurrences across
all new compiled cells; actual +5 clamp correct, -1 fusion retained,
separate volatile load observed. All 20 runtime archives identical.

Exactly ten MD definitions changed (eight unnamed guards and two
named shift patterns); 560 unchanged, 565 generated rows and all 64
actual profile states unchanged. Rebase old/new stable IDs and exact
generated functions: 131 unchanged dynamic bodies, 121 unchanged
lowering bodies, 580/580 output paths and 103/103 lowering roots mapped.
Two rebase generations byte-identical. Ownership audit 786 scripts,
zero issues. No production install, commit or DAIMOS source change.

Tools: pdp10-testkit/tools/rebase-gcc-pdp6-aos-shift-v134.py and
test-gcc-pdp6-aos-shift-v134.py. Fixture:
tests/semantic/regression/gcc-pdp6-aos-clamp-v134.c.
Manifests: PDP6-GCC-MD-INVENTORY-20261204-V134.json,
PDP6-GCC-AOS-SHIFT-REBASE-20261204-V134.json,
PDP6-GCC-AOS-SHIFT-REPLAY-20261204-V134.json.
Rebase SHA256: df7a82c484a2e25a48bb1989fed095d372cc840a4a8a1ff0df7512d56b7123cd.
Evidence: HOME/tmp/gcc-task-aos-v134.jdGhohLh.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-AOS-SHIFT-REPAIR-20261204-V134.MD.
Next: reconcile non-MD writer sites and generic transitive lowering;
retain prior semantic obligations not closed by this sampled replay.
G2.3/G3-G7 open; source_complete=false, deployment_ready=false.

#### G2.3 non-MD writer classification and numeric printer (2026-12-04 v135)

G2.3 non-MD original lexical queue classified. Do not equate this
with exhaustive transitive generic RTL reachability or proof of
printer domain correctness. Earlier runtime evidence historical
where not replayed. Remaining G2.3: trace actual optab/generic RTL
fallbacks, reload and final transformations into supported families;
resolve outstanding semantic obligations. G3-G7 open.
source_complete=false, deployment_ready=false. No production install,
commit or DAIMOS source change.

Tools: pdp10-testkit/tools/inventory-gcc-pdp6-writers-v135.py and
test-gcc-pdp6-writers-v135.py. Manifests:
PDP6-GCC-MD-INVENTORY-20261204-V135.json,
PDP6-GCC-WRITERS-20261204-V135.json,
PDP6-GCC-WRITERS-REPLAY-20261204-V135.json.
Writer SHA256: df01f57796d21e72cf174d7bf417727f8b8a7609a00ffec8230d015fcd0421b7.
Evidence: HOME/tmp/gcc-task-writers-v135.GY4Ks9Ys.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-WRITERS-20261204-V135.MD.

#### G2.3 generic dispatch inventory and DFSC rejection (2026-12-04 v137)

The unfinished v136 inventory passed 64 live table comparisons but
failed extraction of the generic sign_expand_binop body (wrong name
in the inventory). Superseded by v137, including implicit libfuncs.

Pre-KI10 __builtin_dfsc returns null RTL from its machine-specific
expander, not a generic optab fallback. v135 crashes on a validly
parsed explicit call. Diagnose the unsupported builtin in
expand_builtin_fsc before attempting expansion; return mode-typed
zero only for error recovery. No new software DFSC implementation.
12/12 old crashes reproduced; 12/12 corrected diagnostic, no output
assembly, base/native166, both ABIs, O0/O2/Os. KI10/XKL2 compile-only
positive controls retain identical assembly. No later-CPU execution
qualification claimed. Ordinary C arithmetic unchanged.

Six ordinary C fixtures, 72 compiler cells, 144/144 AAP/SIMH guest
checks PASS; assembly identical before/after in every cell. New DF
comparison oracle: eight exact dyadic values, 64 ordered pairs,
six relations, value and branch forms, zero comparison. Retain
wide arithmetic, DF register-pair reload, addressed stack parameters,
nested-call reload and packed pointer movement regressions. All 20
runtime archives byte-identical. Observed 15,756 named final RTL
occurrences, 66 patterns, all map to candidate MD codes. 940
cbranchsi occurrences all in EQ/NE/LT/LE/GT/GE. Emitted call sites:
216 __cmpdf2, 24 __adddf3, 12 __divdi3 and 72 __main. Counts are
compiled occurrences, not execution frequency or universal proof.

109 generated optab registrations (118 assignment destinations),
64 actual profile states checked against MD guards and initialized
slots (25,481 direct slots per profile). Native71/raw72 have 96/92
populated direct entries respectively, including 10 branch functions
each; 143 populated optab libfunc slots and 96 of 97 implicit slots
in both configurations, 223 distinct potential library names.
These are initialized names, not all reachable or exported. No
combined branch optab registered. 34 generic function bodies pinned,
859 lexical calls inventoried. Failed constructor rollback, widening,
decomposition, libcall, reload and final dispatch distinguished.
Post-reload subreg ZERO_EXTRACT and local SP EA repair reviewed.
Omitted, unsupported direct branch and wrong ABI negative controls
rejected. Unchanged generated code, 570 MD definitions, 565 rows,
580 mapped output paths and 103 mapped lowering roots; all previous
writer call sequences unchanged. The new host error diagnostic is
not target emission. Prior runtime evidence historical unless replayed.

Ownership audit 790 scripts, zero issues. Remaining G2.3: review
outstanding scalar store, combined assignment/alias, split pair
metadata, pointer wrap and constant ADJBP count-narrowing semantic
obligations; bounded generic audit is not exhaustive proof. G3-G7
remain open; source_complete=false, deployment_ready=false. No commit,
production installation or DAIMOS source change.

Tools: pdp10-testkit/tools/inventory-gcc-pdp6-optabs-v137.py and
test-gcc-pdp6-generic-v137.py. Manifests:
PDP6-GCC-MD-INVENTORY-20261204-V137.json,
PDP6-GCC-OPTABS-20261204-V137.json,
PDP6-GCC-GENERIC-REPLAY-20261204-V137.json.
Optab SHA256: 1bed2cb4588773dff6ac4bd0e21998539b8bf9ebab9b8ea5aa49bfa422580329.
Evidence: HOME/tmp/gcc-task-dfsc-v137.pi5Kk1lG.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-OPTABS-DFSC-20261204-V137.MD.

#### G2.3 scalar-store peephole repair (v138)

Scalar-store peephole obligation closed in the bounded v138 scope.
General scalar MEM predicate and standalone store domain remain G5
obligations. Next: combined assignment alias and liveness audit
(v137 codes 539-542; reconcile by stable ID after v138 renumbering).
Then split pair MEM metadata, constant ADJBP count narrowing and typed
pointer wrap. G2.3/G3-G7 remain open; source_complete=false,
deployment_ready=false. No production install, commit or DAIMOS
implementation change.

Tools: pdp10-testkit/tools/test-gcc-pdp6-scalar-store-v138.py,
rebase-gcc-pdp6-scalar-store-v138.py. Regression:
tests/semantic/regression/gcc-pdp6-scalar-store-v138.c.
Manifests: PDP6-GCC-MD-INVENTORY-20261204-V138.json,
PDP6-GCC-SCALAR-STORE-REPLAY-20261204-V138.json,
PDP6-GCC-SCALAR-STORE-REBASE-20261204-V138.json.
Rebase SHA256: 8c9ad2631cc69f7690939159064f0cbff002db328cc96ec8f18aa5532b59cd3e.
Evidence: HOME/tmp/gcc-task-scalar-v138.tztgiN0o.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SCALAR-STORE-20261204-V138.MD.

#### G2.3 combined-assignment correctness (2026-12-05 v139)

Combined-assignment obligation closed in the bounded v139 scope.
General operand domains and relocation semantics remain G5/G3 work.
Next: split DI/DF MEM metadata, volatility, address-unit semantics
and overlap (pdp10_expand_dmove, v138/v139 codes 443/445; identify
by stable name, not obsolete ordinal), then ADJBP count narrowing
and typed pointer wrap. G2.3/G3-G7 remain open.
source_complete=false, deployment_ready=false. No production install,
commit or DAIMOS implementation change.

Tools: pdp10-testkit/tools/test-gcc-pdp6-assignment-combine-v139.py,
test-gcc-pdp6-halfword-constant-v139.py,
rebase-gcc-pdp6-assignment-combine-v139.py.
Manifests: PDP6-GCC-MD-INVENTORY-20261205-V139.json,
PDP6-GCC-ASSIGNMENT-COMBINE-REPLAY-20261205-V139.json,
PDP6-GCC-HALFWORD-CONSTANT-20261205-V139.json,
PDP6-GCC-ASSIGNMENT-COMBINE-REBASE-20261205-V139.json.
Rebase SHA256: fcc5218779a34879c1fa195cd05d7fca16f9336669955bf94c020ae26bee4da9.
Evidence: HOME/tmp/gcc-task-assign-v139.BnIY7klF.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-ASSIGNMENT-COMBINE-20261205-V139.MD.

#### G2.3 split pair memory repair (2026-12-05 v140)

Split pair obligation closed within bounded v140 scope. Next:
constant ADJBP count narrowing (adjust_ps and all callers), then
prove or repair typed byte-pointer address-wrap semantics. G2.3 and
G3-G7 remain open; source_complete=false, deployment_ready=false.
No production install, commit or DAIMOS implementation change.
Tools: pdp10-testkit/tools/test-gcc-pdp6-volatile-pair-v140.py,
rebase-gcc-pdp6-volatile-pair-v140a.py, test-gcc-pdp6-field-offset-v140.py.
Regression: tests/semantic/regression/gcc-pdp6-volatile-pair-v140.c.
Manifests: PDP6-GCC-MD-INVENTORY-20261205-V140.json,
PDP6-GCC-VOLATILE-PAIR-REPLAY-20261205-V140.json,
PDP6-GCC-VOLATILE-PAIR-REBASE-20261205-V140A.json (current),
PDP6-GCC-VOLATILE-PAIR-REBASE-20261205-V140.json (historical),
PDP6-GCC-FIELD-OFFSET-REPLAY-20261205-V140.json.
Current v140a rebase SHA256: 158239bc99d14835bd21d1768b5816bf0a0095c5b26297847ae7c4ff444b3317.
Supersedes earlier v140 ledger after generating-script collision;
original manifest retained. Both replay hashes and both retained sets
of 60 DOBJ size comparisons verified. No change to v140 compiler.
Evidence: HOME/tmp/gcc-task-pair-v140.n0FWBS69.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-VOLATILE-PAIR-20261205-V140.MD.


#### G2.3 signed constant ADJBP count repair (2026-12-05 v141a)

G2.3d closed in bounded scope. Next G2.3e: prove or repair typed byte
pointer address wrap, including intermediate Y-address wrap, raw vs
valid C object domain and full-word increment paths. G3-G7 remain open.
No physical hardware, 32-bit host or later-CPU execution qualification.
No production install, commit or DAIMOS implementation change.
Tools: pdp10-testkit/tools/test-gcc-pdp6-adjbp-count-v141.py,
test-gcc-pdp6-adjbp-construct-v141a.py,
rebase-gcc-pdp6-adjbp-count-v141a.py.
Manifests: PDP6-GCC-ADJBP-COUNT-REPLAY-20261205-V141A.json,
PDP6-GCC-ADJBP-CONSTRUCT-20261205-V141A.json,
PDP6-GCC-MD-INVENTORY-20261205-V141A.json,
PDP6-GCC-ADJBP-COUNT-REBASE-20261205-V141A.json.
Historical rejected replay: PDP6-GCC-ADJBP-COUNT-REPLAY-20261205-V141.json.
Rebase SHA256: d9c2c502bb6187842d134243a243cc475b9e9a953808c53c2db8fa2cf21aed9e.
Evidence: HOME/tmp/gcc-task-adjcount-v141a.MEWMDL7c.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-ADJBP-COUNT-20261205-V141A.MD.
source_complete=false, deployment_ready=false.


#### G2.3 typed local byte-pointer wrap (2026-12-05 v142d)

12 archives byte-identical including all four libgcc archives; eight
optional archives change. v142d saves 88 resident words across changed
archive instances versus v142c, but grows versus faulty v141a.
G2.3e/G2.3 closed in bounded scope. Next G3: DAS and link transformations.
G4-G7 remain open. No production install, commit, DAIMOS implementation
change or later-CPU/physical-hardware execution qualification.
Evidence: HOME/tmp/gcc-task-pointer-wrap-v142d.cFmaKNjs.
Rebase: PDP6-GCC-TYPED-WRAP-REBASE-20261205-V142D.json.
SHA256: 48713f971fa5cc0ea3fe63f19c7a000b8a234eac2b5d9d6bb28d4e6708e0c22d.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-POINTER-SEMANTICS.MD#typed-pointer-wrap.
source_complete=false, deployment_ready=false.



#### G3a host DAS optimizer repair and inventory (2026-12-05 v143)

G3a closed in bounded scope. G3b next: audit base encoding/aliases and
strict profile checks. Confirmed outstanding -B acceptance probes:
XJRSTF, XPCW, RDUBR, JRST AC=5, ADJBP and IBP with AC=1. Establish
actual PDP-6/KA10 subfunction and instruction-vs-raw-data domains
before correcting the gate. Do not equate opcode number alone with
native instruction semantics. G3c relocation/link review follows,
including fold-plan, ordinary and optional linker modes. G4-G7 open.
No production installation, commit, physical hardware or DAIMOS
implementation change.
Evidence: HOME/tmp/gcc-task-g3-das-v143.MSDA7f52.
PDP6-GCC-DAS-OPTIMIZER-INVENTORY-20261205-V143.json.
SHA256: 4943c3c530135d7720d809ac6cb1529e423eead4db8dda1b0bc494133e6c2a48.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-QUALIFICATION.MD#optimizer.
source_complete=false, deployment_ready=false.



#### G3b1 DAS shared strict-profile encoding (2026-12-05 v144)

G3b1 closed in bounded scope. G3b2 next: confirmed silent AC0 encoding
for invalid AC tokens (20, 8, bogus), ignored literal index (2), and
ignored arbitrary literal suffix. Investigate operand parsing and
literal/POINT/BYTE domains before G3c relocation/link review.
No production install, commit, physical hardware or native guest
execution qualification. G4-G7 open.
Evidence: HOME/tmp/gcc-task-g3-encoding-v144.IEMt626D.
PDP6-GCC-DAS-ENCODING-REBASE-20261205-V144.json.
SHA256: cedafc245f39cadf36813d15c13cd86671b7cbf29e8fed3a0f7a7fb004b9595e.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-ENCODING.MD#base-encoding.
source_complete=false, deployment_ready=false.



#### G3b2a DAS operand fields and data directives (2026-12-05 v145b)

G3b2a closed in bounded scope. G3b2b next: exact mnemonic and alias
recognition. Confirmed MOV1E, MOVEI1, CONO0, JRSTF0 are accepted as
other instructions; .set JEN,3 corrupts literal [JEN 0123] via
canonicalization. Preserve JCRY0/1 and valid aliases, resolve shared
phase membership without unnecessary native RAM growth.
G3c and G4-G7 open. No production install, commit, physical hardware
or native guest execution qualification.
Evidence: HOME/tmp/gcc-task-g3-operands-v145.6tGYkYl1.
PDP6-GCC-DAS-OPERAND-REBASE-20261205-V145B.json.
SHA256: f851d68e46ddcb62d9ac5f88657551802ca288b4b25756e1991a12bbf582a074.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-ENCODING.MD#operands.
source_complete=false, deployment_ready=false.



#### G3b2b DAS exact mnemonics and literal symbols (2026-12-05 v146b)

G3b2b closed in bounded scope. G3b2c next: quote-aware literal
scanning and documented data/literal boundaries. Confirmed
.ascii /[123]/ emits a spurious octal 123 literal, and bracket
characters inside SIXBIT literal text cause failure. WORD-wrapped
SIXBIT also fails. G3c relocation/link and G4-G7 open.
No production install, commit, native guest execution or physical
hardware qualification.
Evidence: HOME/tmp/gcc-task-g3-mnemonic-v146.ctgBrzkt.
PDP6-GCC-DAS-MNEMONIC-REBASE-20261205-V146B.json.
SHA256: 932e36a4d9126239faef752cdb14b0fb282087a36e9e1342cee30deb7eb7709a.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-ENCODING.MD#mnemonics.
source_complete=false, deployment_ready=false.



#### G3b2c1 DAS quoted text and literal boundaries (2026-12-05 v147e)

G3b2c1 closed in bounded scope. G3b2c2 next: macro argument
LOAD [SIXBIT /]/] rejects; mixed pair [1,SIXBIT /A,B/] rejects
while /AB/ is accepted; LONG 1,SIXBIT /*A/ still loses the text
delimiter to C-comment parsing. Fix shared field-context handling
before claiming quote/literal scope closed. G3c and G4-G7 open.
No production install, commit, physical hardware or native guest
execution qualification.
Evidence: HOME/tmp/gcc-task-g3-quotes-v147.Mb5I2ldX.
PDP6-GCC-DAS-QUOTED-REBASE-20261205-V147E.json.
SHA256: ad567e71d9064dc4750115c632b5222e1e1de8e9c858f0fc7c98f62b363cfa27.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-ENCODING.MD#quoted-literals.
source_complete=false, deployment_ready=false.



#### G3b2c2 DAS mixed literal fields (2026-12-05 v148c)

G3b2c2 and G3b2 closed in bounded compiler-facing scope. Not an
exhaustive general macro/iterator grammar proof. G3c next:
relocation and linker transformations, including ordinary GCC
object/link paths, literal offsets, relocation kinds and opt-in
link transformations. G4-G7 open. No production install, commit,
physical hardware or native guest execution qualification.
Evidence: HOME/tmp/gcc-task-g3-fields-v148.KlHlcCT7.
PDP6-GCC-DAS-MIXED-REBASE-20261205-V148C.json.
SHA256: 29d06cf0670eaf39fb2cbdccbeaf15dfea5834f6fb9898f0ee617040a23351a9.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-ENCODING.MD#mixed-literals.
source_complete=false, deployment_ready=false.



#### G3c1 DXR LH18 representability (2026-12-05 v149)

G3c1 closed in bounded scope. G3c2 next: DAS dot section identity.
DATA first word .word .-1 incorrectly emits TEXT+0; multi-object
link places DATA at 01004, expected 01003, emitted 01000. MOVE,
POINT and LH18 show same wrong target. Preserve original section
and review addend representability before changing serialization.
Remaining G3c and G4-G7 open. No production install or commit.
Evidence: HOME/tmp/gcc-task-g3-reloc-v149.xMuYerb0.
PDP6-GCC-DLINK-LH18-REBASE-20261205-V149.json.
SHA256: 6aed89d648547230e3ac5983ddb45324b809e65f7ba5c5f9dc39d7eb8a063fca.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DLINK-RELOCATIONS.MD#lh18.
source_complete=false, deployment_ready=false.



#### G3c2a DAS dot section identity (2026-12-05 v150a)

G3c2a closed in bounded scope. G3c2b next: addend representability.
Explicit RH/LH operands silently truncate out-of-range values;
distinguish full-word packed metadata from address addends.
External EQU aliases also lose relocation identity (external+1
becomes local TEXT+1); review assignment metadata and phase replay.
Remaining G3c and G4-G7 open. No production install, commit,
native guest execution or physical hardware qualification.
Evidence: HOME/tmp/gcc-task-g3-dot-v150.y0LcNrwW.
PDP6-GCC-DAS-DOT-REBASE-20261205-V150A.json.
SHA256: cd748e4944e87fbf6a98b9416e52bfb39aa588fcef06f1fff333897f4cd9714c.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-RELOCATIONS.MD#dot-section.
source_complete=false, deployment_ready=false.


#### G3c2b DOBJ halfword addends and imported assignments (2026-12-05 v151)

- [ ] G3c2c: direct DXR explicit-address overflow still accepted;
  review representability against load-map semantics. Classify
  forward EQU of a later local label (both parent and candidate reject).
- [ ] Remaining relocation/link review and G4-G7.

Native DAS1/DAS2 built and validated; processes 17710/15551 words
with the assumed 1024-word stack. DAS1 1326 words over 16K.
Native DAS size optimization deferred by project owner, not a gate
relaxation; native guest execution remains outstanding.
G3c2b closed in bounded DOBJ scope; no install or commit.
Evidence: HOME/tmp/gcc-task-g3-addend-v151.g2qrlBKX.
PDP6-GCC-DAS-RELOC-REBASE-20261205-V151.json.
SHA256: 39b198a68f777621d0f3e230f6f3bcc941363fc1d1501a8a2600de3e69847617.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-RELOCATIONS.MD#reloc-addends.
source_complete=false, deployment_ready=false.


#### G3c2c1 direct DXR RH18 validation (2026-12-05 v152)

- [ ] G3c2c2: forward local EQU classification and source-order replay.
  v152 still rejects the prior later-label example as a redefinition.
- [ ] Remaining G3c and G4-G7.

Native DAS1/DAS2 process 17710/15591 words, DAS2 +40 vs v151.
Size optimization remains deferred; native guest execution outstanding.
G3c2c1 closed in bounded scope. No production installation or commit.
Evidence: HOME/tmp/gcc-task-g3-dxr-v152.OV6nZrmC.
PDP6-GCC-DAS-DIRECT-RH18-REBASE-20261205-V152.json.
SHA256: 839196e39a9afb45db8bb3fa6758aa23f6f6259d4603f5c63862855012c53a63.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-RELOCATIONS.MD#direct-rh18.
source_complete=false, deployment_ready=false.


#### G3c2c2 forward assignment identity (2026-12-05 v153)

- [ ] G3c3: remaining relocation producer/consumer inventory and
  fold-plan, DOBJ3 WORD36, DARC and optional DXR/MRES modes.
- [ ] G4-G7.

Native DAS1/DAS2 process 18196/15842 words, +486/+251 vs v152.
Native size optimization deferred; native guest acceptance outstanding.
G3c2c2 closed in bounded scope. No production install or commit.
Evidence: HOME/tmp/gcc-task-g3-forward-v153.Zg6vUqqr.
PDP6-GCC-DAS-FORWARD-ASSIGNMENT-REBASE-20261205-V153.json.
SHA256: e8d30c9c4e7cc515e05dcebd158e7285f6b3a6fd08063ccf5dd905b7a9a34666.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-RELOCATIONS.MD#forward-assignment.
source_complete=false, deployment_ready=false.


#### G3c3a absolute WORD36 constants (2026-12-05 v154)

- [ ] G3c3b: remaining fold-plan and relocation/output domain inventory.
- [ ] G4-G7.

Native DLINK image 6760 words (+29), BSS 2803, process 10587.
DAS size work deferred. Resident harness qualified, booted native
guest acceptance outstanding. No production install or commit.
Evidence: HOME/tmp/gcc-task-g3-word36-v154.ZNRxwLRT.
PDP6-GCC-DLINK-WORD36-ABSOLUTE-REBASE-20261205-V154.json.
SHA256: 102baf8843a8b3d801c2dc38be8a65cfac59d6c9d5c2976c7dc0c2c643258ed2.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DLINK-RELOCATIONS.MD#word36-absolute.
source_complete=false, deployment_ready=false.


#### G3c3b named TEXT fold addends (2026-12-05 v155)

- [ ] G3c3c: remaining relocation/output producer-consumer inventory,
  absolute import maps and optional image modes.
- [ ] G4-G7.

DAS size work deferred. No production install or commit.
Evidence: HOME/tmp/gcc-task-g3-fold-v155.ktvg4o7p.
PDP6-GCC-DLINK-FOLD-ADDEND-REBASE-20261205-V155.json.
SHA256: b94d0362c63bf5efad8baea09189ded7e2d85cee1fda9d754ce6e524bb41f6b4.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DLINK-RELOCATIONS.MD#fold-addend.
source_complete=false, deployment_ready=false.


#### G3c3c1 absolute import map validation (2026-12-05 v156)

- [ ] G3c3c2: optional output modes and UUO relaxation review.
- [ ] Remaining producer/consumer inventory and G4-G7.

DAS size work deferred. No production install or commit.
Evidence: HOME/tmp/gcc-task-g3-absmap-v156.dJs0pscj.
PDP6-GCC-DLINK-ABSOLUTE-MAP-REBASE-20261205-V156.json.
SHA256: 0f17219939340f3e6a4de4f687c7c3629cb21099d81fc48ed82c870cf930d7ca.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DLINK-RELOCATIONS.MD#absolute-map.
source_complete=false, deployment_ready=false.


#### G3c3c2a relocation-aware PURE check (2026-12-05 v157)

- [ ] G3c3c2b: remaining optional output and UUO relaxation audit.
- [ ] Final relocation producer/consumer inventory and G4-G7.

Resident DLINK image 6788 (+28), BSS unchanged 2803. DAS size
optimization deferred. No production installation or commit.
Evidence: HOME/tmp/gcc-task-g3-pure-v157.GC9mxoPU.
PDP6-GCC-DLINK-PURE-REBASE-20261205-V157.json.
SHA256: 21d9882181cb94748743eceb679a5ee8f3cc09bf9f82093fb0e3fec16c6a8755.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DLINK-PURE-AND-UUO.MD#pure.
source_complete=false, deployment_ready=false.


#### G3c3c2b1 resident UUO reference classification (2026-12-05 v158)

- [ ] G3c3c2b2: paired halfword interaction, full veneer table and
  remaining optional output modes.
- [ ] Final relocation producer/consumer inventory and G4-G7.

Resident DLINK image 6886 (+98), BSS 2803 unchanged. DAS size
optimization deferred. No production installation or commit.
Evidence: HOME/tmp/gcc-task-g3-uuo-v158.Qnu3vpx1.
PDP6-GCC-DLINK-UUO-REFERENCES-REBASE-20261205-V158.json.
SHA256: ce8096a1a0d684a42b6a35c9bec00bfabe16097d17e4f9c804b8a76abd14045b.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DLINK-PURE-AND-UUO.MD#uuo-references.
source_complete=false, deployment_ready=false.


#### G3c3c2b2 paired UUO relocations and veneer table (2026-12-05 v159)

- [ ] Final relocation producer/consumer inventory and G4-G7.

Resident DLINK image 7047 (+161), BSS unchanged 2803. DAS size
optimization deferred. No production installation or commit.
Evidence: HOME/tmp/gcc-task-g3-uuo-paired-v159.GzHSgtUG.
PDP6-GCC-DLINK-UUO-PAIRED-REBASE-20261205-V159.json.
SHA256: a4dce86f99a957d7f4f286a16f78e7853402c8e83d0f3f987353bce9f49d6ae7.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DLINK-PURE-AND-UUO.MD#uuo-paired.
source_complete=false, deployment_ready=false.


#### G3c3c2c DXR image extent validation (2026-12-05 v160a)

- [ ] G3c3d: final relocation producer/consumer inventory.
- [ ] G4-G7.

Resident DLINK image 7050 (+3), BSS unchanged 2803. DAS size
optimization deferred. No production installation or commit.
Evidence: HOME/tmp/gcc-task-g3-dxr-limits-v160.jTqwm7fd.
PDP6-GCC-DLINK-DXR-LIMITS-REBASE-20261205-V160A.json.
SHA256: 5977f5aa74396b519aba11cd601fd94211c293f7f54e70a3c732b5308c4e84f8.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DLINK-RELOCATIONS.MD#dxr-limits.
source_complete=false, deployment_ready=false.


#### G3c3d1 source-bound relocation inventory (2026-12-05 v161)

- [ ] G3c3d2: fix malformed DARC member-count and member-length
  acceptance reproduced on v160a, review host/native archive
  boundary contract and final G3 reconciliation.
- [ ] G4: build-input, instruction/body and semantic coverage
  of all members; initial structural inventory available.
- [ ] G5-G7.

No implementation changes in v161. DAS size work deferred.
Manifest: PDP6-GCC-RELOCATION-INVENTORY-20261205-V161.json.
SHA256: 5db46f28d733630dee88038fb9df7a4b4dda5f128d28184840a4772bdc3cd98f.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RELOCATION-INVENTORY-20261205-V161.MD.
source_complete=false, deployment_ready=false.


#### G3c3d2a DARC member framing (2026-12-05 v162a)

- [ ] G3c3d2b: remaining index/member semantic contract, resident
  writer qualification, historical native reference replay and
  final G3 inventory reconciliation.
- [ ] G4-G7.

Resident DLINK 7203 image words (+153), BSS unchanged 2803.
DAS size work deferred. No production installation or commit.
Evidence: HOME/tmp/gcc-task-g3-darc-v162.57Zi9DBY.
PDP6-GCC-DARC-FRAMING-REBASE-20261205-V162A.json.
SHA256: 2fedab9b4d5b3daaa53fd5b43adce4014f8a84d3dd033bc0190e7715e4b2a61c.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DARC-FRAMING-20261205-V162A.MD.
source_complete=false, deployment_ready=false.


#### G3c3d2b DARC index semantics and final G3 reconciliation (2026-12-05 v163)

- [ ] G4: build-input, decoded instruction/body and semantic coverage
  for 263 member instances (150 distinct objects).
- [ ] G5-G7.

G3 closed in bounded compiler-facing scope. G2 parent and G5
coverage gates unchanged. Resident DLINK image 7210 (+7), BSS
2803 unchanged. Native writer large tests are preflight only;
no booted native or arbitrary grammar qualification.
DAS size work deferred. No production install or commit.
Evidence: HOME/tmp/gcc-task-g3-darc-index-v163.cOw3KFE6.
PDP6-GCC-RELOCATION-INVENTORY-FINAL-20261205-V163.json.
SHA256: 188f6308543404aa7ca28caecc031b2d06864da212f2453b15c7726c04002a7b.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DARC-INDEX-G3-FINAL-20261205-V163.MD.
source_complete=false, deployment_ready=false.


#### G4a runtime build-input provenance (2026-12-05 v164)

- [ ] G4b: executable instruction/data classification, relocation
  dependency and exact semantic/extraction evidence reconciliation;
  qualify remaining supported bodies, including unused corpus members.
- [ ] G2 parent reconciliation and G5-G7.

No runtime or toolchain implementation change. No new guest
execution, clean compiler bootstrap, production install or commit.
DAS size optimization deferred.
Evidence: HOME/tmp/gcc-task-g4-runtime-v164.eYyFQiu5.
PDP6-GCC-RUNTIME-BUILD-20261205-V164.json.
SHA256: 2db86e106a2c25c400ad6b08ba470eaaaf381f9842a61b1fda77bfd35563a566.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-BUILD-20261205-V164.MD.
source_complete=false, deployment_ready=false.


#### G4b1 runtime stored-word provenance (2026-12-05 v165)

- [ ] G4c: exact semantic/extraction evidence reconciliation
  and uncovered supported bodies.
- [ ] G2 parent and G5-G7.

No implementation change or fresh guest execution. Emission
classification is not dynamic reachability or semantic proof.
DAS size deferred. No production installation or commit.
Evidence: HOME/tmp/gcc-task-g4-words-v165.2ABwXIlh.
PDP6-GCC-RUNTIME-WORDS-20261205-V165.json.
SHA256: 2afdab3f89ab984643d87d8cdf61fbf1433e548cabbe5170c72a893b44525074.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-WORDS-20261205-V165.MD.
source_complete=false, deployment_ready=false.


#### G4b2 runtime dependency and operand review (2026-12-05 v166)

- [ ] G4c: exact semantic/execution evidence and uncovered
  supported runtime member bodies.
- [ ] G2 parent and G5-G7.

No implementation change or fresh guest execution. Console
service address synthetic, callback/exceptional and dynamic
operand semantics not established by linking.
DAS size deferred. No production installation or commit.
Evidence: HOME/tmp/gcc-task-g4-deps-v166.BVTDwHVs.
PDP6-GCC-RUNTIME-DEPENDENCIES-20261205-V166.json.
SHA256: 148976b1b457c408736a7023d4f6e7bd0147e7a2b628b6d0e61f324565412c28.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-DEPENDENCIES-20261205-V166.MD.
source_complete=false, deployment_ready=false.


#### G4c1 integer runtime semantic qualification (2026-12-05 v167)

- [ ] G4c3: checked terminal paths, local tables/data and
  compatibility helpers, core libc and optional runtime semantics.
- [ ] G2 parent and G5-G7.

179 member instances (106 remaining byte identities) are not
directly exercised by v167; historical evidence still to reconcile.
No exhaustive proof or duplicate full execution run claimed.
DAS size deferred. No production install or commit.
Evidence: HOME/tmp/gcc-task-g4-integer-v167.gE1LCmQ8.
PDP6-GCC-RUNTIME-INTEGER-REBASE-20261205-V167.json.
SHA256: 4593fff8bc6493989a4a97ad2c910162ece8772949042cd6125b7758930b8552.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-INTEGER-20261205-V167.MD.
source_complete=false, deployment_ready=false.


#### G4c2 floating runtime semantic qualification (2026-12-05 v168)

- [ ] G4c3: checked terminal paths, table/data and compatibility
  classification, remaining libc/optional runtime semantics.
- [ ] G2 parent and G5-G7.

Bounded deterministic witnesses, not a full historical F-phase
replay or all-input proof. No implementation change or second
full execution run. DAS size deferred; no install or commit.
Evidence: HOME/tmp/gcc-task-g4-float-v168.Zz2Zchke.
PDP6-GCC-RUNTIME-FLOAT-REBASE-20261205-V168.json.
SHA256: 94bded49643a5cdce48fec72377b6420824b0e9cd9ece8c49d2cdfe5c61cd343.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-FLOAT-20261205-V168.MD.
source_complete=false, deployment_ready=false.


#### G4c3a libgcc compatibility and terminal paths (2026-12-05 v169)

- [ ] G4c3b: 40 optional member instances (28 distinct identities):
  libc/string/byte, ctype, heap, math/errno, stdio and console.
- [ ] G2 parent and G5-G7.

No repeat full execution run or arbitrary overflow/all-input
proof. No implementation change. DAS size deferred; no install
or commit.
Evidence: HOME/tmp/gcc-task-g4-compat-v169.vwf6PNtf.
PDP6-GCC-RUNTIME-COMPAT-20261205-V169.json.
SHA256: ebac747a0fb9e8622c2e5909fc54c4ef27b6f83eabcc14390d9a89292c78a980.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-COMPAT-20261205-V169.MD.
source_complete=false, deployment_ready=false.


#### G4c3a remaining libgcc contracts (2026-12-05 v169)

- [ ] G4c3b: remaining 40 optional member instances (28 identities),
  core libc, ctype, heap, math, stdio and console adapter.
- [ ] G2 parent and G5-G7.

Cumulative 195/263 instances (108/150 identities) with guest
evidence, 28 instances (14 identities) static classification.
No implementation change. No exhaustive numerical or hosted
runtime proof. DAS size deferred; no install or commit.
Evidence: HOME/tmp/gcc-task-g4-remaining-v169.ycwbjYJp.
PDP6-GCC-RUNTIME-REMAINING-REBASE-20261205-V169.json.
SHA256: ea5989f88652a5a1de72fc34e42fcb326827e7587054040333f09d596d081e20.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-REMAINING-20261205-V169.MD.
source_complete=false, deployment_ready=false.


#### G4c3b1 core libc and ctype semantics (2026-12-05 v170a)

- [ ] G2 parent and G5-G7.

Initial Cartesian search stopped for simulator wall-time cost;
v170a bounded matrix retains 42 completed non-search cells,
adds 32 new cells. No full v170 result or exhaustive proof.
No implementation change. DAS size deferred; no install or commit.
Evidence: HOME/tmp/gcc-task-g4-core-v170.bkryrf6v.
PDP6-GCC-RUNTIME-CORE-20261205-V170A.json.
SHA256: a59614196234308a1e0698e6cc9565c0888f7e3b9f4bc9eb8cdf0ea19f0f7cad.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-CORE-20261205-V170A.MD.
source_complete=false, deployment_ready=false.


#### G4c3b2 remaining optional runtime semantics and G4 closure (2026-12-05 v171a)

- [ ] G2 parent reconciliation and G5-G7.

G4 closed in bounded compiler-facing scope. Finite witness
execution, not full dynamic path or pricing proof. Initial GCC
variadic include-path error and veneer oracle literal corrected.
No implementation change or repeated full execution matrix.
DAS size deferred; no production installation or commit.
Evidence: HOME/tmp/gcc-task-g4-optional-v171.aEGLRAAl.
PDP6-GCC-RUNTIME-FINAL-20261205-V171A.json.
SHA256: b34aa99ca3dee98402e5f076322649f555b735e1b9784869b6bb4d128ed93bcd.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-OPTIONAL-FINAL-20261205-V171A.MD.
source_complete=false, deployment_ready=false.


#### G5a1 scalar domain / named record array selector repair (2026-12-05 v172a)

- [ ] General scalar predicate, standalone-store pricing and
  remaining G5 semantic/cost domains.
- [ ] G2 parent and G6-G7.

Initial wider failure and shared dump collision not counted as
passing. No measured speed/RAM comparison, production install or
commit. DAS size deferred. G4 member identities retained.
Evidence: HOME/tmp/gcc-task-g5-scalar-v172.hmeqK0bG.
Candidate: prefix-v172a.
PDP6-GCC-SCALAR-DOMAIN-REPAIR-20261205-V172A.json.
SHA256: fe8c547af8712f2a3c3c3ca5aba521cd8a8253390bb68f12c001861e1d7a22d0.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SCALAR-DOMAIN-20261205-V172A.MD.
source_complete=false, deployment_ready=false.


#### G5a2 compiler evidence rebase (2026-12-05 v173)

- [ ] General scalar predicate, standalone-store pricing and
  remaining G2/G5 semantic domains; G6/G7.

No production change in v173. Retained object-level evidence
is not a full historical guest replay or general semantic proof.
No speed measurement or deployment. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-rebase-v173.0gIYadBB.
PDP6-GCC-SCALAR-DOMAIN-REBASE-20261205-V173.json.
SHA256: 116108f693ac36e29cc6525ba95ff5e4dcc8ec6d199a717f8ea7937d596676e0.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SCALAR-DOMAIN-REBASE-20261205-V173.MD.
source_complete=false, deployment_ready=false.


#### G5a3a direct standalone scalar-store pricing (2026-12-05 v174a)

- [ ] G5a3b: general scalar MEM predicate and remaining
  standalone store forms, including metadata/frame fallback.
- [ ] Remaining G2/G5 semantic/pricing and G6-G7.

No observed code-size or measured speed improvement; bounded
model prices, not physical timing. No general predicate proof,
full historical replay, production installation or commit.
DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-store-price-v174.Cq0jVXly.
Candidate: prefix-v174a.
PDP6-GCC-SCALAR-PRICE-FINAL-20261205-V174A.json.
SHA256: 5135e05614b4f3fabe02de990887b8ba66965f280bd97e46c1cb6ed86e7092c3.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SCALAR-PRICE-20261205-V174A.MD.
source_complete=false, deployment_ready=false.


#### G5a3b1 scalar field insert correctness repair (2026-12-05 v175a)

- [ ] General metadata/frame fallback predicate and remaining
  standalone-store pricing; other G2/G5 domains; G6/G7.

Bounded local qualification, not all-CPU or all-metadata proof.
No measured speed/RAM change, production install or commit.
DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-scalar-metadata-v175.FZ2Z5ozH.
Candidate: prefix-v175a.
PDP6-GCC-SCALAR-FIELDS-FINAL-20261205-V175A.json.
SHA256: 59c61f031017f3a01a9a838e735eaafe68685fa5e4aa54e2b393e636577e24b8.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SCALAR-FIELDS-20261205-V175A.MD.
source_complete=false, deployment_ready=false.


#### G5a3b2a scalar metadata and frame qualification (2026-12-05 v176a)

- [ ] G5a3b2b: bind broad-only classification to actual legal
  producer/consumer RTL; general frame fallback and remaining
  standalone store pricing.
- [ ] Remaining G2/G5 domains and G6-G7.

Initial compile-only/stdio fixture links excluded; all final cells
executed. No new implementation change, speed/RAM measurement,
production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-frame-v176.Gl2gFElM.
Candidate: prefix-v175a.
PDP6-GCC-SCALAR-METADATA-FINAL-20261205-V176A.json.
SHA256: c0d2ce986e4959fde9478ec7f1711433d0bad0bc7a9fe51152ac444c7d4f285f.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SCALAR-METADATA-20261205-V176A.MD.
source_complete=false, deployment_ready=false.


#### G5a3b2b bounded actual scalar provenance (2026-12-05 v177)

- [ ] Unobserved producer/consumer domains and remaining
  standalone-store / indexed/indirect pricing; G2/G5-G7.

No blanket frame fallback removal or complete predicate proof.
No new compiler defect, implementation change, guest execution,
runtime rebuild, speed/RAM measurement, install or commit.
DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-provenance-v177.Gh7TnT1q.
PDP6-GCC-SCALAR-PROVENANCE-FINAL-20261205-V177.json.
SHA256: 1243744f8d72f3f1c5d75cae237e64b25861f361f7994e2d1ccc166f74b0f728.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SCALAR-PROVENANCE-20261205-V177.MD.
source_complete=false, deployment_ready=false.


#### G5a3c preserving field-store pricing (2026-12-05 v178a)

- [ ] Remaining indexed/indirect and uncertain-metadata
  scalar/store pricing; general fallback producer reachability.
- [ ] Other G2/G5 domains and G6-G7.

No measured RAM/speed improvement or new v176a/v177 replay,
no production installation or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-field-price-v178.nPdMOz2l.
Candidate: prefix-v178a.
PDP6-GCC-FIELD-PRICE-FINAL-20261205-V178A.json.
SHA256: 0fcc446630efca79f6765a92aea8d4f60b3f3db89ac1f321d8211105d62d1100.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-EXPMED-AND-FIELD.MD#field-price.
source_complete=false, deployment_ready=false.


#### G5a3d1 indexed and indirect HRRZM pricing (2026-12-05 v179b)

- [ ] Remaining indexed narrow/field stores and uncertain
  metadata, symbolic indexed and other excluded address forms.
- [ ] General predicate reachability, remaining G2/G5 and G6-G7.

Corrected v179b probe harness explicitly establishes unaligned
MEM metadata; v179a compiler unchanged by this correction.
No measured RAM/speed improvement or exhaustive new guest
EA fixture. No production installation or commit. DAS deferred.
Evidence: HOME/tmp/gcc-task-g5-index-store-v179.k6AtUcWc.
Candidate: prefix-v179a.
PDP6-GCC-INDEX-STORE-FINAL-20261205-V179B.json.
SHA256: a387fab69ff49c3e5e9e71396644f410502f95c63e92e5feaba7e67b44803027.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-INDEX-STORE-20261205-V179B.MD.
source_complete=false, deployment_ready=false.


#### G5a3d2 indexed narrow scalar store pricing (2026-12-05 v180a)

- [ ] G5a3d3 indexed preserving field-store pricing.
- [ ] Other excluded scalar metadata/address forms, general
  fallback provenance, remaining G2/G5 domains and G6-G7.

No measured RAM/speed improvement or exhaustive new guest
EA fixture. No new v176a/v177 replay, install or commit.
DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-narrow-index-v180.fW240mdt.
Candidate: prefix-v180a.
PDP6-GCC-NARROW-INDEX-FINAL-20261205-V180A.json.
SHA256: 1db67a1bc3a572873553b4f6ddfe06074223d466545b85e5ab5a844562ff6c7c.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-NARROW-INDEX-20261205-V180A.MD.
source_complete=false, deployment_ready=false.


#### G5a3d3 indexed preserving field-store pricing (2026-12-05 v181a)

- [ ] Remaining symbolic indexed, indirect and ambiguous
  scalar/field domains; general fallback reachability.
- [ ] Other G2/G5 and G6-G7 obligations.

No measured speed/RAM change or exhaustive new guest EA
fixture, v176a/v177 replay, production installation or commit.
DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-field-index-v181.a5tnl84O.
Candidate: prefix-v181a.
PDP6-GCC-FIELD-INDEX-FINAL-20261205-V181A.json.
SHA256: 38744a78d6fc3e261267d47d3326ffd9ca3af9e01bd7205e79acfb88caa447b6.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-EXPMED-AND-FIELD.MD#field-index.
source_complete=false, deployment_ready=false.


#### G5a3d4 symbolic indexed store pricing (2026-12-05 v182b)

- [ ] Indirect reconstruction and remaining excluded
  scalar/field and metadata domains; fallback reachability.
- [ ] Other G2/G5 and G6-G7 obligations.

No measured speed/RAM improvement, exhaustive symbolic
relocation/guest EA fixture, v176a/v177 replay, install or
commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-symbol-index-v182.9g7JEj9s.
Candidate: prefix-v182a.
PDP6-GCC-SYMBOL-INDEX-FINAL-20261205-V182B.json.
SHA256: 15f3b6826a21bff0afc11481d7fab678737fa41fd6ccdf5a56f471f68f860413.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SYMBOL-INDEX-20261205-V182B.MD.
source_complete=false, deployment_ready=false.


#### G5a3d5a indirect field reconstruction pricing (2026-12-05 v183a)

- [ ] G5a3d5b optional ADDI / PLUS(MEM,Y) output provenance
  and prior unrecognized anonymous price domain.
- [ ] Remaining scalar metadata/fallback and G2/G5-G7.

No natural producer proof from synthetic emitter guest,
measured speed/RAM improvement, new v176a/v177 replay,
production installation or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-rebuild-field-v183.bVRLVwlp.
Candidate: prefix-v183a.
PDP6-GCC-REBUILD-FIELD-FINAL-20261205-V183A.json.
SHA256: adad35f19d10ee2ef4cf07a80d40ddbbc8767e1d9ef127e34d6dc2ac3b2862e7.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-REBUILD-FIELD-20261205-V183A.MD.
source_complete=false, deployment_ready=false.


#### G5a3d5b displaced indirect field selector repair (2026-12-05 v185a)

- [ ] Natural derived-address producer reachability, AC0
  alias/interference, remaining scalar metadata/fallback,
  pair operands and G2/G5-G7 obligations.

Initial minimal expected octal word corrected by masking;
ad hoc tools PYTHONPATH corrected. No new displacement
cost estimate, measured RAM/speed improvement, installation
or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-selector-v185.hubMx1VS.
Candidate: prefix-v185a.
PDP6-GCC-SELECTOR-FINAL-20261205-V185A.json.
SHA256: 933b3ff24ca41fe3b37b2525109a861d660cd1b227e5953001df6a6e5ebf16d8.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SELECTOR-20261205-V185A.MD.
source_complete=false, deployment_ready=false.


#### G5a3d5c AC0 field reconstruction provenance (2026-12-05 v186)

- [ ] Natural split-store AC0 and derived-address producer reachability,
  remaining alias/interference, scalar metadata/fallback, pair
  operands and G2/G5-G7.

No natural failure established, no compiler change or runtime rebuild,
measured RAM/speed change, install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-ac0-v186.rWwOb7L0.
Candidate: HOME/tmp/gcc-task-g5-selector-v185.hubMx1VS/prefix-v185a.
PDP6-GCC-AC0-FINAL-20261205-V186.json.
SHA256: 542d8ad93a379d3adaaf79cc1c2759e662fca53a77cc5850b0e8053e9f43dfed.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-AC0-PROVENANCE-20261205-V186.MD.
source_complete=false, deployment_ready=false.


#### G5a3d5d named packed scalar lowering (2026-12-05 v187c)

- [ ] Natural nested split-store AC0 and derived-address reachability,
  remaining scalar metadata/fallback, general alias/interference,
  pair operands and G2/G5-G7.

No measured RAM/speed improvement, full cross-CPU sweep,
production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-split-v187.2h2wI2TG.
Candidate: prefix-v187c.
PDP6-GCC-PACKED-NAMED-FINAL-20261205-V187C.json.
SHA256: 89168a42a186555c5145110fcddbc90fc8de57336bf5bf7928c923deae16e390.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-ADDRESSING.MD#packed-named.
source_complete=false, deployment_ready=false.


#### G5a3d5e volatile packed array and parameter lowering (2026-12-05 v188a)

- [ ] Natural nested split-store AC0 and derived-address reachability,
  remaining scalar metadata/fallback, general alias/interference,
  pair operands and G2/G5-G7.

No measured RAM/speed improvement, full cross-CPU sweep,
production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-volatile-array-v188.nLJBW3G3.
Candidate: prefix-v188a.
PDP6-GCC-PACKED-VOLATILE-ARRAY-FINAL-20261205-V188A.json.
SHA256: eb1e17d9a49d821844ac8576ae18f08fdbef7f8b77111a2664e30795a1e95e4e.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-ACCESS.MD#packed-volatile-array.
source_complete=false, deployment_ready=false.


#### G5a3d5f dynamic packed parameter subobjects (2026-12-05 v189a)

- [ ] Natural nested split-store AC0 and derived-address reachability,
  remaining scalar metadata/fallback, general alias/interference,
  pair operands and G2/G5-G7.

No measured RAM/speed improvement, full cross-CPU sweep,
production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-param-array-v189.cDz1WP8S.
Candidate: prefix-v189a.
PDP6-GCC-PACKED-PARAM-ARRAY-FINAL-20261205-V189A.json.
SHA256: c60f4b95d118ec20aa730e31fa3a22bb0750a31dd729c8b6e979c358149560b3.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-ADDRESSING.MD#packed-param-array.
source_complete=false, deployment_ready=false.


#### G5a3d5g packed subobjects of named enclosing aggregates (2026-12-05 v190a)

- [ ] Natural nested split-store AC0 and derived-address reachability,
  remaining scalar metadata/fallback, general alias/interference,
  pair operands and G2/G5-G7.

No measured RAM/speed improvement, full cross-CPU sweep,
production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-nested-root-v190.89o7BPl1.
Candidate: prefix-v190a.
PDP6-GCC-PACKED-NESTED-ROOT-FINAL-20261205-V190A.json.
SHA256: 11ed037e17e9f8a7d22918fe66faea2699e250cac79e2184488746b2c2cf792f.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-ADDRESSING.MD#packed-nested-root.
source_complete=false, deployment_ready=false.


#### G5a3d5h packed indirect and parameter enclosing roots (2026-12-05 v191a)

- [ ] Natural nested split-store AC0 and derived-address reachability,
  remaining scalar metadata/fallback, general alias/interference,
  pair operands and G2/G5-G7.

No measured RAM/speed improvement, full cross-CPU sweep,
production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-indirect-root-v191.xJho5gAd.
Candidate: prefix-v191a.
PDP6-GCC-PACKED-INDIRECT-ROOT-FINAL-20261205-V191A.json.
SHA256: 0c8a9b71af336ef7cd0b0ba7e58e3150759442a00d67b6b38cc6a78ec8ec18e6.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-ADDRESSING.MD#packed-indirect-root.
source_complete=false, deployment_ready=false.


#### G5a3d5i packed union root qualification (2026-12-05 v192)

- [ ] Natural nested split-store AC0 and derived-address reachability,
  remaining scalar metadata/fallback, general alias/interference,
  pair operands and G2/G5-G7.

No compiler change, runtime rebuild, measured RAM/speed improvement,
full cross-CPU sweep, production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-union-root-v192.wxtrpVHL.
Candidate remains v191a.
PDP6-GCC-PACKED-UNION-FINAL-20261205-V192.json.
SHA256: fefc246890c827003c14b0ea4cc59ba773730ef286ed3ca709550d8babcf86f5.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-LAYOUT.MD#packed-union.
source_complete=false, deployment_ready=false.


#### G5a3d5j packed byte-stride subobjects of word roots (2026-12-05 v193a)

- [ ] Natural nested split-store AC0 and derived-address reachability,
  mixed dynamic word/byte strides and narrower fields, remaining scalar
  metadata/fallback, alias/interference, pair operands and G2/G5-G7.

No measured RAM/speed improvement; corrected dynamic access requires
more instructions than the old erroneous sequence. No full cross-CPU
sweep, production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-mixed-stride-v193.D4Kn96qw.
Candidate: prefix-v193a.
PDP6-GCC-PACKED-MIXED-STRIDE-FINAL-20261205-V193A.json.
SHA256: b9306acca0ff762b36dd59bb387f8bc2754f30000ab19bf858c30430aaafa462.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-LAYOUT.MD#packed-mixed-stride.
source_complete=false, deployment_ready=false.


#### G5a3d5k combined packed word/byte stride qualification (2026-12-05 v194)

- [ ] Natural nested split-store AC0 and derived-address reachability,
  mixed-stride pair fields, general scalar metadata/fallback,
  alias/interference, exceptional RTL and G2/G5-G7.

No compiler change, runtime rebuild, measured RAM/speed improvement,
full cross-CPU sweep, production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-mixed-grid-v194.cHiCCilo.
Candidate remains v193a.
PDP6-GCC-PACKED-MIXED-GRID-FINAL-20261205-V194.json.
SHA256: 43f5ef21c1883c73679f77eb0d81491eafefa54b6d48387e56f7fe9cd4df34d3.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-LAYOUT.MD#packed-mixed-grid.
source_complete=false, deployment_ready=false.


#### G5a3d5l mixed-stride D-format pair fields (2026-12-06 v195b)

- [ ] Natural nested split-store AC0 and derived-address reachability,
  mixed-stride SCmode, volatile/memory-home pair fields, general
  scalar metadata/fallback, alias/interference and G2/G5-G7.

No measured RAM/speed improvement, full cross-CPU sweep,
production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-mixed-pair-v195.ygrXOtFC.
Candidate: prefix-v195b.
PDP6-GCC-PACKED-MIXED-PAIR-FINAL-20261206-V195B.json.
SHA256: 5de649ba98bc3b7738af310abdfd73ee4e3ee93cfbdca73ca40fb5b8e7da2136.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-LAYOUT.MD#packed-mixed-pair.
source_complete=false, deployment_ready=false.


#### G5a3d5m volatile and memory-home D-format pairs (2026-12-06 v196a)

- [ ] Mixed-stride SCmode and other pair layouts; repeated middle
  word accesses and volatile physical transaction semantics.
- [ ] Natural nested split-store AC0 and derived-address reachability,
  remaining scalar metadata/fallback, alias/interference and G2/G5-G7.

No measured RAM/speed improvement, full cross-CPU sweep,
production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-volatile-pair-v196.RCR84OqQ.
Candidate: prefix-v196a.
PDP6-GCC-PACKED-VOLATILE-PAIR-FINAL-20261206-V196A.json.
SHA256: 04f8eb4beb5fc46909ad7fcdbce5437fcc2748104cd652c369f27b89bcce1342.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-ACCESS.MD#packed-volatile-pair.
source_complete=false, deployment_ready=false.


#### G5 packed SF and full-width constant conversion (2026-12-06 v197b)

- [ ] Remaining packed pair modes, volatile transaction semantics,
  nested AC0 interference, derived reachability, and G2/G5-G7 coverage.

Candidate: HOME/tmp/gcc-packed-sf-v197.nauzWRgi/prefix-v197b.
Manifest: PDP6-GCC-PACKED-SF-FINAL-20261206-V197B.json.
SHA256: 287d3215f8eed03d9554e9595a04db383558e14dfcc71cfc7a905a5c412d8bec.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-ACCESS.MD#packed-sf.
No production install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 shared-word packed pair accesses (2026-12-06 v198b)

- [ ] Mixed-stride SCmode, other pair layouts, dynamic volatile
  bus-level qualification, AC0/derived reachability and G2/G5-G7.

Candidate: HOME/tmp/gcc-packed-pair-v198.FRBL3kd1/prefix-v198b.
Manifest: PDP6-GCC-PACKED-PAIR-ACCESS-FINAL-20261206-V198B.json.
SHA256: a6fe77351739decf3aa9084091aaf4a3f9462d0eccd9fe35f9b7767ba18f7188.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-ACCESS.MD#packed-pair-access.
No production install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 packed integer pairs (2026-12-06 v199b)

- [ ] Mixed-stride SCmode and other pair layouts, dynamic volatile
  bus-level qualification, AC0/derived reachability and G2/G5-G7.

Candidate: HOME/tmp/gcc-packed-di-v199.XueslEgu/prefix-v199b.
Manifest: PDP6-GCC-PACKED-DI-FINAL-20261206-V199B.json.
SHA256: 9a92ff147599b42ffbaf2d0d6010d7270479e0344a0bdc6fab5977bebd01fadc.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-ACCESS.MD#packed-di.
No RAM/speed claim, production install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 early packed word store splitting (2026-12-06 v200b)

- [ ] Natural former late split/derived producer reachability,
  symbolic selector normalization control, exact price joining,
  remaining metadata, pair/volatile domains and G2/G5-G7.

Candidate: HOME/tmp/gcc-packed-split-v200.r7JJNpjJ/prefix-v200b.
Manifest: PDP6-GCC-PACKED-SPLIT-FINAL-20261206-V200B.json.
SHA256: 252e090339ae387c61de1eae13a7601404754a524688d0e5a4fb27f196c8f31f.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-ACCESS.MD#packed-split.
No RAM/speed claim, production install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 signed symbolic packed word addresses (2026-12-06 v201a)

- [ ] Exact price joining, natural late split/derived reachability,
  remaining pair/volatile domains and G2/G5-G7.

Candidate: HOME/tmp/gcc-packed-symbol-v201.EWt3mEDi/prefix-v201a.
Manifest: PDP6-GCC-PACKED-SYMBOL-FINAL-20261206-V201A.json.
SHA256: d4d9aa8d3847900a6fda0c3ebbb6cbea9c942757c24a2f599db4484d9461e7fc.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-ADDRESSING.MD#packed-symbol.
No RAM/speed claim, production install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 dynamic packed scalar transactions (2026-12-06 v202a)

- [ ] Remaining SCmode/pair and volatile access families, natural
  late split/derived reachability, exact cost joining and G2/G5-G7.

Candidate: HOME/tmp/gcc-packed-scalar-v202.KLHQL5us/prefix-v202a.
Manifest: PDP6-GCC-PACKED-SCALAR-FINAL-20261206-V202A.json.
SHA256: 804aaa1838997321530a790d43a262f7e1d36d1fd4a64d2ec0efaa09fdb9ace3.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-ACCESS.MD#packed-scalar-transactions.
No physical timing or general RAM/speed claim, production install,
commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 dynamic packed wide bitfields (2026-12-06 v203a)

- [ ] Remaining SCmode/pair and volatile access families, scalar
  metadata/frame and derived reachability, exact cost joining,
  G2/G5-G7.

Candidate: HOME/tmp/gcc-packed-width-v203.iNo9d35x/prefix-v203a.
Manifest: PDP6-GCC-PACKED-WIDE-FINAL-20261206-V203A.json.
SHA256: c5af8a69228bc14e45ca91e004e659257f82fbb628ff37b251a143d4e1e8d478.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-LAYOUT.MD#packed-wide-fields.
No fair RAM/speed comparison with incorrect baseline, physical
timing claim, production install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 embedded packed element addresses (2026-12-06 v204c)

- [ ] Remaining SCmode-specific volatile whole-pair store and
  transaction provenance; scalar metadata/frame and derived
  reachability, exact cost joining, G2/G5-G7.

Candidate: HOME/tmp/gcc-packed-ctor-v204.pRbldIFR/prefix-v204c.
Manifest: PDP6-GCC-PACKED-ELEMENT-FINAL-20261206-V204C.json.
SHA256: 754bf005e362adedef5b57dad9c458f1674ab5a0249b0c13093b3518284662ca.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-ADDRESSING.MD#packed-element-address.
No fair RAM/speed comparison with incorrect baseline, full DAIMOS
integration claim, production install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 packed store cost admission (2026-12-06 v205a)

- [ ] Static/parameter SCmode transaction variants, scalar metadata
  and frame fallbacks, derived address provenance, exact cost
  joining and G2/G5-G7.

Candidate: HOME/tmp/gcc-packed-sc-v205.BqNSuPN2/prefix-v205a.
Manifest: PDP6-GCC-PACKED-PRICE-FINAL-20261206-V205A.json.
SHA256: e4ee02b5fa0f05d6724baede3aa1f08aeb04096ff447aa1a019aa69c81f623b3.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-ACCESS.MD#packed-price.
No natural producer or full timing claim, production install,
commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 SCmode root transactions and scalar provenance (2026-12-06 v206)

- [ ] General fallback producer reachability outside this corpus,
  derived addresses, exact instruction price joining, G2/G5-G7.
- [ ] Future candidate must rebind the v205/v206 supplementary
  SCmode grids as well as the main 844-cell regression.

Compiler remains v205a. Evidence-only checkpoint v206.
Manifest: PDP6-GCC-SC-ROOT-SCALAR-FINAL-20261206-V206.json.
SHA256: aeb6e1c7828ed39c202843343145581d0d20e032c246c84d891fbc629cb1d71f.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SC-ROOT-SCALAR-20261206-V206.MD.
No compiler or runtime change, production install, commit,
physical timing claim or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 derived address provenance and RH18 boundary (2026-12-06 v207)

- [ ] Join remaining emitted forms and prices; classify explicit
  conservative fallback and unobserved producers. G2/G5-G7.
- [ ] Future candidate must rebind new offset grid in addition
  to main and supplementary SCmode grids.

Compiler remains v205a. Evidence-only checkpoint v207.
Manifest: PDP6-GCC-DERIVED-PROVENANCE-FINAL-20261206-V207.json.
SHA256: 332dffdc0a19b36b5c21f3fd0ac8951724a38c0fbfda8c91fe2504e689a50003.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DERIVED-PROVENANCE-20261206-V207.MD.
No compiler/runtime change, physical timing claim, production
install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 emitted instruction price join (2026-12-06 v208)

- [ ] Join 1663 contextual encoded forms to bounded formula/policy
  evidence (886 family, 745 address, 32 unlinked relocation).
  Not a count of missing instructions or necessarily missing hook prices.
- [ ] Reconcile remaining source families beyond packed corpus,
  particularly native floating arithmetic, with current candidate;
  finish G2/G5, G6 and G7.

Compiler remains v205a. Evidence-only checkpoint v208.
Manifest: PDP6-GCC-EMITTED-PRICE-FINAL-20261206-V208.json.
SHA256: 7447dfc1b89e611e490649fb3d8236f2bc102e62782aa38b3d5262d36667eba0.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-EMITTED-PRICE-20261206-V208.MD.
No compiler/runtime change, physical timing claim, production
install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 ordinary indexed word price join (2026-12-06 v209)

- [ ] Join 886 family-dependent and 32 unlinked relocation forms
  (918 remaining v208 contextual forms). Finalize conservative
  policies for address contexts beyond the bounded fixture.
- [ ] Reconcile native floating and other unobserved producers,
  close G2/G5, then G6/G7.

Unchanged v205a compiler; no compiler or model defect established.
Scope: fast AC/core operand aliases and one indirect hop through a
nonaliasing pointer in one 16K core bank; no arbitrary EA claim.
Manifest: PDP6-GCC-ADDRESS-PRICE-FINAL-20261206-V209.json.
SHA256: 1c140d42f0f55d3a9c86ba2dc123868c5e0bd3d80c12c919c1fc9b52b8d4163c.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-ADDRESS-PRICE-20261206-V209.MD.
No new full guest sweep, production installation or commit.
source_complete=false, deployment_ready=false.


#### G5 control instruction price join (2026-12-06 v210)

- [ ] Join 138 shift, 70 byte-pointer, 45 multiply/divide, 10 BLT,
  9 stack and 32 unlinked relocation forms (304 remaining).
- [ ] Reconcile native floating and other unobserved producers,
  out-of-fixture policies, close G2/G5, then G6/G7.

Unchanged v205a; no compiler or model defect established.
Bounded executive fast-AC/16K core fixture; no arbitrary timing,
interrupt or arithmetic-flag qualification. Independent manual
revision bound by old/new hash, executable inputs unchanged.
Manifest: PDP6-GCC-CONTROL-PRICE-FINAL-20261206-V210.json.
SHA256: 9168ad670e1b438ad72746838e1437bf089c193164c83a310774fee408baf03f.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-CONTROL-PRICE-20261206-V210.MD.
No new full guest sweep, production installation or commit.
source_complete=false, deployment_ready=false.


#### G5 shift instruction price join (2026-12-06 v211)

- [ ] Native DAS changes require separate requalification.
- [ ] Join 70 byte-pointer, 45 multiply/divide, 10 BLT, 9 stack,
  32 unlinked relocation forms (166 remaining).
- [ ] Reconcile native floating and other unobserved producers,
  out-of-fixture policies, close G2/G5, then G6/G7.

Unchanged v205a; no compiler or model defect established.
Bounded executive fast-AC/16K core fixture; no arbitrary timing,
interrupt or full native DAS qualification.
Manifest: PDP6-GCC-SHIFT-PRICE-FINAL-20261206-V211.json.
SHA256: 2375a14e8cc3ed14cdfb57a35972435ce9307ef2615cb71f876df31b6b6605bf.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SHIFT-PRICE-20261206-V211.MD.
No new full guest sweep, production installation or commit.
source_complete=false, deployment_ready=false.


#### G5 byte instruction price join (2026-12-06 v212a)

- [ ] General byte contexts beyond the fixed inner unit-index/core
  indirect and IBP even-Y fixture need explicit policy.
- [ ] Join 45 multiply/divide, 10 BLT, 9 stack and 32 unlinked
  relocation forms (96 remaining).
- [ ] Reconcile native floating and other unobserved producers,
  native DAS requalification and out-of-fixture policies, close
  G2/G5, then G6/G7.

Unchanged v205a. No compiler semantic or general cost-hook defect
established. The old fixed-address model remains valid in its scope.
Manifest: PDP6-GCC-BYTE-PRICE-FINAL-20261206-V212A.json.
SHA256: dd47d9f55514dcfd0f92d21ef1b6b3e557d018ec57ecce5fc559a92633005a9d.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-BYTE-PRICE-20261206-V212A.MD.
No new full guest sweep, production installation or commit.
source_complete=false, deployment_ready=false.


#### G5 multiply/divide price join (2026-12-06 v213)

- [ ] Exceptional arithmetic, minimum negative input, overflow and
  flags require explicit policy beyond new success fixture.
- [ ] Join 10 BLT, 9 stack and 32 unlinked relocation forms (51).
- [ ] Reconcile native floating and other unobserved producers,
  native DAS requalification and out-of-fixture policies, close
  G2/G5, then G6/G7.

Unchanged v205a. No compiler or timing-model defect established.
Manifest: PDP6-GCC-MULDIV-PRICE-FINAL-20261206-V213.json.
SHA256: 0f6540f26f39e4811fa0d1b7bd07a933087dad120639a9cf82dbb075b4afcda7.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-MULDIV-PRICE-20261206-V213.MD.
No new guest sweep, production installation or commit.
source_complete=false, deployment_ready=false.


#### G5 BLT price join (2026-12-06 v214)

- [ ] BLT interrupt/restart, wrap, code/control-AC overlap and lengths
  outside the selected grid require explicit policy. Final control
  AC remains architecturally unspecified.
- [ ] Join 9 stack and 32 unlinked relocation forms (41).
- [ ] Reconcile native floating and other unobserved producers,
  native DAS requalification and out-of-fixture policies, close
  G2/G5, then G6/G7.

Unchanged v205a. No compiler or timing-model defect established.
Manifest: PDP6-GCC-BLT-PRICE-FINAL-20261206-V214.json.
SHA256: 34f660166cff71013b7e74912eb20f94c3ac3831a4c97e7476bd00ac7336c4f9.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-BLT-PRICE-20261206-V214.MD.
No new guest sweep, production installation or commit.
source_complete=false, deployment_ready=false.


#### G5 stack price join (2026-12-06 v215)

- [ ] Requalify current DAS source and rebuilt host tool before
  current-source closure; native DAS qualification remains open.
- [ ] Join 32 unlinked relocation forms. All 886 v208 context-family
  forms now have bounded formula membership.
- [ ] Stack RH wrap, interrupt delivery, SP aliases and other
  out-of-fixture paths require explicit policy. Reconcile native
  floating and other unobserved producers; close G2/G5, then G6/G7.

Retained v205a. No compiler or timing-model defect established.
Manifest: PDP6-GCC-STACK-PRICE-FINAL-20261206-V215.json.
SHA256: f86291e8e40cf8bcb0ed1b6e937e3f725c6d04964eae01307e66fdd0fdb8f031.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-STACK-PRICE-20261206-V215.MD.
No new guest sweep, production installation or commit.
source_complete=false, deployment_ready=false.


#### G5 relocation price join (2026-12-06 v216)

- [ ] Consolidate per-form v208-v216 acceptance evidence and explicit
  out-of-fixture policies; no G5/source closure inferred.
- [ ] Requalify current DAS sources and rebuilt host tool; native DAS
  acceptance separate. Reconcile native floating and other unobserved
  producers; close G2/G5, then G6/G7.

Retained v205a. No compiler, linker or timing-model defect established.
Manifest: PDP6-GCC-RELOCATION-PRICE-FINAL-20261206-V216.json.
SHA256: 3907ea40a66c1c42bfe4665c12eb6c83bedada84104176c97ec3df06f9ba5b26.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RELOCATION-PRICE-20261206-V216.MD.
No new guest sweep, production installation or commit.
source_complete=false, deployment_ready=false.


#### G5 consolidated emitted price ledger (2026-12-06 v217)

- [ ] Requalify current DAS host sources and rebuilt binary; native
  DAS acceptance separate. Retained v205a source/tool identities
  remain unchanged.
- [ ] Bind current native floating and remaining unobserved source
  producers; resolve supported out-of-fixture policy applicability.
- [ ] Close G2/G5, compute finite G6 acceptance, G7 private build.

No new emulator runs, compiler/cost table changes, install or commit.
Manifest: PDP6-GCC-PRICE-LEDGER-FINAL-20261206-V217.json.
SHA256: 19e5226a89049b7c55db308b6d307841fc62d7931303a3e06f7c29eee8516a33.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PRICE-LEDGER-20261206-V217.MD.
source_complete=false, deployment_ready=false.


#### G5 current host DAS requalification (2026-12-06 v218)

- [ ] Native DAS overlay acceptance remains separate.
- [ ] Bind native floating and other unobserved source producers;
  resolve supported out-of-fixture policy applicability; close G2/G5,
  compute G6 acceptance, G7 private build.

Private prefix HOME/tmp/gcc-das-host-v218.qWzTNH9h/prefix-v218.
No compiler change, new guest sweep, installation or commit.
Manifest: PDP6-GCC-DAS-HOST-REQUALIFICATION-FINAL-20261206-V218.json.
SHA256: 4d8a988375a526e2f993c89d0ea97f6d9504196c14a8d86be3091d8069021193.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-QUALIFICATION.MD#host-requalification.
source_complete=false, deployment_ready=false.


#### G5 floating evidence rebind (2026-12-06 v219)

- [ ] Investigate RAM regression first: 36 TEXT increases (max 33),
  44 observed stack increases (max 12), 44 modeled tick increases
  (max 7258701). O0 mixed-op frame increment 12->22 already at
  v196a, unchanged v205a. Identify introducing change and minimize
  safe temporary use without reverting correctness fixes.
- [ ] Join 18 rounded FP, 2 FADRI and 83 other forms, cover remaining
  supported source paths and policies; close G2/G5, then G6/G7.
  Native DAS overlay remains separate.

Unchanged v205a/v218. Two identical audit reports; no full guest
sweep, production installation or commit.
Manifest: PDP6-GCC-FLOATING-REBIND-FINAL-20261206-V219.json.
SHA256: cbdd822048b01169bc8461d83a6e6db0158ff73f50e7b0a3a579024d073c67cd.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-AND-OBSERVER-QUALIFICATION.MD#floating-rebind.
source_complete=false, deployment_ready=false.


#### G5 split-pair frame repair (2026-12-06 v220b)

- [ ] Rebuild 20 archives and rebind G3, synthetic and transaction
  observer evidence; regenerate current emitted form ledger. Retained
  v218 DAS host tools unchanged, concurrent V4 source changes open.
- [ ] Review four O2 +1-word packed-double cases and eight remaining
  O0 F115 +13-word cases vs F119. Preserve v140 correctness. Inspect
  raw CONST_DOUBLE dump nondeterminism if semantically relevant.
- [ ] Join native FP and remaining ordinary/source forms, policies;
  close G2/G5-G7. Native DAS separate.

Private prefix HOME/tmp/gcc-frame-v220.5RpypukQ/prefix-v220b.
No full guest sweep, production installation or commit.
Manifest: PDP6-GCC-FRAME-REPAIR-FINAL-20261206-V220B.json.
SHA256: 5414af24bea719ff3eefc38e3ab2057c882f81e3bb990ed5fc79e8a422a6d192.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-FRAME-REPAIR-20261206-V220B.MD.
source_complete=false, deployment_ready=false.


#### G5 current runtime and host DAS rebind (2026-12-06 v221)

- [ ] Rebind synthetic injections, current producer and transaction
  observers. Join 112 pending shapes (20 FP, 92 integer). Review
  residual size increases and supported source/policy coverage.
- [ ] Close G2/G5, G6 computed acceptance, G7 private build.
  Native DAS separate. No production installation.

Private prefix HOME/tmp/gcc-runtime-v221.7VFGSCf8/prefix-v221.
Manifest: PDP6-GCC-RUNTIME-REBIND-FINAL-20261206-V221.json.
SHA256: 12354b44f05eb2544970f2e45576d3e5edfbd36d0e983f6b1ef36b317eb1ea5a.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-AND-OBSERVER-QUALIFICATION.MD#runtime-archives-and-host-das-equivalence.
source_complete=false, deployment_ready=false.


#### G5 static ownership follow-up (v221a)

#### G5 injection and transaction rebind (2026-12-06 v222)

- [ ] Rebind natural producer provenance and trace controls; complete
  112 remaining price joins. Current V5 DAS host requalification open;
  retained v221 source and tools used. G2/G5-G7 remain open.

Manifest: PDP6-GCC-OBSERVER-REBIND-FINAL-20261206-V222.json.
SHA256: 8053097de5d7373b3a8597aafc87474eda6ff3e27370aef52c971c69cdc19beb.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-AND-OBSERVER-QUALIFICATION.MD#injection-and-marked-memory-requests.
source_complete=false, deployment_ready=false.


#### G5 current producer provenance and V5 host equivalence (v223)

- [ ] Join 112 remaining forms (20 FP, 92 integer). Close supported
  producer/policy inventory, including unobserved paths, then G2/G5,
  G6/G7. Residual size regressions remain. No production install.

Manifest: PDP6-GCC-PROVENANCE-REBIND-FINAL-20261206-V223.json.
SHA256: edcfc6590685bfd496723532eff88b08d8249504260ae8ae695337cb62096c40.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-AND-OBSERVER-QUALIFICATION.MD#natural-producers-and-host-das-equivalence.
source_complete=false, deployment_ready=false.


#### G5 current integer form joins (v224)

- [ ] Join 20 FP forms; finish supported source producers and policy
  closure. Current V6 host source rebind pending; exact qualified V5
  snapshots retained. DSH Makefile still frozen. Residual size review,
  G2/G5, G6/G7 open. No production install.

Manifest: PDP6-GCC-INTEGER-JOIN-FINAL-20261206-V224.json.
SHA256: 7ac593233d2c3e086bb4a3c5dda1a6d8470865517a3a2620a86ca966876b1df7.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-INTEGER-JOIN-20261206-V224.MD.
source_complete=false, deployment_ready=false.


#### G5 Type 166 narrow unsigned FP conversion repair (v225)

- [ ] Rebuild archives, G3, natural/synthetic/observer/producer
  rebinds; regenerate actual v225 form ledger. Old FADRI immediate
  classification invalid. Join normalized FP and remaining source
  policies. V5 host retained, newer DAS source rebind pending.
- [ ] G2/G5, G6/G7, residual size review. No production install.

Manifest: PDP6-GCC-NARROW-FLOAT-FINAL-20261206-V225.json.
SHA256: 6d3029ec66aa5083306bb3f7676c6f1eb6bdd51ca576eda2d773df54c9ac2e72.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-NARROW-FLOAT-REPAIR-20261206-V225.MD.
source_complete=false, deployment_ready=false.


#### G5 current runtime and form rebind (v226)

- [ ] Synthetic/transaction/producer rebinds, 18 FP joins, finite
  source/policy closure. Retained V5 host source; newer DAS/DSH
  reconciliation pending. G2/G5-G7, residual size review.

Manifest: PDP6-GCC-RUNTIME-REBIND-FINAL-20261206-V226.json.
SHA256: 651eee63167c01659740ec5328489636f93009b8fa61e3aa3af88277f184f032.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-AND-OBSERVER-QUALIFICATION.MD#corrected-runtime-and-emitted-inventory.
source_complete=false, deployment_ready=false.


#### G5 current normalized floating joins (v227)

- [ ] Rebind synthetic controls, observer transactions and producer
  provenance to v225. Finish finite source/policy coverage, residual
  size review, G2/G5-G7 and current host source reconciliation.

Manifest: PDP6-GCC-FLOATING-JOIN-FINAL-20261206-V227.json.
SHA256: 5a345c697a1e63c2a11addd21d6e7ddf3476f6dfec6c65808725e74da7941ce7.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-FLOATING-JOIN-20261206-V227.MD.
source_complete=false, deployment_ready=false.


#### G5 current synthetic and transaction rebind (v228)

- [ ] Rebind natural derived/scalar producer traces and positive
  metadata controls. Complete finite supported producer and policy
  coverage, residual size review, G2/G5-G7; host source reconciliation.

Manifest: PDP6-GCC-OBSERVER-REBIND-FINAL-20261206-V228.json.
SHA256: 53235d24ed294341944ede26d172284ca461ecb5ea57bc84f613891103edea91.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-AND-OBSERVER-QUALIFICATION.MD#synthetic-controls-and-transaction-replay.
source_complete=false, deployment_ready=false.


#### G5 current extended producer provenance and V8 host equivalence (v229)

- [ ] Close finite supported producer/policy inventory including
  unobserved paths, residual size review, G2/G5, G6/G7. DSH Makefile
  freeze remains. No production install.

Manifest: PDP6-GCC-PROVENANCE-REBIND-FINAL-20261206-V229.json.
SHA256: 6f3398a0644339a5b78038f4af1dd782456750799607e7b3621009129b0b5655.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-AND-OBSERVER-QUALIFICATION.MD#corrected-producer-and-staged-das-equivalence.
source_complete=false, deployment_ready=false.


#### G2 current source inventory (v230)

- [ ] Join actual static operand/result/address classes, 121
  remaining dynamic roots and 104 lowering roots to current
  transitive helper and producer evidence. Reuse earlier reviewed
  families, resolve unsupported and unobserved paths explicitly.
- [ ] G2/G5 closure, residual size review, G6/G7. V9 host source
  reconciliation and DSH freeze pending; no production install.

Manifest: PDP6-GCC-SOURCE-INVENTORY-FINAL-20261206-V230.json.
SHA256: f2c04e01ffe3abfa7782fcce1651396c671bcbbf7e2d78460692a57de33a2de9.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SOURCE-INVENTORY-20261206-V230.MD.
source_complete=false, deployment_ready=false.


#### G2 static ordinary-word context extension (v231)

- [ ] 12 special opcodes in 22 static alternatives; complete
  constraint/sequence joins, 121 dynamic and 104 lowering roots.
- [ ] G2/G5 closure, residual size review, G6/G7; current host
  source and DSH freeze reconciliation. No production install.

Manifest: PDP6-GCC-STATIC-WORD-FINAL-20261206-V231.json.
SHA256: e34f2766f19d79f05b6d4347ac04c19d0457b9b193c7ef97133fbf22e9dfcbdd.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-STATIC-WORD-20261206-V231.MD.
source_complete=false, deployment_ready=false.


#### G2 static special context extension (v232)

- [ ] Full 382 static alternative constraint/sequence joins, 121
  dynamic and 104 lowering roots; no inference of full reachability.
- [ ] G2/G5 closure, residual size review, G6/G7; current host
  source and DSH freeze reconciliation. No production install.

Manifest: PDP6-GCC-STATIC-SPECIAL-FINAL-20261206-V232.json.
SHA256: fdaeba86c17402d6622b1e0aa39731937349efbd0c9fc0925fa7a1484f516279.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-STATIC-SPECIAL-20261206-V232.MD.
source_complete=false, deployment_ready=false.


#### G2 static sequence and length audit (v233)

- [ ] Rebind v233 archives, hooks, synthetic and transaction/producer
  observers and form ledger. Join 283 unwitnessed static templates,
  121 dynamic and 104 lowering roots; G2/G5, G6/G7 remain open.

Manifest: PDP6-GCC-STATIC-LENGTH-FINAL-20261206-V233.json.
SHA256: 598ee9d5c111d8e3e1282a366cf774f272d6b43a6c84198adde0303d60bd6d61.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-STATIC-LENGTH-20261206-V233.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 current compiler rebind (v234)

- [ ] Join 283 unwitnessed static templates and full operand/sequence
  contexts, 121 dynamic and 104 lowering roots; G2/G5, G6/G7 open.
  Live DAS/DSH freeze reconciliation; no production installation.

Manifest: PDP6-GCC-REBIND-FINAL-20261206-V234.json.
SHA256: d49a27bc4ff9fea98882da1fcfce9f99926ffd7fea8939c072375b8c1095d335.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-EVIDENCE-REBIND.MD#instruction-length-correction.
source_complete=false, deployment_ready=false.


#### G2/G5 static count template context extension (v235)

- [ ] 241 static templates still lack natural or synthetic printer
  witnesses. Complete semantic/RTL and operand/sequence reconciliation
  (283 prior review obligations), 121 dynamic and 104 lowering roots.
- [ ] KCC shared binary drift detected; separate probe prefix without
  KCC; no new KCC qualification. Current DAS/DSH source reconciliation,
  G2/G5, G6/G7, residual size review. No production installation.

Manifest: PDP6-GCC-COUNT-CONTEXT-FINAL-20261206-V235.json.
SHA256: 0c07ce56300de8b7269a7868cd58764631b409dcadff232b1514da2953ccf458.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-COUNT-CONTEXT-20261206-V235.MD.
source_complete=false, deployment_ready=false.


#### G2 AC0 indexed-immediate and sign-store repair (v236)

- [ ] Rebind new cc1 v236 runtime, floating hooks, injection,
  transaction, producer, form and source context inventories.
- [ ] Resume Boolean/halfword context matrix; initial failed broad
  probe not accepted. Prior 42 count witnesses need current rebind;
  241 still unwitnessed, 121 dynamic and 104 lowering roots open.
  Live KCC/DAS/DSH reconciliation; G2/G5, G6/G7 open.

Manifest: PDP6-GCC-INDEX-REPAIR-FINAL-20261206-V236.json.
SHA256: a93cc3f094656c5f7a46799eba19b54cc8712b00e2721dc023e2fef0f0315f6b.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-INDEX-REPAIR-20261206-V236.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 current compiler rebind (v237)

- [ ] Resume Boolean/halfword context matrix; finish all 283 prior
  semantic/RTL/operand/sequence context review obligations,
  121 dynamic and 104 lowering roots. Reconcile live KCC/DAS/DSH,
  residual size review, G6/G7. No production installation.

Manifest: PDP6-GCC-REBIND-FINAL-20261206-V237.json.
SHA256: 489f6e4e70d4c24535e4a19dd31c528088d3c948b1241e0284dee7742c75bd82.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-EVIDENCE-REBIND.MD#indexed-ac0-and-sign-store-constraints.
source_complete=false, deployment_ready=false.


#### G2/G5 Boolean and halfword template contexts (v238)

- [ ] 152 static alternatives still lack an output witness; complete
  all 283 prior semantic/RTL/operand/sequence context reviews, 121
  dynamic and 104 lowering roots. Live tool reconciliation and G6/G7.

Manifest: PDP6-GCC-LOGIC-CONTEXT-FINAL-20261206-V238.json.
SHA256: 92fac019369760519daee91c40ec48555597f35bedb057a92ee47f2bb2077869.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-LOGIC-CONTEXT-20261206-V238.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 ordinary movement and arithmetic contexts (v239)

- [ ] 118 static alternatives still lack an output witness; special
  movement operands, EXCH, multiply/divide, other opcodes and multiword
  sequences remain. Complete 283 prior semantic/RTL/operand/sequence
  context reviews, 121 dynamic and 104 lowering roots, live tools and G6/G7.

Manifest: PDP6-GCC-MOVE-ARITH-FINAL-20261206-V239.json.
SHA256: 9f43f64033537f8bc804bfa71e014d7f9df1f6384960eea52d9584b7b5f6c6c6.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-MOVE-ARITH-20261206-V239.MD.
source_complete=false, deployment_ready=false.


#### G2 DIV single-word literal repair (v240)

- [ ] Rebind current v240 runtime, FP/hooks, synthetic, producer,
  observer, form and static-context evidence. One new synthetic DIV
  witness pending inventory join. Special movement/EXCH and remaining
  multiplication/division and other static contexts remain.
- [ ] Full RTL/semantic/sequence joins, 121 dynamic and 104 lowering
  roots, live KCC/DAS/DSH, residual size review, G6/G7.

Manifest: PDP6-GCC-DIV-LITERAL-FINAL-20261206-V240.json.
SHA256: dec8fb1393607b98e5412d02bdbc58766ba18177709de282c4c8b685738944fe.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DIV-LITERAL-20261206-V240.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 differential compiler rebind (v241)

- [ ] Resume special movement, EXCH and multiplication/division;
  all 283 semantic/RTL/operand/sequence reviews, 121 dynamic and
  104 lowering roots; live tools, residual size review, G6/G7.

Manifest: PDP6-GCC-REBIND-FINAL-20261206-V241.json.
SHA256: 4bc75a90fe0f6c27c366b54a9b50a542c7cbac9306bae23d4b5dc0df45010a89.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-EVIDENCE-REBIND.MD#single-word-division-literal-correction.
source_complete=false, deployment_ready=false.


#### G2/G5 special movement and integer arithmetic (v242)

- [ ] 102 static alternatives lack an output witness; scalar QI/HI
  metadata, test masks, floating, control/stack, multiword sequences.
  All 283 prior semantic/RTL/operand/sequence reviews, 121 dynamic
  and 104 lowering roots, live tools and G6/G7 remain.

Manifest: PDP6-GCC-SPECIAL-CONTEXT-FINAL-20261206-V242.json.
SHA256: 15c82b58ab6b8998e494f20169c837dcf80682837f41fa21892de1ee929844cb.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SPECIAL-CONTEXT-20261206-V242.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 scalar QI and test-mask contexts (v243)

- [ ] 94 static alternatives lack an output witness; floating,
  control/stack and multiword sequences. All 283 prior semantic/RTL/
  operand/sequence reviews remain. Specifically prove or repair
  scalar SI sign_extract upper-bit observability and UNSPEC widths.
  121 dynamic and 104 lowering roots, live tools and G6/G7 remain.

Manifest: PDP6-GCC-SCALAR-MASK-FINAL-20261206-V243.json.
SHA256: c88fad139446212d1b9ebcea4ce90ae49a3c0db831945c8933334459a671c1c0.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SCALAR-MASK-20261206-V243.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 rounded floating arithmetic contexts (v244)

- [ ] 76 static alternatives lack an output witness; control/stack,
  floating comparisons/conversions and multiword sequences. All 283
  semantic/RTL/operand/sequence reviews, 121 dynamic and 104 lowering
  roots, live tools and G6/G7 remain.

Manifest: PDP6-GCC-FP-CONTEXT-FINAL-20261206-V244.json.
SHA256: a432e370bc13a66452382569008aeb4add24a5f46327cf6d8021465302758d33.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-FP-CONTEXT-20261206-V244.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 control flow and stack contexts (v245)

- [ ] 65 static alternatives lack an output witness; multiword
  sequences, including floating comparisons/conversions. All 283
  semantic/RTL/operand/sequence reviews, 121 dynamic and 104 lowering
  roots, live tools and G6/G7 remain.

Manifest: PDP6-GCC-CONTROL-STACK-FINAL-20261206-V245.json.
SHA256: 4bf37e3737768bcab05bbe06eb472452657b816972ad5121c19e2b4f8cd4693f.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-CONTROL-STACK-20261206-V245.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 comparison and widening sequences (v246)

- [ ] 52 unwitnessed alternatives; min/max, conditional assignments,
  pair arithmetic, shifts and byte adjustment. 283 semantic reviews,
  121 dynamic and 104 lowering roots; timing joins and G6/G7 open.

Manifest: PDP6-GCC-COMPARE-SEQUENCE-FINAL-20261206-V246.json.
SHA256: af794737bb7a575f3c52137e0d86a9098f4d5ec5016f188e51f76ffe6edcac1c.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-COMPARE-SEQUENCE-20261206-V246.MD.


#### G2/G5 signed and unsigned min/max sequences (v247)

- [ ] 30 unwitnessed static alternatives; QI extensions, carry,
  pair arithmetic, shifts, masks, byte/stack adjustment. 283 semantic
  reviews, 121 dynamic and 104 lowering roots; timing joins and G6/G7.

Manifest: PDP6-GCC-MINMAX-SEQUENCE-FINAL-20261206-V247.json.
SHA256: 3bdf400935d207495f9fd61dd2f16ae809a2bf430ad9932773df4ccb957a0e78.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-MINMAX-SEQUENCE-20261206-V247.MD.


#### G2/G5 carry overlap repair (v248)

- [ ] Rebind v248 archives/G3/hooks/producer/observer/emitted forms
  and retained static witnesses. 27 remaining unwitnessed static
  alternatives after rebind; 283 semantic reviews, 121 dynamic and
  104 lowering roots. Timing joins, live tools and G6/G7 open.

Manifest: PDP6-GCC-CARRY-REPAIR-FINAL-20261207-V248.json.
SHA256: 2aeb1e720f256b39c3b801b5a7629e8896d14e3383f332e8cb36f5bcade2e629.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-CARRY-REPAIR-20261207-V248.MD.


#### G2/G5 partial v248 evidence rebind (v249)

- [ ] Rebind 844 main producer cells and retained static contexts;
  integrate eight additional index forms into current 2262-form ledger.
  352/379 candidate witnesses, exact list of 27 pending alternatives
  in v249 manifest; 283 semantic reviews, 121 dynamic and 104 lowering
  roots, timing, live tools and G6/G7 still open.

Manifest: PDP6-GCC-REBIND-PARTIAL-20261207-V249.json.
SHA256: 678f463a4b7c86f22fd43e0877a75d0836fad46b4f8749cea5bb05f366a35206.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-EVIDENCE-REBIND.MD#initial-partial-evidence-replay.
source_complete=false, deployment_ready=false.


#### G2/G5 producer and partial static rebind (v250)

- [ ] Rebind remaining 159 candidate witnesses (count, logic, movement
  matrices); qualify 27 unwitnessed static alternatives. 283 semantic
  reviews, 121 dynamic and 104 lowering roots, timing, live tools and
  G6/G7 remain.

Manifest: PDP6-GCC-REBIND-PARTIAL-20261207-V250.json.
SHA256: ae3d5ec8b915ef8c61870e9c5ca73b63c3c9afdc5da481c0b104346f5d45f744.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-EVIDENCE-REBIND.MD#producer-replay-and-partial-static-evidence.
source_complete=false, deployment_ready=false.


#### G2/G5 complete static v248 rebind (v251), raw-pair XOR repair (v252)

- [ ] Rebind historical evidence to new v252 compiler identity using
  precise generated/compiled delta, re-emission and affected probes;
  do not redo initial discovery for the previous 352.
- [ ] Qualify 26 genuinely unwitnessed paths; 283 semantic reviews,
  121 dynamic and 104 lowering roots, timing, live tools and G6/G7 open.

v251 manifest: PDP6-GCC-STATIC-REBIND-FINAL-20261207-V251.json.
SHA256: ef3a30c04c0d4294a8ce25cdf3bef877b6c09672012102c9c1c6b682b91f3549.
v252 manifest: PDP6-GCC-XORDISI-REPAIR-FINAL-20261207-V252.json.
SHA256: 41c53558a5fe206967a60616c4f925878e9a3c6c61523656adfde468da8f172d.
Permanent results: pdp10-doc/TOOLCHAIN/GCC-PDP6-EVIDENCE-REBIND.MD#static-rebind,
GCC-PDP6-XORDISI-REPAIR-20261207-V252.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 complete v252 rebind and pair arithmetic witnesses (v253)

- [ ] Qualify the 21 remaining paths, 283 semantic/context reviews,
  121 dynamic and 104 lowering roots, timing joins, live tools,
  G6/G7. Retain the v133 ADJSP positive-allocation scope.

Manifest: PDP6-GCC-REBIND-FINAL-20261207-V253.json.
SHA256: 0e3329cb2b50eeff48329b48816e735fff8a464453bad05f3f1eab262b6add0f.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-EVIDENCE-REBIND.MD#rebind-and-pair-arithmetic.
source_complete=false, deployment_ready=false.


#### G2/G5 complete static candidate coverage (v254)

- [ ] Resolve 283 semantic/context obligations. Keep static witnesses
  separate from full RTL semantic proof and timing joins.
- [ ] Qualify 121 dynamic emission and 104 lowering roots, reconcile
  live DAS/KCC, complete timing and G6/G7. Do not rediscover the
  379 already qualified candidate alternatives.

Manifest: PDP6-GCC-STATIC-COVERAGE-FINAL-20261207-V254.json.
SHA256: d78c251257b2682f1376a9cd92b37df8489cdf0d7f53acafe3185633a1db8f47.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-STATIC-CANDIDATE-COVERAGE-20261207-V254.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 indexed mask semantic ledger (v255)

- [ ] 266 historical groups / 268 current paths remain. Next
  review Boolean memory/both-destination alias and volatile
  access semantics. Retain independent timing/lowering obligations.
- [ ] 121 dynamic / 104 lowering roots, timing, live tools, G6/G7.

Manifest: PDP6-GCC-SEMANTIC-LEDGER-FINAL-20261207-V255.json.
SHA256: 2ad85175556310c4b7ecbc6d5dd2bf7044db6c799db5e31ac110cb0c4c9bf1f9.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-INDEXED-MASK-SEMANTICS-20261207-V255.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 Boolean memory semantic ledger (v256)

- [ ] 238 original groups / 240 current paths remain.
  Continue Boolean register/immediate and halfword semantics.
  Natural B-pattern production and independent timing/lowering
  obligations remain separate.
- [ ] 121 dynamic / 104 lowering roots, live tools, G6/G7.

Manifest: PDP6-GCC-SEMANTIC-LEDGER-FINAL-20261207-V256.json.
SHA256: 6715d860cfe25e12d1789e8e0201f4f1eff315fa7bff7f7fb77cadc5d877bbb1.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-BOOLEAN-MEMORY-SEMANTICS-20261207-V256.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 Boolean/halfword semantic ledger (v257)

- [ ] 207 original groups / 209 current paths remain.
  Continue HI/QI layout/subreg and address UNSPEC contracts.
  General lowering, timing and volatile producer reviews separate.
- [ ] 121 dynamic / 104 lowering roots, live tools, G6/G7.

Manifest: PDP6-GCC-SEMANTIC-LEDGER-FINAL-20261207-V257.json.
SHA256: 7b695f7565d6d486e603319a66c9665fed79d5609190dff9d90d834d91910e41.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-BOOLEAN-HALFWORD-SEMANTICS-20261207-V257.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 Scalar QI precision repair (v258)

- [ ] 76 historical semantic reviews / 369 historical candidate
  witnesses require v258 rebind; 197 original groups / 199 current
  paths still unreviewed. Rebind all required producer, runtime,
  archive, timing and static evidence. Code425/426 recognition
  and remaining scalar-store/HI/QI layout reviews pending.
- [ ] 121 dynamic / 104 lowering roots, live tools, G6/G7.

Manifest: PDP6-GCC-SCALAR-PRECISION-REPAIR-FINAL-20261207-V258.json.
SHA256: 7c698a25790285daf384b758f88da22253c6e0b57712e107af36f45c847bb9f3.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SCALAR-PRECISION-REPAIR-20261207-V258.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 Precision repair rebind (v259)

- [ ] Continue 197 original semantic groups / 199 current paths:
  HI/QI store/layout, general MOVHI precedence and narrow contracts.
- [ ] 121 dynamic / 104 lowering roots, timing joins, live
  DAS/KCC reconciliation, G6/G7.

Manifest: PDP6-GCC-REBIND-FINAL-20261207-V259.json.
SHA256: 5bf62ffa4e28faa1a547c7a424350f92b35b972d166c77d684e18da90ea6df7d.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-EVIDENCE-REBIND.MD#precision-rebind.
source_complete=false, deployment_ready=false.


## 2026-12-07: PDP-6 GCC narrow conversion repair v260

Three reproduced compiler defects repaired: HI->QI invalid memory
extraction, same-mode logical precision widening, indirect HI
byte-pointer selector loss (two combine transformations). Four old
ICE controls / four repaired compiles; 120 final guest outcomes PASS
on AAP/SIMH; 80 intermediate wrong-result outcomes retained.
924 natural C cells: 912 identical, 12 changed and replayed CLEAN.
Changed root TEXT: O0 +1, O2 -2, Os +1; DATA/BSS unchanged.
563 generated codes / 64 profiles unchanged. Two final audits identical.
Generic compiler changes invalidate current bindings: 379 static and
86 reviewed semantic groups need rebind; 197 original groups / 199
paths unreviewed, 121 dynamic and 104 lowering roots remain.
Conservative subword MEM rule; dynamic loadhi stack/code cost open.
No new semantic closure, install or commit. Next: v260 full bounded
rebind, then remaining narrow semantic obligations and MOVHI priority.
Documentation: pdp10-doc/TOOLCHAIN/GCC-PDP6-NARROW-REPAIR-20261207-V260.MD.
Manifest: pdp10-testkit/manifests/PDP6-GCC-NARROW-REPAIR-FINAL-20261207-V260.json.
SHA256: fa48be6caec9792cd0c385b646be8e76c80c53571bae16d51327ade7c6a46055.
source_complete=false, deployment_ready=false.

## 2026-12-07: PDP-6 GCC narrow repair rebind v261

Private v260 compiler unchanged. Rebuilt 20 archives / 263 members,
72 G3 objects and 300 FP TUs identical. 924 natural C cells:
912 unchanged, 12 packed-record deltas independently linked; 723921
RTL annotations, 924 producer cells / 376 scalar observers, 8 exact
late alternative count deltas. 5832 declarations, 24 injections /
864 witnesses and 96 transaction configurations / 1536 intervals.
39232 strict checks (including rejection controls), 2782 retained
guest outcomes verified, 32 fresh volatile runs / 224 intervals.
2254 natural/runtime/hook forms plus 8 independent index forms;
2 MOVEI forms replace 2 retired forms, 540 exact new timing
samples, repeat identical and 3 negative controls. 544 retained
index samples replayed. 379/379 static witnesses and 86/283
semantic groups current; no additional semantic closure.
197 original groups / 199 paths, 121 dynamic and 104 lowering
roots remain. Live DAS/KCC, broader timing and G6/G7 open.
Two final audits identical. No compiler change, install or commit.
Next: remaining narrow semantic obligations, MOVHI priority and
dynamic loadhi stack/code cost.
Documentation: pdp10-doc/TOOLCHAIN/GCC-PDP6-EVIDENCE-REBIND.MD#narrow-rebind.
Manifest: pdp10-testkit/manifests/PDP6-GCC-REBIND-FINAL-20261207-V261.json.
SHA256: a128524325bcd4b095853590a9c7b711cf634efb98832c52a3d557de60651986.
source_complete=false, deployment_ready=false.

### GCC qualification execution policy (2026-12-07)

- Freeze the compiler identity for each started test run. Complete its
  entire planned matrix despite individual compiler or guest failures;
  collect each failed cell, diagnostic and artifact. Stop only when
  prerequisites or infrastructure make independent cells impossible.
- Investigate and repair the collected compiler defects before starting
  a new qualification pass. Batch independent repairs where possible.
- Resume/repeat through the last affected checkpoint, not a full
  unconditional historical rebind after every individual defect.
  Keep successful earlier evidence whose dependencies are proven
  unchanged. Compare emitted words, source/dependency identities and
  image identities as appropriate; rerun affected cells and negative
  controls. Unknown or changed dependencies remain explicitly pending.
- No provisional evidence is represented as deployment qualification.
  Unchanged historical evidence stays bound to its original compiler
  until the necessary dependency or artifact identity check succeeds.

## 2026-12-07: GCC incremental qualification policy / v262 partial

User-directed execution policy: complete each started test matrix,
collect failures, batch repairs, then repeat through the last affected
checkpoint. Do not restart the entire historical test suite after
each compiler defect. Reuse earlier evidence after checking the relevant
dependencies/artifact identities. Unknown dependencies remain pending.

v261 remains the last qualified checkpoint (379 static witnesses and
86 semantic groups). v262 is an unqualified private experiment.
Unsigned dynamic HI load dispatch and logical S=1 bit-stream loop
optimized in pdp10.c. Three candidate iterations each completed all
48 C configurations (96 model runs each), no failures. Final r3:
16 baseline signed/unsigned pointer test cells compared against
retained images; 236..346 fewer initialized words, unchanged BSS and
whole-program stack high water; AAP model ticks reduced. Native
register path uses no extra stack words; native pointer-slot path
uses one, logical path uses two (source-level sequence accounting).
Strict synthetic MOVHI/MOVQI probe selects general codes 50/41 for
high SUBREGs and emits MOVE; no natural failing C case yet found.
Do not declare those semantic obligations closed. Need strict dynamic
alias/access tests and producer/legality review before acceptance.
No installation, no commit, no full rebind initiated.
Partial private evidence: $HOME/tmp/gcc-narrow-v262.PSYAFv9x/partial-v262.json.
SHA256: 22d42fec36e0d625a3bdf9328f643688c20895ac0843e2e7f522bd5ce7e680bb.
source_complete=false, deployment_ready=false.

## 2026-12-07: PDP-6 GCC bounded loadhi access review v263

Unchanged private v262 r3 compiler; v261 remains last qualified
checkpoint. Freeze and finish every planned independent matrix cell.
176 accepted / 16 rejected strict register/index contexts across
four profiles, 96 valid SP-slot printer cases. 272 valid guest cells,
544 AAP/SIMH runs (136 intentional wrong-result controls),
7144 positive result checks, 3640 marked request intervals; all pass.
All 200 initial guest cells retained and audited without re-execution.
Correct trace parser for fixture marker initialization. 24 invalid
SP+0 synthetic guest cells excluded (PLUS(SP,0) folded to register);
replace only those with SP-1; SP-3 and nonoverlapping synthetic SP+3
retained. 32 out-of-domain printer cases excluded. Three offline trace
negative controls: lost/extra read and malformed marker.
Native SP-slot path peak one temporary word, logical path peak two;
exact target/slot read order, stack write counts, full AC and SP
preservation except defined result, pointer and data/guard preservation
in the tested domain. No compiler change and no full rebind.
Constant logical pointer path and high SUBREG producer/legality
remain open, then dependency-scoped revalidation. No additional
semantic closure (86/283 historically qualified). 197 original groups,
121 dynamic roots and 104 lowering roots still open.
Manifest: pdp10-testkit/manifests/PDP6-GCC-LOADHI-BOUNDED-REVIEW-20261207-V263.json.
SHA256: 8de5314f9be060ad7d1711dd98cc21ae1b040237b897ad15eb313e13df93759a.
source_complete=false, deployment_ready=false.

## 2026-12-07: PDP-6 GCC constant loadhi and SUBREG review v264

Frozen v262 r3 candidate unchanged; v261 remains last qualified
compiler. Constant S=1 logical pointer path: 1728 strict cases in
four profiles, all 36 start positions, 888 model runs including 24
negative controls, 5184 positive checks, 2604 request intervals.
Sentinel arithmetic exhausted for all 65536 sixteen-bit values.
Scoped historical revalidation: inspect 924 anchored annotations,
select 88 loadhi-family cells (80 old bitstream footprints), compile
only those. Eight identical, 80 changed / 160 fresh guest runs pass.
Each changed root saves 57..472 TEXT words, DATA/BSS unchanged.
836 excluded cells retain v261 identity; no unconditional full rebind.
Natural SUBREG field regression 16 cells / 32 model runs pass.
Corrected producer trace observes 472 simplifications and 188 hard
register conversions, all lowpart. Synthetic strict 48 cases accept
all intra-word positions via codes 41/50; simplify_subreg maps them
to same hard AC, final MOVE loses high offset. 40 guest cells / 80
model runs confirm 16 wrong-result RTL cells (32 model outcomes).
No natural failing C case yet established. Keep compiler repair
priority: lower non-lowpart SUBREG before hard-register conversion;
investigate producer reachability and destination semantics, not just
MD reordering. No compiler modification, install or commit this turn.
Constant logical pointer review complete in tested domain; candidate
qualification and dependency-scoped rebind remain pending.
86/283 historically closed semantic groups unchanged. Two audits
byte-identical. Manifest: pdp10-testkit/manifests/PDP6-GCC-LOADHI-SUBREG-REVIEW-20261207-V264.json.
SHA256: 51975eadc95774b120f5b8a8870303f2e272390b330223bdfd4d7168944b08d5.
source_complete=false, deployment_ready=false.

## 2026-12-07: PDP-6 GCC bounded intra-word SUBREG repair v265

Private v265 candidate repairs v264 synthetic SI-to-QI/HI non-lowpart
field loss. Prevent lossy same-AC simplification and generic operand
acceptance; explicit early move lowering via full SI extraction/
insertion; direct late read, zero/sign extension, plain and strict
field writes. Retain neighbor bits, no extra stack for direct forms.
Correct old high-part-of-ZERO_EXTRACT patterns to return zero after
the word read. Scope: SI register fields, QI offsets 0/1/2 and HI
offset 0; lowpart controls unchanged. 464 strict printer cases,
64 guest runs incl 4 intentional negatives, 3248 positive checks.
448 pre-reload injections across 16 cells, 32 guest runs / 6272
positive checks. All 64 natural regression cells / 128 model runs
pass, with identical assembly, objects and linked images to v264.
580 compiled rows, 17 new instructions, 4 changed old instruction
rows and 2 changed move expanders. Old insn codes 0..433 preserved;
old codes 434..562 shift by 17, full mapping recorded. All 64
target profile states identical. Prior 32 synthetic wrong-result
model outcomes repaired in tested domain. No natural failing C case
previously demonstrated. Initial injector blocked in GDB Python
stop callback; abort blocked infrastructure only (zero completed
cells), run corrected command-list injector, keep prior matrices.
Two final audits identical. 8 manifests, 4 manual tools registered.
No full historical rebind, no install or commit. v261 remains last
integrated qualified compiler; v265 is bounded repair candidate.
Next: dependency-scoped revalidation, including pressure/spill
contexts and remaining narrow mode pairs/producer reachability;
rebind changed code identities and timing, retain unaffected proofs
only after dependency checks. No global semantic closure claim.
Manifest: pdp10-testkit/manifests/PDP6-GCC-SUBREG-REPAIR-BOUNDED-20261207-V265.json.
SHA256: f91379c52d65386c3d48b044afdbc7a92f7118e18af70d6fdb7240983c673c15.
source_complete=false, deployment_ready=false.

## 2026-12-07: PDP-6 GCC bounded HI/DI fields and spill repair v266

Extend v265 non-lowpart repair to HI->QI offset 0, DI->QI offsets
0/1/2/4/5/6 and DI->HI offsets 0/4. Old matrix 320 strict cases,
162 guest cells, 90 wrong-result cells on both models; 70 ordinary
passing cells and two intentional negatives. Complete each matrix
before repair. 45 explicit new instructions, old 580 rows mapped
unchanged (codes 0..450 preserved; 451..579 shift by 45), 625 rows
and 64 unchanged profile states. Early lowering selects full SI
word and explicit field position. HI conversion uses value
extension, not paradoxical storage view. First candidate four O0
ICEs, second four O0 wrong results from spill byte offset loss.
Fix actual post-reload SET lowering before cleanup_subreg_operands:
explicit SI ZERO_EXTRACT/SIGN_EXTRACT read or insert, retaining
word and bit offset; no new AC allocation or stack slots.
Final candidate: 1504 strict register cases byte-identical to
v265/v266-r1, 276 retained model runs; 720 new strict memory
cases / 76 model runs / 5040 positive checks. Register HI/DI
matrix 7280 positive checks. 1008 field injections / 14112
positive checks: 8 fresh model runs, 24 reused from identical
images. Pressure: 448 injections / 6272 positive checks plus
20 live-word comparisons per result; all 16 cells byte-identical
to v265 pressure baseline, 32 model runs retained. Each function
contains 20 exact load/store pairs and 8..10 SP/FP-relative
stores. No full historical rebind. 84 fresh and 332 retained
model outcomes in the final bounded repair slice. Diagnostics
retained separately. Two final audits identical. 14 manifests,
8 manual tools registered. No installation or commit.
v261 remains last integrated qualified compiler; v266 r3 bounded
candidate. Physical field tests are not a 71-bit arithmetic
qualification. Further consumer/reload forms, memory SUBREG
simplification and dependency-scoped historical rebind remain
open. No global semantic closure claim. Next: review narrow
MEM simplification/remaining cleanup paths and use dependency
checks to rebind affected evidence, before new optimization work.
Manifest: pdp10-testkit/manifests/PDP6-GCC-SUBREG-SPILL-BOUNDED-20261207-V266.json.
SHA256: ff2b2a39681e1237c492ce3f0fb105ef820895dda6f6feba4d7a5959130fe729.
source_complete=false, deployment_ready=false.

## 2026-12-07: PDP-6 GCC bounded memory SUBREG repair v267

Repair remaining memory field producers and move consumers.
Actual simplify_subreg baseline 352 cases / 144 shape deviations:
wrong highpart wrapper in all 18 narrow SI/DI field positions,
plus out-of-word positions for the six second-word DI fields.
Correct word offset and intra-word position independently, use
canonical lowpart of ZERO_EXTRACT. Actual gen_lowpart baseline
64/64 wrong wrappers, corrected separately after natural C
regressions exposed the additional producer. Respect actual
SUBREG offset in movqi/movhi and restrict pdp10_fixup_subreg to
lowparts. Eight old wrong highpart guest cells on both models.
Remove unjustified MOVEM shortcut for explicit low-half HI
insert: scalar flag is not proof of unused upper bits. All
16 scalar-write diagnostic cells reproduce neighbor corruption
on r2; final r3 correct. No new scratch AC or slot for direct
field operations. All started matrices finished before changes.
Final 416 shape cases, 320 strict cases / 2240 positive checks,
8 intentional negative model runs; 2080 pre-reload injections /
24960 positive checks, 96 natural C cells. First candidate 44
natural wrong-result cells; all corrected. All 48 prior injection
cells reused on exact image identity; 76 of 96 final natural
cells reused, 20 new dual-model runs. Final slice 72 fresh and
320 retained model outcomes. No global historical replay.
625 compiled rows and 64 profiles unchanged; two move expander
definitions changed, no code-number shift. Two final audits
identical. 39 manifests and 12 manual test tools registered.
No install or commit. v261 remains last integrated qualified
compiler, v267-r3 bounded repair candidate. Remaining arbitrary
nested SUBREG/bitfield consumers, memory transformations,
request/timing proof and dependency-scoped historical rebind
are open. Next review those consumer paths (including expmed,
reload address helpers, final cleanup) and affected producer
proofs, not an unconditional restart of earlier test suites.
Manifest: pdp10-testkit/manifests/PDP6-GCC-MEM-SUBREG-BOUNDED-20261207-V267.json.
SHA256: c0ad23e2b9604ddf174f1f2ab6fe7868fa96cb53478ae81bc2ce40e30fb3535b.
source_complete=false, deployment_ready=false.

## 2026-12-07: PDP-6 GCC bounded field address repair v268

Fix offset_address in emit-rtl.c: a canonical memory-field
SUBREG wraps ZERO_EXTRACT, not a memory address. Offset the
underlying SI address, retain field width and bit position.
Use physical word mode for field-address validation and
underlying MEM attribute mode. Update temporary-slot address
using actual MEM address in offset_address and replace_equiv_address.
Four late synthetic offset profiles previously ICE in
change_address_1; 192 other helper shape controls pass.
Early injected offset_address: 16 complete baseline cells fail
at first result on both models; generated LDB of field value
then ADDI/ADD used that value as address. Final correct direct
or indexed word address, no spurious field read. All 240 shape
cases and 768 injections / 9216 positive checks pass.
112 natural C cells pass, including seven fixtures; all 96
previous v267 C images identical and reused, 16 word-stride
cells fresh. Final slice 64 fresh and 192 retained model
outcomes. 625 compiled rows, 64 profiles and generated
instruction files identical. Two final audits identical;
21 manifests, 4 manual tools registered. No full historical
test restart, install or commit. v261 remains last integrated
qualified compiler; v268 bounded candidate. No natural C
reachability proof for the failing injected address shape.
Remaining expmed nested bitfield consumers and reload/final
cleanup review, temporary-slot/attribute semantics outside
tested shape domain, and affected producer/cost rebind open.
Manifest: pdp10-testkit/manifests/PDP6-GCC-FIELD-ADDRESS-BOUNDED-20261207-V268.json.
SHA256: 9d2c46d87b2a295d52f0fd19b9864322699d00a1e91fe95119b0e58c6b26403a.
source_complete=false, deployment_ready=false.

## 2026-12-07: PDP-6 GCC bounded expmed register SUBREG repair v269

Fix physical intra-word position loss in store_bit_field and
extract_bit_field for bounded QI/HI views of SI/DI registers.
Baseline unsigned extraction, signed extraction and insertion
matrices each complete all 16 cells before compiler changes;
all 48 fail on both models. Normalize relative bit number to
absolute position in the containing integer register before
generic SUBREG stripping. No new stack slots or MD patterns.
All 48 repaired main cells and 48 additional distinct-DI-word
cells pass: 2880 injected cases, 40320 positive result checks.
Additional DI tests distinguish both physical words and check
the unaffected word. All 112 natural C cells have exact
v268 image identity and reuse prior model results.
Final slice 192 fresh and 224 retained model outcomes.
625 compiled rows, 64 target profiles and generated instruction
files unchanged. Two final audits identical; 18 manifests,
4 manual tools registered. No full historical restart,
install or commit. v261 remains last integrated qualified
compiler; v269 bounded candidate. No natural C reachability
proof for failing injected RTL. Direct SI/DI integer views
only; HI->QI, nested SUBREG chains, memory-field consumers,
remaining reload/final cleanup and affected producer/cost
rebind remain open. No arithmetic DI qualification claim.
Manifest: pdp10-testkit/manifests/PDP6-GCC-EXPMED-SUBREG-BOUNDED-20261207-V269.json.
SHA256: f83c2b369814e88a72ca5f40170ae7871436b9557c341a69d86e812e112ae206.
source_complete=false, deployment_ready=false.

## 2026-12-07: PDP-6 GCC bounded nested expmed SUBREG repair v270

Extend v269 register-field normalization to HI->QI and bounded
nonparadoxical nested integer SUBREG chains. Replace the two
special blocks with one shared helper summing actual byte offsets
and checking each view's bounds/alignment. Preserve narrow-root
right justification in the existing generic expander. Baseline
96 complete wrong-result cells on both models before any change.
All 96 repaired cells and 24 distinct-DI-word O0/O2 controls pass:
2880 injected cases / 40320 positive checks. Rebind 48 direct
v269 cells / 1728 injections, all identical images; 112 natural
C cells also identical. Final slice 240 fresh and 320 retained
model outcomes. 625 compiled rows unchanged; of 170 compiler
objects only expmed.o changed. Retain 64 v269 target profile
states by dependency identity (not freshly executed).
Two final audits identical; 26 manifests, 5 manual tools.
No full historical restart, installation or commit.
v261 remains last integrated qualified compiler; v270 is a
bounded candidate. Failing inputs synthetic, natural C producer
reachability not established. Next review memory/extraction
SUBREG consumers, remaining reload/final cleanup and affected
producer/cost evidence. No arbitrary paradoxical-chain proof.
Manifest: pdp10-testkit/manifests/PDP6-GCC-EXPMED-NESTED-BOUNDED-20261207-V270.json.
SHA256: 174d86f452edf6c13053aa888fff1e8ee942d54be828621d9cc94209a7e79794.
source_complete=false, deployment_ready=false.

## 2026-12-07: PDP-6 GCC bounded memory extraction SUBREG repair v271

Extend the shared expmed view normalizer to nonparadoxical integer
SUBREG chains rooted at a constant SI ZERO_EXTRACT of an SI MEM.
Map only bounded views wholly within the right-justified extract's
defined value bits to the original word and physical bit position.
Old direct controls 24/24 pass; nested baseline 20 compiler ICE
cells plus four wrong-result cells on both models. All six started
O0/O2 matrices complete before compiler changes. Final 48/48
cells, 576 injections and 6912 positive checks pass. Both input
words and source values checked. All 24 direct control images
identical; their guest executions were repeated in the new
matrix. All 112 natural C cells exact image identity, prior
outcomes reused. Final slice 96 fresh and 224 retained model
outcomes. 625 compiled rows unchanged; only expmed.o changed
among 170 compiler objects. Retain 64 prior target profile states.
Two final audits identical after correcting a stale audit build
path; no simulator replay for audit correction. 20 manifests,
3 manual tools registered. No full historical restart,
installation or commit. v261 remains last integrated qualified
compiler; v271 bounded candidate. No natural C reachability proof
for the injected defects. Direct nonvolatile symbolic word memory
with canonical extraction views tested; arbitrary partial/padded
extractions, paradoxical chains, volatile/indexed access request
semantics, remaining reload/final consumers and historical
dependency-scoped rebind remain open.
Manifest: pdp10-testkit/manifests/PDP6-GCC-EXPMED-MEMORY-BOUNDED-20261207-V271.json.
SHA256: 8fcb8754b31ac121e4c34de2b7837d8f1ef4d1fe1e22c13166d2567bef99fb4a.
source_complete=false, deployment_ready=false.

## 2026-12-07: PDP-6 GCC bounded paradoxical SUBREG repair v272

Extend expmed shared field normalizer through widening integer
SUBREGs only when the entire selected field is in the defined
low bits. Reject padding-overlapping requests from normalization.
Old HI->SI/DI->QI injected read/sign/write cells: 24 ICEs, all
started cells completed as far as compilation allowed. Fix
simplify_subreg's byte-zero round-trip shortcut: a narrowing
highpart followed by widening cannot recover the original value.
Let existing offset arithmetic determine legal composition.
Old 88 shape cases / 24 wrong folds (six highpart forms x four
profiles); final all 88 pass. Separate O2 fold execution check
on frozen old and new builds: four old wrong-result cells on
both models, four new passing. Only original narrow defined
bits compared; when simplifier declines, reference executes
original narrow view, not a substitute compiler implementation.
All 24 repaired expmed cells and four fold-execution cells pass:
216 injections, 2592 positive result checks. All 112 natural C
images identical to v271; reuse exact prior guest outcomes.
Final slice 56 fresh and 224 retained model outcomes.
625 compiled rows unchanged; only expmed.o and simplify-rtx.o
changed among 170 objects. Retain 64 prior target profile states.
Two final audits identical; 18 manifests, 5 manual tools.
No full historical restart, installation or commit.
v261 remains last integrated qualified compiler; v272 bounded
candidate. Natural reachability of failing injected RTL remains
unproven. No proof for accesses to unspecified paradoxical
padding, arbitrary paradoxical memory views, or other targets.
Next: remaining reload/final cleanup and actual volatile/indexed
field access preservation, then dependency-scoped historical
producer/cost rebind. Do not restart completed matrices unless
their dependencies changed.
Manifest: pdp10-testkit/manifests/PDP6-GCC-PARADOXICAL-BOUNDED-20261207-V272.json.
SHA256: ed7cd7493fc85256be84ca4219750da3cc5205b701ff52dd11ff3b5cbc404c3b.
source_complete=false, deployment_ready=false.

## 2026-12-07: PDP-6 GCC bounded reload field address repair v273

Fix find_reloads_subreg_address in reload.c. Physical addresses
count words, SUBREG_BYTE counts C bytes. DI->SI byte offset 4
formerly selected word +4 instead of +1. Narrow QI/HI fields
of SI/DI memory equivalences formerly became plain narrow MEMs
with raw byte offsets as addresses. Preserve the field view
over the original MEM through address reload; the v266
post-reload field lowering handles eligible plain SETs.
Baseline 32 whole-word shapes / 16 deviations, 144 narrow
shapes / 144 deviations from the retained-field representation.
Final all 176 shapes pass. Strict actual helper-to-printer
matrix: 160 accepted cases, 1120 positive checks, four negative
model runs. Separate frozen v272 whole-word execution confirms
four wrong cells on both models (second-word read/write in
both ABIs); first-word controls pass. Final 20 fresh model
outcomes and 96 retained outcomes from 48 selected natural
C cells, all exact v272 image identity. Only reload.o differs
among 170 compiler objects. 625 compiled rows unchanged;
64 earlier target profile states retained. Two audits identical;
10 manifests, 5 manual tools registered.
No full historical restart, installation or commit.
v261 remains last integrated qualified compiler; v273 bounded
candidate. Synthetic active-reload probes, not a proof of
natural reachability or all intermediate reload paths. Narrow
native MEM, indexed address reloads, arbitrary PARALLELs,
paradoxical memory views and other final consumers remain open.
Volatile flag preservation and neighbor values checked; no
ordered memory-request or timing proof in this slice.
Next: review actual remaining reload/final consumers and
volatile/indexed requests, then scoped historical rebind.
Manifest: pdp10-testkit/manifests/PDP6-GCC-RELOAD-ADDRESS-BOUNDED-20261207-V273.json.
SHA256: c4d0536b94875116691e6c3a9a2ad748b8810213faa02cbf8e8a239b0091fc10.
source_complete=false, deployment_ready=false.

## 2026-12-07: PDP-6 GCC original G2 loadhi context review v274

Return to the original G2/G5 work queue; stop standalone exhaustive
SUBREG defect searches. Fix length attributes of *loadhi and
*zloadhi (codes 76/77). Local unsigned halfword load printer emits
18 inline instruction words for a register-held pointer, 20 for
a memory/stack-held pointer, 13 for a constant logical bit pointer,
and 1 for ordinary native constants. Length excludes literal pool
words and dynamic loop iterations. Baseline 576 strict length cases,
336 deviations; repaired 576/576, plus 96 indirect-slot/PRE_INC
length and printer cases. No printer body changes. All 2032
historical strict sequences from v263/v264 byte-identical (including
32 invalid historical zero-displacement stack cases excluded from
execution evidence). Retain 1432 prior model outcomes, including
160 intentional negative outcomes, by exact sequence/tool/image/
request evidence. 48 natural cells exact image identity; retain
96 model outcomes and 16 previous exact-image cost measurements.
1528 retained, zero new simulator executions. All 625 compiled
rows unchanged except anonymous MD source-line names; generated
attribute code changes only for 76/77. Prior 64 target profile
states retained. Final audit passed; 8 manifests, 5 tools.
No full historical restart, installation or commit.
Original v230 dynamic context queue: two bounded reviews recorded,
119 not yet reviewed (from 121). This is not a full closure count:
native I=1/fast-memory alias, ordered PRE_INC/indirect-slot access
requests, per-context timing and full producer rebind remain
explicitly open. Original semantic groups 197 unreviewed and
104 lowering roots pending. The 2 bounded reviews do not close
all their residual obligations. v261 remains last integrated
qualified compiler; v274 is a bounded candidate. Next continue
the signed HI load and store dynamic family, then remaining
original groups. No standalone SUBREG search; fix concrete
failures discovered in the original plan.
Manifest: pdp10-testkit/manifests/PDP6-GCC-LOADHI-LENGTH-BOUNDED-20261207-V274.json.
SHA256: 74538496f940aced7267cbc3343bcebe8d5f6f093fe651d6fb0599054bd6631b.
source_complete=false, deployment_ready=false.

## 2026-12-07: PDP-6 GCC original G2 signed/store HI review v275

Continue original G2 queue: *sloadhi_1, *sloadhi_2, storehi
(original and current codes 78,79,80). Correct length attributes
without altering printer bodies. Local signed aligned dynamic
register/slot path 80 words, constant logical path 71 words;
low-alignment signed register path 19 words, slot path 21,
constant logical path 14. Dynamic store 75 words, constant
logical store 67. Native constant cases retain exact short
lengths. Length counts inline instructions including alternatives,
not literal pool words or execution time. All 720 strict length
cases pass; 456 original deviations. All emitted sequences
byte-identical. Baseline harness initially used a nonexistent
GDB alignment symbol and then expected the wrong root for
24 stack cells; corrected harness on frozen v274 before any
compiler change. No compiler error inferred from those runs.
28 new guest cells on both models: 608 positive checks,
12 intentional negative model runs, 56 total model outcomes.
Native signed 18-bit reads and native/logical stores, register
alias/disjoint and selected core pointer slots; compare all
ACs, SP and surrounding words. No ordered memory request
proof or per-path timing claim. All 48 natural C cells exact
v274 image identity, 96 retained model outcomes. 625 compiled
rows unchanged except anonymous MD source line names; previous
64 target profile states retained. Final audit passed;
7 manifests, 4 tools registered.
Original dynamic context queue: five bounded reviews total,
116 not yet reviewed (from 119 at v274). Other original queues:
197 semantic groups unreviewed, 104 lowering roots pending.
Residual signed logical/exact-width cases beyond natural
fixtures, additional address classes, request/timing evidence
and full producer rebind remain open. No full qualification
or deployment claim. No installation or commit.
v261 remains last integrated qualified compiler; v275 bounded
candidate. Continue original context queue, grouping related
roots; no standalone SUBREG search or formal verification.
Manifest: pdp10-testkit/manifests/PDP6-GCC-SIGNED-STOREHI-BOUNDED-20261207-V275.json.
SHA256: 53253527789d5a324fb751fcfc6a9c26db0b04afd804591f437507246bae1c8d.
source_complete=false, deployment_ready=false.

## 2026-12-07: PDP-6 GCC original G2 native register masks v276

Review four original dynamic roots 72--75 (*native_qi_reg_load,
*native_qi_reg_store, *native_hi_reg_load, *native_hi_reg_store).
Correct their length attributes to one inline word for identical
hard registers and two otherwise. No emitted sequence change.
Frozen baseline 168 strict cases, 72 excessive lengths; repaired
168/168, all byte-identical printer sequences. 14 grouped guest
cells on both PDP-6 models, 1176 positive checks, four intentional
negative model outcomes, 28 total fresh outcomes. Native QI9
and HI16/18 masks, tied/disjoint AC0/1/14, seven input patterns.
All ACs, SP and neighboring memory checked. Audit reconstructs
images and verifies model logs. Exact attribute table delta,
625 compiled rows unchanged modulo MD line names; previous
64 target profile states retained. Scanned 924 hash-verified
historical annotated outputs: none selects these four roots.
This is not a natural producer or full allocation proof.
Existing conservative RTL timing cost counts a possible copy;
per-context timing and full producer rebind remain open.
Final audit passed; 4 manifests, 3 tools.
Nine original dynamic roots reviewed in bounded domains;
112 not yet reviewed (from 116); 197 original semantic groups
and 104 lowering roots still unreviewed. Continue original G2
queue with byte-memory or related movement roots. No full
historical restart, installation or commit; no new standalone
SUBREG or formal verification project. v261 remains last
integrated qualified compiler; v276 bounded candidate.
Manifest: pdp10-testkit/manifests/PDP6-GCC-NATIVE-REG-BOUNDED-20261207-V276.json.
SHA256: 3e398592e725dbcbfed3174465d277fc1b57545cbb1158afc98de7728fa0340f.
source_complete=false, deployment_ready=false.

## 2026-12-07: PDP-6 GCC original G2 byte memory review v277

Review original dynamic roots 42,45,46,48 (*LDBzqi,
*LDBEqi_sequence, *LDBqi, *DPBqi). For signed QI word-aligned
loads share the existing MOVE/ASH selection predicate between
printer and length; report 2 instead of 3 words on that path.
No emitted instruction changes. Frozen v276 baseline 696
accepted strict cases, 24 excessive lengths, 64 rejected
address shapes. Final all accepted lengths exact; all printer
sequences and rejections identical. Ten grouped guest cells,
1792 positive checks, four intentional negative model outcomes,
20 fresh model outcomes. Native QI9 register/core pointer,
PRE_INC and four constant byte positions; preserve unrelated
ACs, SP and neighboring memory. Six natural C fixtures, two
ABIs, O0/O2: 24 annotated outputs identical to v276. Actual
baseline final printer boundaries measured by GDB file offsets:
272 root invocations, all exact lengths. A textual annotation
heuristic falsely attributed a separate unannotated LDB to
the preceding DPB in two cells; actual boundaries disprove
those apparent deviations. Four baseline fixture cells lacked
include options; reused successful cells and recovered the
historical command before the compiler change. No new natural
guest replay or global rebind claimed. Compiled 625 rows
unchanged modulo anonymous MD line names, previous 64 target
profile states retained. Final audit passed; 7
manifests, 5 tools registered.
Thirteen original dynamic roots reviewed in bounded domains;
108 not yet reviewed (from 112). 197 original semantic groups
and 104 lowering roots unreviewed. Residual metadata/history-
dependent reconstruction, ordered access requests, timing and
full producer rebind remain open. No full historical restart,
installation or commit. v261 remains last integrated qualified
compiler; v277 bounded candidate.
Manifest: pdp10-testkit/manifests/PDP6-GCC-BYTE-MEMORY-BOUNDED-20261207-V277.json.
SHA256: 58bbaf9d6f84129c8e7b9ce0414471fcd946331973f5c2528f6e043d9513cb28.
source_complete=false, deployment_ready=false.


## 2026-12-07: Task G2/G5 v280-v282 coverage findings

The v279 small anomalies are reconciled on frozen v277: stale generated
peephole IDs corrected (488 exact current control cases), four count
objects identical, known v265 high-part-zero correction retained in all
four logic profiles, three anonymous successors mapped. New v280 audit
and fresh bounded SUBREG replay pass. No additional semantic closure.

The v281 trace compares default and finalized lengths on all 12576
original natural printer calls. 707 of 1078 default differences are
correct branch shortening, leaving 371 final observations. v282 fixes
pdp10_blt_setup length 1 -> 2, all four alternatives; 108 strict cases
per compiler, 97 natural calls corrected, 24 exact DOBJ comparisons,
384 BLT selection checks and eight exact controls. Remaining original
observations (not a fresh global v282 measurement):

- [ ] sign_extendsi: 73 two-word underestimates, 20 elisions. Review
  earlier-history stability; do not make an unsafe exact-length claim.
- [ ] *cbranchltu: 88 excessive lengths; review all helper alternatives.
- [ ] Extension elisions: zero_extendqisi2 (18), zero_extendsi (18),
  *extendqisi2 (19), extendhisi2 (9). Retain safe upper bounds where
  earlier phases cannot know a final elision.
- [ ] Code 30 (14), *extv_reg (4), *extv_memsi (5), *movdi (6).
- [ ] Reconcile affected v282 producer/context/cost evidence and
  continue original G2/G5 finite coverage; G6/G7 remain open.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-COVERAGE-SMALL-20261207-V280.MD and
GCC-PDP6-FINAL-LENGTH-20261207-V281-V282.MD. v282 is private bounded
candidate; no production installation or commit; v261 last integrated.



## 2026-12-07: Task G2/G5 v283 finalized length rebind

The v281 parser omitted operandless TRNA; 88 *cbranchltu discrepancies
are false positives. Corrected v277 baseline: 283 final discrepancies,
170 underestimates. v282 fixed 97 BLT calls; v283 corrects sign_extendsi
maximum length 1 -> 2 (73 calls). All 24 original trace cells repeated,
12576 calls, identical per-call instructions and alternatives, 24 exact
DOBJ outputs. No underestimates in this measured domain. Remaining:

- [ ] 84 late elisions: codes 205 (18), 207 (18), 209 (19), 211 (9),
  212 (20). Review interaction with skip-target length and final
  peephole transformations; do not assume conservative counts are safe
  for a single-word skip. Prove stability before exact early elision.
- [ ] Code 30 (14), metadata-dependent memory extraction.
- [ ] *movdi (6), partial-pair moves.
- [ ] *extv_reg (4), *extv_memsi (5), shared length selection.
- [ ] Complete dependency-scoped producer/cost rebind and original
  finite G2/G5 coverage; G6/G7 remain open.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-SIGN-EXTENSION-LENGTH-20261207-V283.MD.
v283 private bounded candidate; no fresh guest runs, install or commit.
v261 last integrated. Supersedes the v282 length-count totals above.



## 2026-12-07: Task G2/G5 v284 early extension elision

Move seven history-dependent extension/mask elisions before branch
shortening using MACHINE_DEPENDENT_PRE_SHORTEN_BRANCHES. The pass runs
once after final no-flow splitting and removes only proved same-AC
physical no-ops. No more zero-word printer outputs in those seven paths.
All 68 original natural configurations and 136 fresh AAP/SIMH runs pass;
68 exact object files, aggregate text 53505 words unchanged. 24 trace
cells: 12492 calls, 84 late elisions removed, 29 length differences,
zero underestimates in the measured domain. 672 detached RTL checks
pass (seven patterns, twelve contexts, eight profiles).

Remaining length observations:

- [ ] Code 30 (14), metadata-dependent memory extraction.
- [ ] *movdi (6), partial-pair moves.
- [ ] *extv_memsi (5), *extv_reg (4), shared length selection.
- [ ] Remaining original finite G2/G5 context and lowering coverage;
  dependency-scoped producer/cost rebind; G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-EARLY-EXTENSION-20261207-V284.MD.
v284 private bounded candidate; no install or commit. v261 last
integrated. The v284 measured counts supersede v283 above. Full skip
producer qualification and other CPU profiles remain outside this
bounded result.



## 2026-12-07: Task G2/G5 v285 signed extraction length

Shared extv selection and length descriptor, preserving memory scalar
precision and exact output. 600 strict cases per compiler and 136
fresh guest outcomes in 68 natural cells pass. All objects exact.
24 trace cells: 12492 calls, 20 remaining overestimates, no underestimates,
no late extension elisions. Supersedes the v284 counts.

- [ ] *movdi (6): exact length of partial-pair and other alternatives.
- [ ] Code 30 (14): share memory extraction selection with its length;
  distinguish packed fragments crossing a word boundary.
- [ ] Complete dependency-scoped producer/cost rebind and original
  finite G2/G5 coverage; G6/G7 remain open.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-EXTV-LENGTH-20261207-V285.MD.
v285 private bounded candidate; v261 last integrated; no install or commit.



## 2026-12-07: Task G2/G5 v286 doubleword move length

Shared movdi template selection for printer and pre-KI length;
816 strict cases per compiler, all seven alternatives; 68 natural
cells, 136 fresh guest outcomes, all objects exact. 12492 trace calls,
14 residual overestimates, no underestimates or late extension
elisions in the observed domain. Supersedes v285 counts.

- [ ] Code 30 (14): share memory extraction selection with its length;
  handle static packed fragments crossing a word boundary (four words).
  Decouple the fallback printer selection from the length attribute.
- [ ] Complete dependency-scoped producer/cost rebind and original
  finite G2/G5 coverage; G6/G7 remain open.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-MOVDI-LENGTH-20261207-V286.MD.
v286 private bounded candidate; v261 last integrated; no install or commit.



## 2026-12-07: Task G2/G5 v287 memory extraction length

Shared memory extraction selection, exact length for one to four words.
568 recognized strict cases per compiler, 16 unchanged rejections,
all 68 natural cells and 136 fresh guest outcomes pass; objects exact.
24 trace cells: 12492 calls, zero final length discrepancies, zero
late extension elisions. All 1078 original v279 length observations
resolved in this measured domain. Supersedes v286 counts.

- [ ] Dependency-scoped producer/cost/semantic rebind from v261 to v287.
- [ ] Continue original finite G2/G5 coverage, then G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-MEMORY-EXTRACT-LENGTH-20261207-V287.MD.
v287 private bounded candidate; v261 last integrated; no install or commit.



## 2026-12-07: Task G2/G5 v288 natural execution rebind

Unchanged v287 candidate: 924 natural C cells, 844 exact assemblies
with retained object/image/map/log identity, 80 changed objects
independently linked and 160 fresh guest outcomes pass. 1688 retained
outcomes verified. Text aggregate -12640 words, data/BSS unchanged;
AAP stop-step aggregate -425636. No changed cell larger or more steps.
All 20 archive hashes and used tool hashes exact; KCC not requalified.
Current 723985 length annotations, 98 exact, 826 changed.

- [ ] Reconcile 826 changed annotations, producer/observer provenance,
  source definition identities and dependent static/dynamic witnesses.
- [ ] Rebind normalized emitted forms, ordered access and cost/timing
  evidence for affected cases; remaining runtime/FP dependencies.
- [ ] Continue original finite G2/G5 coverage, then G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-EVIDENCE-REBIND.MD#natural-guest-rebind.
No source change, production install or commit. v261 last integrated.



## 2026-12-07: Task G2/G5 v289 annotation and producer delta

All 924 annotated pairs classified; 844 identical payload cells,
zero unresolved changed-record MD names; 80 changed-object cells
retain form/alternative/length populations. 80 fresh producer traces,
56 scalar observers; nine exact call-site mappings. 88 additional
halfword inserts correlate with 88 retired gen_movhi predicate calls
per cell. Early split counts exact. No semantic-group closure.

- [ ] Reconcile 36 late-alternative delta cells (80 removed, 56 added).
- [ ] Rebind remaining 844 producer cells / 320 scalar observers.
- [ ] Reconcile affected witnesses, normalized forms, ordered access,
  and cost/timing/runtime/FP dependencies.
- [ ] Continue original finite G2/G5 coverage, then G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-ANNOTATION-PRODUCER-20261207-V289.MD.
No compiler source change, installation or commit; v287 private
candidate, v261 last integrated.



## 2026-12-07: Task G2/G5 v290 historical producer rebind

924/924 producer translations and 376/376 scalar observers pass.
The remaining 844 unchanged objects reconcile every per-cell
counter after eight source-bound derived site mappings; scalar,
split and late counters exact. All 36 changed late-alternative
cells reconcile against the annotated 80 same-address HRRM
replacements and 56 MOVEI zero instructions. v288 execution
evidence retained. Historical observer rebind complete.

- [ ] Reconcile affected static/dynamic witnesses and normalized forms.
- [ ] Rebind ordered memory requests, price/timing and runtime/FP dependencies.
- [ ] Continue original finite G2/G5 coverage, then G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-EVIDENCE-REBIND.MD#producer-rebind.
No compiler source change, install or commit. v287 private
candidate; v261 last integrated.



## 2026-12-07: Task G2/G5 v291-v292 natural form and price rebind

924 natural linked-image form identities reconciled (844 retained,
80 reconstructed old/new), 263 archive members bound. Six new
forms among 62 population changes, 284 actual occurrences, seven
exact words. Projected aggregate 2254 -> 2260; current FP/hook
population rebind still pending. Five new forms pass 658 exact
AAP/model intervals, repeated samples and six negative controls.

- [ ] New ILDB AC0,index17 (octal): 216 occurrences; increment,
  rollover, ordered pointer/data requests and alias timing proof.
- [ ] Reconcile affected static/dynamic witnesses and remaining
  ordered access, price/timing, current runtime/FP/hook dependencies.
- [ ] Continue original finite G2/G5 coverage, then G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-EVIDENCE-REBIND.MD#natural-form-rebind.
Compiler unchanged v287, no install or commit, v261 last integrated.



## 2026-12-07: Task G2/G5 v293-v294 ILDB price and requests

Exact ILDB AC0,Y0,index17: 216 linked occurrences. v293 3441
result/pointer/PC and AAP timing samples, 17205 ordered requests,
all widths/P, selected aliases and no-carry rollover. v294 3976
additional rollover samples, 19880 requests; nonwrapping carry
lengths 0..13, independent increment delay, identical repeats.
Combined 7417 intervals, 37085 requests, ten negative controls.
All six new normalized forms have bounded price joins. Direct
inner local pointer only; no arbitrary inner indexing, indirection,
wrap or complete bitstream-sequence timing qualification.

- [ ] Reconcile historical static/dynamic witnesses and remaining
  ordered access and cost contexts, current runtime/FP/hook evidence.
- [ ] Continue original finite G2/G5 coverage, then G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-ILDB-DIRECT-20261207-V293-V294.MD.
Compiler unchanged v287, no install or commit, v261 last integrated.



## 2026-12-07: Task G2/G5 v295 static/source rebind

64 historical strict profiles exact (37952 cases, 58 objects),
1504 fresh SUBREG cases, 276 AAP/SIMH runs, 10528 positive checks.
All 508 original source obligations mapped; no semantic closure.
450 static paths: 433 observed, 5 zero-output/split-only,
12 nonempty paths need targeted historical witness rebind.

- [ ] ADJBP four paths (362/0,362/1,364/0,364/1).
- [ ] DIV literal (184/2).
- [ ] Carry five paths (134/0,135/0,135/1,136/0,136/1).
- [ ] Scalar width guards (7/0,9/0).
- [ ] Continue dynamic/lowering/semantic contexts, ordered requests,
  runtime/FP/hook and timing dependencies; then G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-EVIDENCE-REBIND.MD#static-source-rebind.
Compiler unchanged v287; v261 last integrated. No install or commit.



## 2026-12-07: Task G2/G5 v296 static tail observation rebind

Twelve remaining nonempty paths observed, 14 identical objects,
976 accepted and 104 rejected controls. Static observation ledger
445/445 nonempty paths plus five source dispositions. Verify
448 historical guest groups, 896 retained model outcomes.
No fresh guest runs or compiler source change.

- [ ] Reconcile dynamic/lowering/semantic context obligations.
- [ ] Rebind remaining ordered requests, price/timing and current
  runtime/FP/hook dependencies.
- [ ] Continue original finite G2/G5 coverage, then G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-EVIDENCE-REBIND.MD#static-tail-rebind.
No install or commit; v287 private candidate, v261 last integrated.



## 2026-12-07: Task G2/G5 v297 dynamic narrow-memory rebind

13 original dynamic roots rebound in bounded printer contexts,
2256 exact sequences, zero length discrepancies, 64 rejects.
52 fresh guest groups, 104 model outcomes, 3576 positive checks,
20 intentional negatives. 108 original roots remain unreviewed.
All residual request, timing and producer-context obligations open.

- [ ] Join v282-v287 length-repair evidence to the original dynamic
  ledger, then continue genuinely unreviewed roots.
- [ ] Reconcile lowering/semantic groups and remaining ordered
  requests, price/timing and runtime/FP/hook dependencies.
- [ ] Finish G2/G5, then G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-EVIDENCE-REBIND.MD#dynamic-rebind.
No compiler change, install or commit; v287 private, v261 integrated.



## 2026-12-07: Task G2/G5 v298 dynamic length and stack-address

24 repair profiles replayed: 2764 exact observations, 16 rejects,
13 additional dynamic roots joined. MOVEI_sp and move_from_sp:
84 printer cases, 32 fresh model outcomes, 588 positive vector
checks, eight intentional negatives. 28/121 bounded evidence
joins, 93 without a current review join. No global root closure.

- [ ] Continue original dynamic review, including ordered requests,
  producer reachability, allocation and timing contexts.
- [ ] Reconcile lowering/semantic groups and remaining dependencies.
- [ ] Complete G2/G5, then G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-DYNAMIC-LENGTH-STACK-20261207-V298.MD.
No compiler source change, install or commit; v287 private, v261 integrated.



## 2026-12-07: Task G2/G5 v301-v303 repair of v300 failures

Three repaired causes: unsigned circular range (ten forms);
four invalid modular IMUL folds disabled in favor of exact MUL;
native71 unsigned division/remainder public canonical sign copy.
406 guest groups, 812 model outcomes pass. All 132 FAIL records
classified; 94 BLOCKED attempts and original incomplete coverage
remain. Native archives each one changed member, +4 words; raw72
unchanged. v301 private candidate, v261 last integrated.

- [x] Migrate active legacy v59m direct divider oracle to canonical
  public return contract (v304: 1200 calls, four model runs PASS).
- [ ] Rebind affected v287 source, producer, runtime, static/dynamic,
  normalized form, ordered access and timing evidence.
- [ ] Resume original finite G2/G5 test-only coverage, then G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-V300-FAILURE-REPAIR-20261207-V301-V303.MD.
No install, commit or KA10 integration.



## 2026-12-07: Task G2/G5 v305 natural/annotation rebind

All 924 historical C roots, selected archive bodies and linked
images/maps remain exact on v301. Retain 1848 model outcomes;
no fresh guest runs. 676 name-only annotation changes in 202
cells, two unchanged MD definitions; remaining 722 cells exact.

- [x] Natural object/execution and annotation rebind.
- [ ] Current producer/source, strict, runtime/FP and form/cost
  evidence reconciliation; continue incomplete v300 queue.
- [ ] Finish G2/G5, then G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-EVIDENCE-REBIND.MD#natural-annotation-rebind.
No compiler source change, installation or commit.



## 2026-12-07: Task G2/G5 v306-v307 producer/FP/runtime word rebind

All 924 producer/376 scalar observer cells re-observed, exact
counters after 23 source-site mappings. 300 identical FP TUs,
426 root objects, 126 exact FP images/maps/forms; retain 252
model outcomes. 263 runtime member word/trace bindings, 261
exact bodies, two newly traced divider bodies, 108 moved offsets.
Eight added runtime instruction instances in existing normalized
forms; exact contextual/sequence price rebind remains open.

- [x] Historical natural producer and scalar observer rebind.
- [x] Historical FP translation, image and runtime word rebind.
- [ ] FP hook, runtime execution, strict source contexts and
  affected normalized-form/cost/ordered request reconciliation.
- [ ] Resume incomplete v300 queue, finish G2/G5, then G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-AND-OBSERVER-QUALIFICATION.MD#producer-floating-runtime-rebind.
No compiler source change, installation or commit.



## 2026-12-07: Task G2/G5 v308 FP hooks and divider word prices

14 hook profiles, 624 natural observations, 336 synthetic checks
PASS. Two historical O0 hook object deltas confirmed exact v287.
154 exact divider instruction intervals, three negative controls
PASS. Isolated TLNE 4630 and TLO 5150 model ticks; whole sequence
and ordered requests not yet qualified.

- [x] FP hook rebind and isolated new divider word prices.
- [ ] Strict source/context, runtime execution and affected form/
  ordered request and cost joins.
- [ ] Resume incomplete v300 queue; finish G2/G5, then G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-HOOK-DIVIDER-PRICE-20261207-V308.MD.
No compiler change, installation or commit.



## 2026-12-08: Task G2/G5 v309 static/dynamic observation rebind

134 replay profiles, 45536 records including 556 forced retired
IMUL templates; 654 historical guest images and 1308 retained
model outcomes. All 508 original obligations mapped. 441/441
reachable nonempty static paths have bounded current evidence;
four retired, five zero-output/split. 38/121 dynamic roots with
bounded evidence, 83 without. Context/cost qualification open.

- [x] Static/dynamic bounded observation and source rebind.
- [ ] Runtime execution and ordered request/form/timing joins.
- [ ] Continue incomplete v300 original coverage; G2/G5 then G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-EVIDENCE-REBIND.MD#context-rebind.
No compiler source change, installation or commit.



## 2026-12-08: Task G2/G5 v310 direct runtime/return sequence rebind

302 historical direct integer/FP groups: 284 exact images,
18 fresh images, 36 fresh model runs and 3616 calls PASS.
750 exact divider return sequence cases, 2613 ordered requests,
1121 intervals, four negative controls PASS. 70 model ticks
core occupancy carry-over: 4630 skip or 9850 executed pair.
Whole-helper and global runtime context closure open.

- [x] Historical direct integer/FP runtime rebind.
- [x] Exact divider return sequence and ordered requests.
- [ ] Remaining affected G3/optional runtime and range cost/request
  joins, then resume incomplete original v300 coverage queue.
- [ ] Finish G2/G5, then G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-EXECUTION-RETURN-20261208-V310.MD.
No compiler source change, installation or commit.



## 2026-12-08: Task G2/G5 v311 remaining runtime/G3 contexts

346 historical runtime/console contexts, 334 identical guest
images, ten changed terminal images, two exact link-only cases.
72 G3 objects recompiled, 48 exact v261, 24 exact v287 pointer
deltas independently linked and executed. 68 new model runs PASS.

- [x] Historical remaining runtime image and G3 context rebind.
- [ ] Full G4 caller rebuild with historical header dependencies
  (not implied by retained image identity).
- [ ] Unsigned range ordered request/sequence cost joins.
- [ ] Continue incomplete v300 coverage, then G2/G5 and G6/G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-CONTEXT-20261208-V311.MD.
No compiler source change, installation or commit.



## 2026-12-08: Task G2/G5 v312 range sequence prices

196 direct sequence groups, 2180 vectors, 15454 ordered requests,
6160 IT0 intervals PASS; five negative controls reject.
- [x] Bounded direct range sequence/request/price join.
- [ ] Continue original incomplete v300 coverage on v301.
- [ ] Full G4 caller rebuild, remaining contexts, G2/G5-G7.

See pdp10-doc/TOOLCHAIN/GCC-PDP6-RANGE-SEQUENCE-20261208-V312.MD.
No compiler change, installation or commit.



## Historical PDP-6 integration state: v325 qualification, v322 compiler

The bounded dynamic test-first milestone is complete: every one of the
121 original roots has been examined. The combined v322 repair corrects
codes 56/57, 100, 101, 147 and 390 and the 302 measured conservative
length discrepancies. All six affected matrices (2914 printer rows,
2788 model runs), 24 TLZN layouts (48 model runs), 406 earlier repair
groups and six natural eight-bit field copies pass. Script ownership is
complete (zero issues). The current installed-versus-staged comparison
has 924/924 passing candidate cells versus 308/924 on the old compiler
(612 wrong results, four ICEs). No previously passing cell is lost.
For the 308 common passing cells, linked guest words increase by 5913
(0.24 percent), while modeled steps decrease by 50138 (1.47 percent).
Correctness takes priority over the measured code growth.

Qualification evidence:
pdp10-testkit/manifests/PDP6-GCC-COMBINED-REPAIR-20261208-V322.json
and PDP6-GCC-INSTALL-CANDIDATE-20261208-V325.json.
Detailed completed reports remain in pdp10-doc/TOOLCHAIN.

Remaining Phase G work (do not confuse bounded root coverage with
global source or context closure):

- [ ] Rebind complete source/operand/context, producer and form ledgers
  to the repaired compiler, including the 387 original semantic and
  lowering obligations and unresolved ordered access/timing contexts.
- [ ] Resolve natural producer reachability and precise metadata domains
  where direct RTL tests alone supplied the repair evidence.
- [ ] Complete G4 caller rebuild with historical header dependencies;
  retain independently verified archive/image evidence.
- [ ] Finish G2/G5 cost joins, G6 acceptance ledger and G7 release
  reconciliation. No KA10 work before Phase G closure.
- [ ] Optimize the remaining correct code-size/speed regressions without
  sacrificing correctness. RAM consumption remains the first size goal.
- [ ] Defer the full cross-CPU GCC/KCC regression until CPU integration
  is complete; physical hardware calibration remains out of scope.

## Optimizer and code-size work

- [ ] Audit other literal-pool control-flow constructs in PDP-10
  arithmetic patterns, particularly `JCRY0 [AOJA ...]`, with focused
  zero/carry branch oracles before modifying them.

- [ ] Run a fresh full GCC matrix sweep after all processor integration
  stages are complete; select and freeze the then-current matrix. The
  historical 92,611-cell, 44-profile selection is not a new stage gate.
  Full-matrix admission and inventory/ownership audits already pass.
  General raw Unicode input, huge model, broader extended runtime,
  hosted-library expansion and optimization remain deferred.

- [ ] Extend the verified 71-bit conversion ABI to later PDP-10 CPU
  profiles only after their actual floating-point representations
  and instruction behavior have been independently validated. Native
  PDP-6 success must not be treated as a full CPU-matrix PASS.

- [ ] Benchmark the shared PDP-6 `libp10c-v2.a` assembly routines against
  byte-by-byte implementations across CPU and optimization profiles.
  Verify archive extraction with production link scripts and expand
  width/alignment cases. The staged archive and PDP-6 compiler tests pass.

- [ ] Investigate optimizer regressions where `-Os` produces larger code than
  `-O2` or even `-O1`.
  - Build focused regression cases for every confirmed inversion.
  - Identify which GCC passes or PDP-10 cost decisions cause the growth.
  - Fix the underlying target or optimizer issue rather than papering over it
    with per-test exceptions.
  - Keep `-Os` conservative about transformations already known to increase
    PDP-10 code size, including unnecessary save/restore traffic, forced
    memory operands, block reordering, and loop branch-count conversion.
- [ ] Build a benchmark corpus that can be compiled by both GCC for PDP-10 and
  KCC.
- [ ] Compare GCC `-Os` output against KCC output.
  - Acceptance: GCC `-Os` output is smaller than KCC output for each
    benchmark, or each exception is understood and documented.
- [ ] Compare GCC `-O2` output against KCC output.
  - Acceptance: GCC `-O2` output runs faster than KCC output for each
    benchmark, or each exception is understood and documented.
- [ ] Record the exact compiler revisions, flags, assembler, emulated target, model and measurement method used
  for each comparison.

## Cost model

- [ ] Define the instruction-size and runtime-cost metrics used by the PDP-10
  backend.
- [ ] Compare costs reported or implied by KCC, GCC, PDP-10 documentation,
  SIMH, and other PDP-10 emulators.
- [ ] Document disagreements between sources and choose the cost model GCC
  should optimize for.
- [ ] Add or update tests that catch regressions in the chosen cost model.

## PDP-10 backend

- [ ] Post-1.0: implement the full PDP-10 character-classification
  library (<ctype.h>, including isprint and case conversions) with a
  deliberate UTF-9 strategy. Do not publish a 7-bit ASCII-only
  classifier as UTF-9-aware. Define C-locale behavior separately
  from Unicode classification, handle 9-bit code units and EOF
  correctly, and specify decoding of multicode-unit UTF-9 characters
  before adding Unicode character properties. Keep this work out of
  the 1.0 scope; no test-only isprint substitute.
  The separately installed, genuine compiler-owned C-locale `isprint`
  and `isspace` functions now cover the complete nine-bit argument
  domain and EOF; they are not a substitute for the deferred UTF-9
  classification and remaining `<ctype.h>` functions. See
  `docs/P10-C-LOCALE-CTYPE-20261120-v1.md`.
- [ ] Extend GCC stdio to real FILE streams, fprintf, fopen,
  input scanning and remaining hosted interfaces only with an
  actual OS/device backend, never declarations or dummy stubs.
- [ ] Accept the real DAIMOS monitor WRITECHAR console test after a
  successful OS boot and guest transcript; ABI recording alone is
  insufficient. FILE streams, fprintf and fopen remain pending.
- [ ] Add correctly rounded floating-point printf conversions to the
  GCC freestanding formatter when required target arithmetic and
  test oracles become available.

- [ ] Install the verified staged GCC backend and check additional CPUs
  and wider regressions before closing the overall packed-field work.
  KCC's separate packed-aggregate failure is not resolved by this fix.

- [x] Architecture-selected native Type 166 floating point (Task F).
  Preserve the portable D-format default/base profile and the shared
  canonical stored double representation. No separate `-mpdp6-float`
  switch. Current source and execution rebind is tracked in Phase G.
- [ ] Implement working KA10/PDP-10 floating-point code generation for
  `-mka10-float`.
- [ ] Add enough floating-point runtime coverage to implement correct
  double-to-single rounding for positive and negative fraction edge cases.
- [ ] Revisit the generic libgcc floating conversions currently excluded from
  the freestanding PDP-10 runtime and provide target implementations where
  they are still required.
- [ ] Implement or deliberately retire PDP-10 string-instruction support.
- [ ] Implement multi-section function support for the huge code model.
- [ ] Review the disabled label-value call peephole. Enable folding to `PUSHJ`
  only with explicit applicability guards and targeted equivalence tests.
- [ ] Add an extended-addressing implementation for switch table labels and
  entries instead of relying on the current unextended-addressing form.
- [ ] Decide whether the freestanding target needs exception-unwind support
  and, if so, add the required libgcc unwinder objects.

## Wide integer modes and ABI

- [ ] Keep explicit regression coverage for the 71-bit and raw 72-bit
  `long long` modes, especially at ABI boundaries.
- [ ] Verify that DAIMOS and libgcc continue to use the normalized 71-bit ABI
  and that mixed 71-bit/72-bit calls require explicit adapters.
- [ ] Keep public headers using `int71_t`/`uint71_t` and
  `raw72_t`/`uraw72_t` where the representation matters.

## Target variants
