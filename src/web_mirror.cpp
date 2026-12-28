/*======================================================================================
 *  web_mirror - the display in a browser: its picture, taps and swipes
 *
 *      GET  /mirror           the page: the picture as large as the window, and the
 *                             finger's or the mouse's taps and swipes go to the display
 *      GET  /api/mirror       what has changed on the glass since the last picture, as JPEGs
 *                             of tiles (below); ?since= takes the X-State of that picture,
 *                             without it everything has. 204: it still looks the same
 *      POST /api/touch        x0, y0, x1, y1 on the screen, and ms: one finished contact
 *
 *  Made to sit in a frame of another page, such as a dashboard of Home Assistant. The page
 *  asks for one picture after the other: the server serves one connection at a time, and a
 *  stream would hold it.
 *
 *  The ESP32-P4 has a JPEG encoder in hardware. The S3 encodes with Espressif's
 *  esp_new_jpeg, which comes with the Arduino core. The buffers exist while somebody
 *  watches and MIRROR_IDLE_MS longer.
 *
 *  Off until it is switched on on the status page (cfg.mirror, section "Home Assistant
 *  (MQTT)"); until then /mirror says so and the other two answer 403.
 *====================================================================================*/
#include "app.h"

#if SCREEN_MIRROR
#include <Arduino.h>
#include <WebServer.h>
#include <esp_heap_caps.h>
#include <esp_random.h>
#include <soc/soc_caps.h>
#include "lv_port.h"
#include "logring.h"
#include "settings.h"
#if SOC_JPEG_ENCODE_SUPPORTED
  #include <driver/jpeg_encode.h>
  #include <esp_cache.h>
#else
  #include <esp_jpeg_enc.h>
#endif

#define MIRROR_IDLE_MS   10000        /* without a picture: nobody watches any more       */
#define MIRROR_LOG_MS    30000        /* a line with the times, while somebody does       */
#define MIRROR_QUALITY   70

/*  A reply is one or more parts, each PART_HEAD bytes - tiles (16 bits), milliseconds of the
 *  encoder (16), bytes of the JPEG (32), little-endian - and the JPEG. The P4 has the memory for
 *  all tiles in one. The S3 has not: with 128 kB of PSRAM gone the sky was not made and a river
 *  gauge not fetched while somebody watched. */
#define PART_HEAD        8
#define OUT_HEAD         64           /* kept free for it; the P4's encoder writes at whole cache lines */
#if SOC_JPEG_ENCODE_SUPPORTED
  #define PART_TILES     TILES
  #define OUT_SIZE       (SCREEN_W * SCREEN_H / 3)
#else
  #define PART_TILES     24
  #define OUT_SIZE       (OUT_HEAD + 32 * 1024)
#endif

/*----- tiles ----------------------------------------------------------------------------------
 *  The screen in tiles of TILE_W x TILE_H, numbered row by row. Each has the sum of its
 *  pixels as they were last looked at, and the number of the look that found it changed. What
 *  a browser lacks are the tiles with a higher number than its last picture - so any number of
 *  browsers can watch, and no copy of the screen is needed.
 *
 *  Changed tiles go below one another into one narrow JPEG. Its blocks are 16 x 8 pixels
 *  (4:2:2), a tile is a whole number of them, so no tile shows traces of its neighbour. */
#define TILE_W   (SCREEN_W == 1024 ? 64 : 80)
#define TILE_H   40
#define TILES_X  (SCREEN_W / TILE_W)
#define TILES_Y  (SCREEN_H / TILE_H)
#define TILES    (TILES_X * TILES_Y)
static_assert(TILES_X * TILE_W == SCREEN_W && TILES_Y * TILE_H == SCREEN_H, "tiles do not fill the screen");
static_assert(TILE_W % 16 == 0 && TILE_H % 8 == 0, "a tile is not a whole number of JPEG blocks");

typedef struct {
  uint32_t look;                      /* the looks so far, 0 none                         */
  uint32_t sum[TILES];
  uint32_t changed[TILES];            /* the look that found it changed                   */
} tiles_t;

/*  Looks at the screen. A tile that is being drawn just now gets the sum of what was there,
 *  and is found changed again the next time. */
