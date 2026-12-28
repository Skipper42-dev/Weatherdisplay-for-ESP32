/*======================================================================================
 *  lv_assets - the images, held in memory (lvp_img_cached(), lv_port.h)
 *
 *  LVGL can draw an image file row by row straight from LittleFS, which costs no memory,
 *  but it cannot turn an image it reads that way ("Partially decoded images cannot be
 *  transformed") - and reading a file inside a draw event is slow (12 ms a weather symbol)
 *  and deep on the stack. So the pages' images are loaded whole and kept in a cache.
 *  Through LVGL's own file API, so the PC renderer (LV_HOST) runs the same code.
 *====================================================================================*/
#include "lv_port.h"

static void *img_take(size_t n);
static void  img_drop(void *p);

/*  An image file whole into the cache's memory; NULL if it is missing or damaged. */
static const lv_image_dsc_t *img_load(const char *name)
{
  char         path[64];
  lv_fs_file_t f;
  if (lv_fs_open(&f, lvp_img(name, path, sizeof(path)), LV_FS_MODE_RD) != LV_FS_RES_OK) {
    LV_LOG_WARN("image %s not found", path);
    return NULL;
  }

  lv_image_dsc_t   *d = NULL;
  lv_image_header_t h;
  uint32_t          n = 0, end = 0;
  if (lv_fs_read(&f, &h, sizeof(h), &n) == LV_FS_RES_OK && n == sizeof(h) &&
      h.magic == LV_IMAGE_HEADER_MAGIC && lv_fs_seek(&f, 0, LV_FS_SEEK_END) == LV_FS_RES_OK &&
      lv_fs_tell(&f, &end) == LV_FS_RES_OK && end > sizeof(h) &&
      lv_fs_seek(&f, sizeof(h), LV_FS_SEEK_SET) == LV_FS_RES_OK) {
    const uint32_t size = end - (uint32_t)sizeof(h);
    /*  The descriptor and the pixels in one block; the descriptor's size keeps the
     *  pixels 4-byte aligned. */
    d = (lv_image_dsc_t *)img_take(sizeof(lv_image_dsc_t) + size);
    if (d) {
      lv_memzero(d, sizeof(*d));
      d->header    = h;
      d->data_size = size;
      d->data      = (const uint8_t *)(d + 1);
      if (lv_fs_read(&f, (void *)d->data, size, &n) != LV_FS_RES_OK || n != size) {
        img_drop(d);
        d = NULL;
      }
    }
  }
  lv_fs_close(&f);
  if (!d) LV_LOG_WARN("image %s could not be loaded", path);
  return d;
}

/*----- the image cache ----------------------------------------------------------------------
 *  LVP_IMG_CACHE_BYTES of LVGL's heap (PSRAM) at most; past that the image unused longest
 *  goes. The weather page needs about 80 kB of it at 800 x 480: four symbols, the moon,
 *  eight icons, the wind arrow.
 *
 *  Where PSRAM is short (SKY_LEAN) they have a room of their own, taken at the start. Coming one by
 *  one into the free memory, 14 kB each and in between the replies of the servers, they cut it into
 *  pieces that were too small for the next reply. */
#if SKY_LEAN
#define LVP_IMG_ROOM          1
#define LVP_IMG_CACHE_BYTES   (96 * 1024)
#else
#define LVP_IMG_ROOM          0
#define LVP_IMG_CACHE_BYTES   (160 * 1024)
#endif
#define LVP_IMG_CACHE_N       32

typedef struct {
  char                  name[40];
  const lv_image_dsc_t *d;
  uint32_t              used;            /* the call count of its last use */
} img_slot_t;

static img_slot_t *img_cache = NULL;       /* LVP_IMG_CACHE_N slots, on LVGL's heap */
static uint32_t    img_calls = 0, img_bytes = 0;
static uint8_t    *img_room  = NULL;       /* LVP_IMG_CACHE_BYTES, if LVP_IMG_ROOM        */

static uint32_t img_size(const lv_image_dsc_t *d) { return (uint32_t)sizeof(*d) + d->data_size; }

