#ifndef PDP10_FREESTANDING_ERRNO_V1_H
#define PDP10_FREESTANDING_ERRNO_V1_H

/* Optional, single-threaded freestanding math runtime.  A hosted OS may
 * provide its own compatible errno object instead of the archive member. */
#define EDOM 33
#define ERANGE 34
extern int errno;

#endif