static void tiles_look(tiles_t *t, const uint16_t *px)
{
  const uint32_t now = ++t->look;
  for (int ty = 0; ty < TILES_Y; ty++) {
    uint32_t h[TILES_X] = {};
    for (int y = 0; y < TILE_H; y++) {
      const uint32_t *p = (const uint32_t *)(px + (size_t)(ty * TILE_H + y) * SCREEN_W);
      for (int tx = 0; tx < TILES_X; tx++) {
        uint32_t a = h[tx];
        for (int i = 0; i < TILE_W / 2; i++) a = (((a << 5) | (a >> 27)) ^ *p++) * 0x9E3779B9u;
        h[tx] = a;
      }
    }
    for (int tx = 0; tx < TILES_X; tx++) {
      const int k = ty * TILES_X + tx;
      if (now > 1 && t->sum[k] == h[tx]) continue;
      t->sum[k]     = h[tx];
      t->changed[k] = now;
    }
  }
}

/*  The tiles changed after look `since` into `list`, and as hexadecimal digits into `mask`:
 *  four tiles each, the first one in the lowest bit. Returns how many. */
static int tiles_since(const tiles_t *t, uint32_t since, uint8_t *list, char *mask)
{
  int n = 0;
  for (int k = 0; k < TILES; k += 4) {
    int d = 0;
    for (int i = k; i < k + 4 && i < TILES; i++) {
      if (t->changed[i] <= since) continue;
      list[n++] = (uint8_t)i;
      d |= 1 << (i - k);
    }
    *mask++ = "0123456789abcdef"[d];
  }
  *mask = 0;
  return n;
}
static_assert(TILES <= 256, "a tile's number is a byte");

/*  The JPEG's height for n tiles: a multiple of 16 lines, whatever the encoder takes at a time. */
static inline int tiles_lines(int n) { return (n * TILE_H + 15) & ~15; }

/*  Lines y to y + lines - 1 of the n tiles below one another. Below the last tile its last line
 *  goes on. */
static void tiles_copy(const uint16_t *px, const uint8_t *list, int n, int y, int lines, uint16_t *to)
{
  for (; lines > 0; lines--, y++, to += TILE_W) {
    const int      l = y < n * TILE_H ? y : n * TILE_H - 1;
    const int      k = list[l / TILE_H];
    memcpy(to, px + (size_t)(k / TILES_X * TILE_H + l % TILE_H) * SCREEN_W + k % TILES_X * TILE_W, TILE_W * 2);
  }
}

/*----- state ---------------------------------------------------------------------------------*/
static WebServer *srv;
static bool     (*may_change)(void);

static tiles_t           *tiles   = NULL;               /* PSRAM, kept from the first picture */
static uint32_t           epoch   = 0;                  /* tells this start from the one before */
static uint8_t           *out     = NULL;
static size_t             out_len = 0;
static int                quality = MIRROR_QUALITY;
static volatile uint32_t  seen_ms = 0;                  /* the last picture asked for; 0 none */

/*  For the log line. */
static struct { uint32_t t0, n, same, look, tiles, enc, enc_max, send, all_max, bytes, dram_min; } st;

/*----- the encoder ----------------------------------------------------------------------------
 *  4:2:2, not 4:2:0: thin coloured lines and small text keep their colour. */
#if SOC_JPEG_ENCODE_SUPPORTED

static jpeg_encoder_handle_t enc = NULL;
static uint16_t             *in  = NULL;                /* the tiles below one another    */

static void enc_close(void)
{
  if (enc) jpeg_del_encoder_engine(enc);
  enc = NULL;
  free(in);
  free(out);
  in  = NULL;
  out = NULL;
}

static bool enc_open(void)
{
  if (enc) return true;
  jpeg_encode_engine_cfg_t        e = {};
  jpeg_encode_memory_alloc_cfg_t  m = {};
  size_t                          len;
  e.timeout_ms       = 200;
  m.buffer_direction = JPEG_ENC_ALLOC_OUTPUT_BUFFER;
  out = (uint8_t *)jpeg_alloc_encoder_mem(OUT_SIZE, &m, &out_len);
  m.buffer_direction = JPEG_ENC_ALLOC_INPUT_BUFFER;
  in  = (uint16_t *)jpeg_alloc_encoder_mem((size_t)tiles_lines(PART_TILES) * TILE_W * 2, &m, &len);
  if (out && in && jpeg_new_encoder_engine(&e, &enc) == ESP_OK) return true;
  enc = NULL;
  enc_close();
  return false;
}

