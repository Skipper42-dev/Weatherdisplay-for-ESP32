/*======================================================================================
 *  build_time — when, and from which commit, this firmware was built (include/app.h)
 *
 *  The one file compiled again by every build that changed anything: tools/gzip_webui.py
 *  makes it depend on every file in src/ and include/ and keeps it out of the object
 *  cache, so __DATE__ and __TIME__ are those of the latest such build. Until 15 Dec 2026
 *  this was main.cpp, which made every build about 15 s longer. Keep this file small.
 *====================================================================================*/
#include "app.h"

#if __has_include("fw_rev.inc")
#include "fw_rev.inc"          /* FW_REV, " (98f00db+)": tools/gzip_webui.py */
#else
#define FW_REV ""
#endif

const char BUILD_TIME[] = __DATE__ " " __TIME__;
const char FW_TEXT[] = FW_VERSION FW_REV;
