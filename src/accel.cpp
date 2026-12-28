/*======================================================================================
 *  accel - rectangles filled and copied by the ESP32-P4's pixel engines; see include/accel.h
 *====================================================================================*/
#include "accel.h"

#if PANEL_ACCEL
#include <Arduino.h>
#include <driver/ppa.h>
#include <esp_async_color_convert.h>
#include <esp_memory_utils.h>
#include "logring.h"

/*  An engine that reports an error is not asked again, and the log says so once. */
static bool given_up(const char *what, esp_err_t e)
{
  Log.printf("accel: %s: %s - the CPU does it from now on\n", what, esp_err_to_name(e));
  return true;
}

static inline bool on_line(const void *p, uint32_t stride)
{
  return ((((uintptr_t)p) | stride) & (ACCEL_ALIGN - 1)) == 0 && esp_ptr_external_ram(p);
}

bool accel_fill(void *row, uint32_t stride, int x, int w, int h, uint16_t c)
{
  static ppa_client_handle_t client = nullptr;
  static bool                off    = false;
  if (off || !on_line(row, stride)) return false;
  if (!client) {
    ppa_client_config_t cc = {};
    cc.oper_type             = PPA_OPERATION_FILL;
    cc.max_pending_trans_num = 1;
    const esp_err_t e = ppa_register_client(&cc, &client);
    if (e != ESP_OK) { off = given_up("fill", e); return false; }
  }
  ppa_fill_oper_config_t f = {};
  f.out.buffer          = row;
  f.out.buffer_size     = stride * (uint32_t)h;
  f.out.pic_w           = stride / 2;
  f.out.pic_h           = (uint32_t)h;
  f.out.block_offset_x  = (uint32_t)x;
  f.out.fill_cm         = PPA_FILL_COLOR_MODE_RGB565;
  f.fill_block_w        = (uint32_t)w;
  f.fill_block_h        = (uint32_t)h;
  f.fill_argb_color.a   = 0xFF;
  f.fill_argb_color.r   = (uint8_t)((c >> 8) & 0xF8);
  f.fill_argb_color.g   = (uint8_t)((c >> 3) & 0xFC);
  f.fill_argb_color.b   = (uint8_t)((c << 3) & 0xF8);
  f.mode                = PPA_TRANS_MODE_BLOCKING;
  const esp_err_t e = ppa_do_fill(client, &f);
  if (e != ESP_OK) off = given_up("fill", e);
  return e == ESP_OK;
}

bool accel_copy(const uint16_t *src, int src_stride, int sx, int sy,
                uint16_t *dst, int dst_stride, int dx, int dy, int w, int h)
{
  static async_color_convert_handle_t dma = nullptr;
  static bool                         off = false;
  if (off || !on_line(src, (uint32_t)src_stride * 2) || !on_line(dst, (uint32_t)dst_stride * 2)) return false;
  if (!dma) {
    async_color_convert_config_t cc = {};
    cc.dma_burst_size = 128;
    const esp_err_t e = esp_async_color_convert_install_dma2d(&cc, &dma);
    if (e != ESP_OK) { off = given_up("copy", e); return false; }
  }
  /*  The same format on both sides: a plain copy. */
  async_color_convert_request_t r = {};
  r.src_buffer       = src;
  r.src_stride       = (uint32_t)src_stride;
  r.src_height       = (uint32_t)(sy + h);
  r.src_x            = (uint32_t)sx;
  r.src_y            = (uint32_t)sy;
  r.dst_buffer       = dst;
  r.dst_stride       = (uint32_t)dst_stride;
  r.dst_height       = (uint32_t)(dy + h);
  r.dst_x            = (uint32_t)dx;
  r.dst_y            = (uint32_t)dy;
  r.copy_width       = (uint32_t)w;
  r.copy_height      = (uint32_t)h;
  r.src_color_format = ESP_COLOR_FOURCC_RGB16;
  r.dst_color_format = ESP_COLOR_FOURCC_RGB16;
  const esp_err_t e = esp_color_convert_blocking(dma, &r, -1);    /* it knows no other timeout */
  if (e != ESP_OK) off = given_up("copy", e);
  return e == ESP_OK;
}

#endif /* PANEL_ACCEL */
