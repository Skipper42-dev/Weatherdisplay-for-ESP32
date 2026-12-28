/*======================================================================================
 *  psram_json - ArduinoJson documents whose memory comes from PSRAM
 *
 *      PSRAM_DOC(doc);              a JsonDocument named doc
 *
 *  Internal RAM is what this firmware is short of, and a document grows in blocks of
 *  about 2 kB whatever is put into it - the small ones belong here as well, filters
 *  included. If there is no PSRAM left, the document reports NoMemory.
 *
 *  On a PC (tests of the parsers) it is an ordinary document.
 *====================================================================================*/
#pragma once
#include <ArduinoJson.h>
#include <math.h>
#include <stdlib.h>

#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>

struct PsramJsonAllocator : ArduinoJson::Allocator {
  void *allocate(size_t n) override            { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM); }
  void  deallocate(void *p) override           { heap_caps_free(p); }
  void *reallocate(void *p, size_t n) override { return heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM); }
};
inline PsramJsonAllocator psram_json;
#define PSRAM_DOC(name)  JsonDocument name(&psram_json)

#else
#define PSRAM_DOC(name)  JsonDocument name
#endif

/*  A number that a source may send as a number or as a quoted string ("558"). NAN if it is
 *  neither, or missing. */
static inline float json_num(JsonVariantConst v)
{
  if (v.is<const char *>()) {
    const char *s = v.as<const char *>();
    char       *end;
    const float f = strtof(s, &end);
    return end == s ? NAN : f;
  }
  return v.is<float>() ? v.as<float>() : NAN;
}