/*  The framebuffer is written by DMA past the cache (panel.cpp): what the cache still has of
 *  it is an old picture. Nothing in it is the CPU's, so it can go. */
static void enc_fresh(const uint16_t *px)
{
  static bool     said = false;
  const esp_err_t r    = esp_cache_msync((void *)px, (size_t)SCREEN_W * SCREEN_H * 2, ESP_CACHE_MSYNC_FLAG_DIR_M2C);
  if (r != ESP_OK && !said) { said = true; Log.printf("mirror: cache says %s\n", esp_err_to_name(r)); }
}

static size_t enc_tiles(const uint16_t *px, const uint8_t *list, int n)
{
  jpeg_encode_cfg_t c     = {};
  uint32_t          bytes = 0;
  c.width         = TILE_W;
  c.height        = (uint32_t)tiles_lines(n);
  c.src_type      = JPEG_ENCODE_IN_FORMAT_RGB565;
  c.sub_sample    = JPEG_DOWN_SAMPLING_YUV422;
  c.image_quality = (uint32_t)quality;
  tiles_copy(px, list, n, 0, tiles_lines(n), in);
  const esp_err_t r = jpeg_encoder_process(enc, &c, (const uint8_t *)in, c.height * TILE_W * 2,
                                           out + OUT_HEAD, out_len - OUT_HEAD, &bytes);
  if (r == ESP_OK) return bytes;
  Log.printf("mirror: encoder says %s\n", esp_err_to_name(r));
  return 0;
}

#else