/*  The least recently used goes; false if there is none. */
static bool img_evict(void)
{
  int lru = -1;
  for (int i = 0; i < LVP_IMG_CACHE_N; i++)
    if (img_cache[i].d && (lru < 0 || img_cache[i].used < img_cache[lru].used)) lru = i;
  if (lru < 0) return false;
  img_bytes -= img_cache[lru].d->data_size;
  img_drop((void *)img_cache[lru].d);
  img_cache[lru].d = NULL;
  return true;
}

/*  Memory for an image: in the room the first gap that is large enough, and until there is one the
 *  least recently used go. What is drawn is drawn at once (LV_USE_OS 0), so none is still needed. */
static void *img_take(size_t n)
{
  if (!img_room) return lv_malloc(n);
  n = (n + 7) & ~(size_t)7;
  if (n > LVP_IMG_CACHE_BYTES) return NULL;
  for (;;) {
    size_t at = 0;
    for (int i = 0; i < LVP_IMG_CACHE_N; i++) {
      if (!img_cache[i].d) continue;
      const size_t from = (size_t)((const uint8_t *)img_cache[i].d - img_room), to = (from + img_size(img_cache[i].d) + 7) & ~(size_t)7;
      if (at < to && from < at + n) { at = to; i = -1; }                    /* in the way: behind it, and look again */
    }
    if (at + n <= LVP_IMG_CACHE_BYTES) return img_room + at;
    if (!img_evict()) return NULL;
  }
}

static void img_drop(void *p)
{
  if (!img_room) lv_free(p);
}

/*  The images not found, by a hash of their name: looked for once only. The filesystem
 *  does not change under a running firmware (a new image restarts it), and a page with
 *  images missing would otherwise ask for each of them at every redraw: two warnings an
 *  image each second, which push the whole start-up out of the log ring within a minute. */
#define LVP_IMG_MISSING_N     64
static uint32_t img_missing[LVP_IMG_MISSING_N];
static int      img_missing_n = 0;

static uint32_t img_hash(const char *s)            /* FNV-1a */
{
  uint32_t h = 2166136261u;
  while (*s) h = (h ^ (uint8_t)*s++) * 16777619u;
  return h;
}

const lv_image_dsc_t *lvp_img_cached(const char *name)
{
  if (!name) return NULL;
  if (!img_cache) {
    img_cache = (img_slot_t *)lv_malloc_zeroed(LVP_IMG_CACHE_N * sizeof(img_slot_t));
    if (!img_cache) return NULL;
    if (LVP_IMG_ROOM) img_room = (uint8_t *)lv_malloc(LVP_IMG_CACHE_BYTES);
  }
  img_calls++;
  for (int i = 0; i < LVP_IMG_CACHE_N; i++)
    if (img_cache[i].d && lv_strcmp(img_cache[i].name, name) == 0) {
      img_cache[i].used = img_calls;
      return img_cache[i].d;
    }

  const uint32_t h = img_hash(name);
  for (int i = 0; i < img_missing_n; i++)
    if (img_missing[i] == h) return NULL;

  const lv_image_dsc_t *d = img_load(name);
  if (!d) {
    if (img_missing_n < LVP_IMG_MISSING_N) img_missing[img_missing_n++] = h;
    return NULL;
  }
  img_bytes += d->data_size;

  /*  The least recently used go until it fits and a slot is free. */
  int free_slot;
  for (;;) {
    for (free_slot = 0; free_slot < LVP_IMG_CACHE_N && img_cache[free_slot].d; free_slot++) {}
    if ((free_slot < LVP_IMG_CACHE_N && img_bytes <= LVP_IMG_CACHE_BYTES) || !img_evict()) break;
  }
  lv_strlcpy(img_cache[free_slot].name, name, sizeof(img_cache[free_slot].name));
  img_cache[free_slot].d    = d;
  img_cache[free_slot].used = img_calls;
  return d;
}

size_t lvp_img_cache_bytes(void)
{
  return img_bytes;
}
