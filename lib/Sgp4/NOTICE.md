# Sgp4 (vendored)

Hopperpop's Sgp4 library 1.0.3 (https://github.com/Hopperpop/Sgp4-Library, MIT licence,
see LICENSE), a port of David Vallado's SGP4 code. Vendored rather than taken from the
registry because of one change: the enumerators of `visibletype` and `shadowtransit`
(`daylight`, `none`, ...) are prefixed with `SGP4_`, since `daylight` collides with the C
library's global of that name from <time.h>.