static bool enc_open(void)
{
  if (!out) out = (uint8_t *)heap_caps_aligned_alloc(16, OUT_SIZE, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  out_len = OUT_SIZE;
  return out != NULL;
}

static void enc_close(void)
{
  free(out);
  out = NULL;
}

static void enc_fresh(const uint16_t *) { }             /* the CPU draws into it itself   */

/*  The encoder is made for one size of picture, so there is a new one for each. It takes some
 *  lines at a time, from a small buffer in internal RAM. */
static size_t enc_tiles(const uint16_t *px, const uint8_t *list, int n)
{
  jpeg_enc_config_t c     = {};
  jpeg_enc_handle_t enc   = NULL;
  int               bytes = 0;
  c.width       = TILE_W;
  c.height      = tiles_lines(n);
  c.src_type    = PANEL_SWAPPED ? JPEG_PIXEL_FORMAT_RGB565_BE : JPEG_PIXEL_FORMAT_RGB565_LE;
  c.subsampling = JPEG_SUBSAMPLE_422;
  c.quality     = (uint8_t)quality;
  c.rotate      = JPEG_ROTATE_0D;
  jpeg_error_t r = jpeg_enc_open(&c, &enc);
  if (r != JPEG_ERR_OK) {
    Log.printf("mirror: encoder not opened, error %d\n", (int)r);
    return 0;
  }
  const int block = jpeg_enc_get_block_size(enc);
  const int lines = block / (TILE_W * 2);
  uint16_t *strip = lines > 0 && c.height % lines == 0
                  ? (uint16_t *)heap_caps_aligned_alloc(16, (size_t)block, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) : NULL;
  if (!strip) r = JPEG_ERR_NO_MEM;
  for (int y = 0; r >= JPEG_ERR_OK && y < c.height; y += lines) {
    tiles_copy(px, list, n, y, lines, strip);
    r = jpeg_enc_process_with_block(enc, (const uint8_t *)strip, block, out + OUT_HEAD, (int)(out_len - OUT_HEAD), &bytes);
  }
  const uint32_t low = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  if (low < st.dram_min) st.dram_min = low;
  free(strip);
  jpeg_enc_close(enc);
  if (r >= JPEG_ERR_OK && bytes > 0) return (size_t)bytes;
  Log.printf("mirror: encoder says %d, %d tiles, %d B a block\n", (int)r, n, block);
  return 0;
}

#endif

/*  Encodes and sends n tiles as one part - or, if the JPEG gets too big, as two. */
static bool part_send(const uint16_t *px, const uint8_t *list, int n)
{
  const uint32_t t0  = micros();
  const uint32_t len = enc_tiles(px, list, n);
  const uint32_t t1  = micros(), us = t1 - t0;
  if (us > st.enc_max) st.enc_max = us;
  st.enc += us;
  if (!len) return n > 1 && part_send(px, list, n / 2) && part_send(px, list + n / 2, n - n / 2);
  if (!srv->client().connected()) return false;

  uint8_t       *head  = out + OUT_HEAD - PART_HEAD;
  const uint16_t tl[2] = { (uint16_t)n, (uint16_t)min<uint32_t>(us / 1000, 65535) };
  memcpy(head, tl, 4);
  memcpy(head + 4, &len, 4);
  srv->sendContent((const char *)head, PART_HEAD + len);
  st.tiles += (uint32_t)n;
  st.bytes += len;
  st.send  += micros() - t1;
  return true;
}

/*  Switched off on the status page: says so and returns true. */
static bool is_off(void)
{
  if (cfg.mirror) return false;
  srv->send(403, "text/plain", "switched off\n");
  return true;
}

/*----- GET /api/mirror ------------------------------------------------------------------------
 *  Read while ui_task may draw, like /api/screen.bmp: a picture can show a page half slid in.
 *  The next one puts that right. */
static void mirror_picture(void)
{
  if (is_off()) return;
  const uint16_t *px = ui_glass();
  if (!px || ota_active) { srv->send(503, "text/plain", "no picture\n"); return; }

  if (!tiles) {
    tiles = (tiles_t *)heap_caps_calloc(1, sizeof(tiles_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    epoch = esp_random();
  }
  const bool first = !out;
  if (!tiles || !enc_open()) { srv->send(503, "text/plain", "no memory for the encoder\n"); return; }
  if (first) {
    Log.println("mirror: somebody watches");
    memset(&st, 0, sizeof(st));
    st.t0       = millis();
    st.dram_min = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  }
  seen_ms = millis() | 1;
  if (srv->hasArg("q")) quality = constrain((int)srv->arg("q").toInt(), 20, 95);

  /*  ?since=EPOCH.LOOK; one of another start, or a look that has not been yet, counts as none. */
  uint32_t since = 0;
  {
    const String s = srv->arg("since");
    char        *e = NULL;
    if (s.length() && strtoul(s.c_str(), &e, 16) == epoch && *e == '.') since = strtoul(e + 1, NULL, 10);
    if (since > tiles->look) since = 0;
  }

  static uint8_t list[TILES];
  char           mask[TILES / 4 + 2], v[24];
  const uint32_t t0 = micros();
  enc_fresh(px);
  tiles_look(tiles, px);
  const int      n  = tiles_since(tiles, since, list, mask);
  const uint32_t t1 = micros();
  st.n++;
  st.look += t1 - t0;

  srv->sendHeader("Cache-Control", "no-store");
  snprintf(v, sizeof(v), "%lx.%lu", (unsigned long)epoch, (unsigned long)tiles->look);
  srv->sendHeader("X-State", v);
  if (!n) {
    st.same++;
    srv->send(204);
    return;
  }

  srv->sendHeader("X-Tiles", mask);
  srv->sendHeader("X-Look-Ms", String((t1 - t0) / 1000));
  srv->setContentLength(CONTENT_LENGTH_UNKNOWN);
  srv->send(200, "application/octet-stream", "");
  for (int i = 0; i < n; i += PART_TILES)
    if (!part_send(px, list + i, min(n - i, PART_TILES))) break;      /* the page counts them and asks again */
  srv->sendContent("");
  const uint32_t all = micros() - t1;
  if (all > st.all_max) st.all_max = all;
}

/*----- POST /api/touch ----------------------------------------------------------------------*/
static void mirror_touch(void)
{
  static const char *const name[] = { "x0", "y0", "x1", "y1" };
  long v[4];
  if (is_off() || !may_change()) return;
  for (int i = 0; i < 4; i++) {
    v[i] = srv->hasArg(name[i]) ? srv->arg(name[i]).toInt() : -1;
    if (v[i] < 0 || v[i] >= ((i & 1) ? SCREEN_H : SCREEN_W)) {
      srv->send(400, "text/plain", "x0, y0, x1, y1 on the screen, and ms\n");
      return;
    }
  }
  const long ms = constrain(srv->arg("ms").toInt(), 0L, 60000L);
  if (!ui_remote_touch((int)v[0], (int)v[1], (int)v[2], (int)v[3], (uint32_t)ms)) {
    srv->send(503, "text/plain", "busy\n");
    return;
  }
  srv->send(204);
}

/*----- GET /mirror --------------------------------------------------------------------------
 *  No picture for a while is said in words over the last one. ?info shows the figures. */
static const char MIRROR_PAGE[] PROGMEM = R"html(<!DOCTYPE html>
<html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Wetterdisplay</title>
<style>
html,body{margin:0;height:100%;background:#000;overflow:hidden}
body{display:flex;align-items:center;justify-content:center}
#box{position:relative;width:min(100vw,100vh*W/H);aspect-ratio:W/H}
canvas{display:block;width:100%;height:100%;touch-action:none;cursor:pointer;-webkit-user-select:none;user-select:none}
#note,#info{position:absolute;left:0;right:0;margin:auto;width:max-content;max-width:90%;padding:.4em .8em;border-radius:.4em;background:#000c;color:#fff;font:16px/1.3 system-ui,sans-serif;pointer-events:none}
#note{top:45%}
#info{bottom:0;font-size:12px}
.dot{position:absolute;width:28px;height:28px;margin:-14px;border-radius:50%;background:#fff8;pointer-events:none;animation:d .5s forwards}
@keyframes d{to{transform:scale(1.8);opacity:0}}
</style></head><body>
<div id="box"><canvas id="c" width="W" height="H"></canvas><div id="note" hidden></div><div id="info" hidden></div></div>
<script>
(()=>{
const T=TEXTS,$=i=>document.getElementById(i),c=$('c'),g=c.getContext('2d'),q=new URLSearchParams(location.search);
const say=t=>{$('note').textContent=t;$('note').hidden=!t};
let since='',wake=null,fails=0,shown=[];
const wait=ms=>new Promise(r=>{const t=setTimeout(r,ms);wake=()=>{clearTimeout(t);r()}});
async function picture(){
  const t=performance.now();
  const r=await fetch('api/mirror?since='+since+(q.has('q')?'&q='+encodeURIComponent(q.get('q')):''),{cache:'no-store',signal:AbortSignal.timeout(10000)});
  if(r.status==204)return false;
  if(!r.ok)throw r.status;
  const b=await r.arrayBuffer(),v=new DataView(b),m=r.headers.get('X-Tiles'),to=r.headers.get('X-State'),list=[],parts=[];
  if(since&&since.split('.')[0]!=to.split('.')[0]){location.reload();return true}
  for(let t=0;t<m.length*4;t++)if(parseInt(m[t>>2],16)>>(t&3)&1)list.push(t);
  let k=0,ms=0;
  for(let a=0;a+8<=b.byteLength;){
    const l=v.getUint32(a+4,true);
    parts.push([v.getUint16(a,true),createImageBitmap(new Blob([b.slice(a+8,a+8+l)],{type:'image/jpeg'}))]);
    ms+=v.getUint16(a+2,true);a+=8+l;
  }
  const pics=await Promise.all(parts.map(p=>p[1]));
  parts.forEach(([n],p)=>{
    for(let j=0;j<n&&k<list.length;j++,k++){const t=list[k];g.drawImage(pics[p],0,j*TH,TW,TH,t%NX*TW,Math.floor(t/NX)*TH,TW,TH)}
    pics[p].close();
  });
  if(k<list.length)throw 0;
  since=to;
  if(q.has('info')){
    const n=performance.now();shown=shown.filter(x=>n-x<5000);shown.push(n);
    $('info').hidden=false;
    $('info').textContent=(shown.length/5).toFixed(1)+'/s · '+Math.round(b.byteLength/1024)+' kB · '+Math.round(k*100*TW*TH/W/H)+' % · '+r.headers.get('X-Look-Ms')+'+'+ms+' ms · '+Math.round(n-t)+' ms';
  }
  return true;
}
(async()=>{
  for(;;){
    if(document.hidden){await wait(1000);continue}
    try{
      const fresh=await picture();
      fails=0;say('');
      await wait(fresh?20:150);
    }catch(e){
      if(e===403)say(T.off);
      else if(++fails>2)say(T.gone);
      await wait(1500);
    }
  }
})();
document.addEventListener('visibilitychange',()=>wake&&wake());

/* one finger at a time; the display itself decides what a contact means */
let p=null;
const at=e=>{const r=c.getBoundingClientRect(),k=(v,m)=>Math.max(0,Math.min(m-1,Math.round(v)));
  return[k((e.clientX-r.left)*W/r.width,W),k((e.clientY-r.top)*H/r.height,H)]};
c.addEventListener('pointerdown',e=>{if(p||e.button)return;p={id:e.pointerId,a:at(e),t:e.timeStamp};c.setPointerCapture(e.pointerId)});
c.addEventListener('pointercancel',()=>p=null);
c.addEventListener('pointerup',async e=>{
  if(!p||e.pointerId!=p.id)return;
  const a=p.a,b=at(e),ms=Math.round(e.timeStamp-p.t);p=null;
  const d=document.createElement('div');d.className='dot';d.style.left=b[0]*100/W+'%';d.style.top=b[1]*100/H+'%';
  $('box').append(d);setTimeout(()=>d.remove(),600);
  try{
    const r=await fetch('api/touch',{method:'POST',body:new URLSearchParams({x0:a[0],y0:a[1],x1:b[0],y1:b[1],ms})});
    if(r.status==401||r.status==403)say(T.no);
    if(wake)wake();
  }catch(x){}
});
c.addEventListener('contextmenu',e=>e.preventDefault());
})();
</script></body></html>
)html";

static void mirror_page(void)
{
  String p = FPSTR(MIRROR_PAGE);
  p.replace("TEXTS", L("{gone:'Keine Verbindung zum Display',no:'Bedienung abgelehnt: Web-Passwort nötig',"
                        "off:'Ausgeschaltet. Einschalten auf der Statusseite des Displays, Bereich „Home Assistant (MQTT)“'}",
                       "{gone:'No connection to the display',no:'Not allowed: web password needed',"
                        "off:'Switched off. Switch it on on the status page of the display, section “Home Assistant (MQTT)”'}"));
  p.replace("width=\"W\" height=\"H\"", "width=\"" + String(SCREEN_W) + "\" height=\"" + String(SCREEN_H) + "\"");
  p.replace("W/H", String(SCREEN_W) + "/" + String(SCREEN_H));
  p.replace("const T=", "const W=" + String(SCREEN_W) + ",H=" + String(SCREEN_H) + ",TW=" + String(TILE_W) +
                        ",TH=" + String(TILE_H) + ",NX=" + String(TILES_X) + ",T=");
  srv->sendHeader("Cache-Control", "no-cache");
  srv->send(200, "text/html; charset=utf-8", p);
}

/*----- for the rest of the firmware ----------------------------------------------------------*/
bool mirror_watched(void)
{
  const uint32_t t = seen_ms;
  return cfg.mirror && t && millis() - t < MIRROR_IDLE_MS;
}

void mirror_poll(void)
{
  if (!out) return;
  const uint32_t dt  = millis() - st.t0;
  const uint32_t low = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  if (low < st.dram_min) st.dram_min = low;
  if (dt >= MIRROR_LOG_MS || !mirror_watched()) {
    const uint32_t sent = st.n - st.same;
    if (st.n) {
      Log.printf("mirror: %lu looks in %lu s (%lu ms each), %lu pictures of %lu %% of the screen: encoded in %lu ms (a part max %lu), "
                 "sent in %lu ms (both max %lu), %lu.%lu kB; DRAM %u B free, lowest %lu, PSRAM %u B, stack %u B\n",
                 (unsigned long)st.n, (unsigned long)(dt / 1000), (unsigned long)(st.look / st.n / 1000),
                 (unsigned long)sent, (unsigned long)(sent ? st.tiles * 100 / sent / TILES : 0),
                 (unsigned long)(sent ? st.enc / sent / 1000 : 0), (unsigned long)(st.enc_max / 1000),
                 (unsigned long)(sent ? st.send / sent / 1000 : 0), (unsigned long)(st.all_max / 1000),
                 (unsigned long)(sent ? st.bytes / sent / 1024 : 0), (unsigned long)(sent ? st.bytes / sent % 1024 * 10 / 1024 : 0),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned long)st.dram_min,
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM), (unsigned)uxTaskGetStackHighWaterMark(NULL));
    }
    memset(&st, 0, sizeof(st));
    st.t0       = millis();
    st.dram_min = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  }
  if (!mirror_watched()) {
    enc_close();
    Log.println("mirror: nobody watches any more");
  }
}

void mirror_begin(WebServer &server, bool (*authorised)(void))
{
  srv        = &server;
  may_change = authorised;
  server.on("/mirror",         HTTP_GET,  mirror_page);
  server.on("/api/mirror",     HTTP_GET,  mirror_picture);
  server.on("/api/touch",      HTTP_POST, mirror_touch);
}
#endif /* SCREEN_MIRROR */
