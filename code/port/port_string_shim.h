/*******************************************************************************
 *                                O P E N  T S
 ******************************************************************************/
/* Port shim: MSVC CRT helpers the engine uses in files that never include
 * <windows.h> (string case helpers, path builders, a few constants). Because
 * port_early.h force-includes this file FIRST in every non-Windows TU, these
 * symbols are visible before any engine template is defined (fixing two-phase
 * name lookup) and before <windows.h> would otherwise provide them.
 *
 * Everything is individually guarded so a later windows_stub.h include that
 * also defines the same symbol is a harmless no-op. */
#ifndef OPENTS_PORT_STRING_SHIM_H
#define OPENTS_PORT_STRING_SHIM_H

#include <cctype>
#include <cstring>
#include <cstdio>
#include <cstdarg>

/* always.h supplies the MSVC string and path helpers outside Windows. */
#include "always.h"

inline char *strlwr(char *s) {
	if (s) for (char *p = s; *p; ++p) *p = (char)::tolower((unsigned char)*p);
	return s;
}

#ifndef OPENTS_PORT_CRT_HELPERS
#define OPENTS_PORT_CRT_HELPERS
inline int wsprintf(char *buf, const char *fmt, ...) {
	va_list ap; va_start(ap, fmt);
	int n = ::vsnprintf(buf, 4096, fmt, ap);
	va_end(ap);
	return n;
}
#endif /* OPENTS_PORT_CRT_HELPERS */

/* ---- Misc MSVC ctype / boolean constants -------------------------------- */
#ifndef TRUE
#define TRUE  1
#define FALSE 0
#endif

#endif /* OPENTS_PORT_STRING_SHIM_H */
