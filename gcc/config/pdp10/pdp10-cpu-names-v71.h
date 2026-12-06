/* Shared host-side CPU names for the PDP-10 driver and cc1.
   Keep the architecture and tuning names in one table.  No target
   code or new command-line option is introduced here.  */
#ifndef GCC_PDP10_CPU_NAMES_V71_H
#define GCC_PDP10_CPU_NAMES_V71_H

#define PDP10_CPU_NAMES(M) \
  M ("base", CPU_166, OPT_UNEXTENDED, CPU_EXTENDED) \
  M ("pdp10", CPU_KA10, OPT_UNEXTENDED, CPU_EXTENDED) \
  M ("166", CPU_166, OPT_UNEXTENDED, CPU_EXTENDED) \
  M ("ka10", CPU_KA10, OPT_UNEXTENDED, CPU_EXTENDED) \
  M ("ki10", CPU_KI10, OPT_UNEXTENDED, CPU_EXTENDED) \
  M ("ks10", CPU_KS10, 0, CPU_EXTENDED) \
  M ("kl10", CPU_KL10, CPU_EXTENDED, 0) \
  M ("sc20", CPU_KL10, CPU_EXTENDED, 0) \
  M ("sc25", CPU_KL10, CPU_EXTENDED, 0) \
  M ("sc30m", CPU_KL10, CPU_EXTENDED, 0) \
  M ("sc40", CPU_KL10, CPU_EXTENDED, 0) \
  M ("xkl1", CPU_XKL1, CPU_EXTENDED, 0) \
  M ("xkl2", CPU_XKL2, CPU_EXTENDED, 0)

/* The caller owns a writable copy of NAME.  Return a canonical name,
   or NULL for an unknown name.  Use GCC's locale-independent TOLOWER. */
static const char *
pdp10_normalize_cpu_name (char *name)
{
  static const struct { const char *alias, *canonical; } aliases[] = {
    { "pdp6", "166" }, { "ka", "ka10" }, { "ki", "ki10" },
    { "kl", "kl10" }, { "ks", "ks10" }, { "sc30", "sc30m" }
  };
#define PDP10_CPU_NAME_ONLY(n, c, e, d) n,
  static const char *const names[] = { PDP10_CPU_NAMES (PDP10_CPU_NAME_ONLY) };
#undef PDP10_CPU_NAME_ONLY
  char *p, *q;
  const char *candidate;
  unsigned int i;

  for (p = q = name; *p; ++p)
    if (*p != '-')
      *q++ = TOLOWER (*p);
  *q = 0;
  candidate = name;
  for (i = 0; i < ARRAY_SIZE (aliases); ++i)
    if (!strcmp (candidate, aliases[i].alias))
      {
        candidate = aliases[i].canonical;
        break;
      }
  for (i = 0; i < ARRAY_SIZE (names); ++i)
    if (!strcmp (candidate, names[i]))
      return names[i];
  return NULL;
}
#endif
