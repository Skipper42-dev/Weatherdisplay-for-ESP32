/*======================================================================================
 *  guest_store - which guests of the sky there are, and where the files among them lie
 *
 *  Four are part of the firmware (sky_guests.h). The others are files (guest_file.h):
 *
 *      /guests/<id>.json    come with the filesystem image (data/guests)
 *      /plugins/<id>.json   the user's own, loaded one by one on the status page
 *
 *  An own one takes the place of a shipped one with the same id until it is deleted. To load or
 *  delete one touches that one file: no image, no restart. A filesystem image replaces them all;
 *  the own ones are held in PSRAM meanwhile and written back, as flights.h does with its map.
 *
 *  Files are read and checked in the web server's task only. ui_task asks for a guest by its id
 *  and gets it a moment later, ready to be played.
 *====================================================================================*/
#ifndef GUEST_STORE_H
#define GUEST_STORE_H

#include "guest_file.h"
#include "sky_guests.h"

#if PANEL_SKY
#define GUESTS_OWN     32                  /* files in /plugins, and their bytes together */
#define GUESTS_OWN_KB  160
#define GUESTS_ALL     96                  /* with those of the firmware and the image    */

/*----- for the task that draws ------------------------------------------------------------*/

/*  How the sky is now, once a second. */
void guest_store_sky(const guest_now_t &n);
/*  Not switched off on the status page. */
bool guest_on(guest_t g);
/*  The weights of all files that may come now, without the one called `but`, added up. `id` gets the one in
 *  whose share `at` lies, 0 .. that sum. */
float guest_files(const char *but, float at = 0, char *id = NULL);
/*  Asks for one, of the firmware or a file; guest_get() has it as soon as it is read. */
void guest_ask(const char *id, bool show = false);
/*  What has been asked for, here or on the status page (*show: at once, whatever is there now).
 *  With G_FILE the file is the caller's to free. */
bool guest_get(guest_t *g, guest_file_t **f, bool *show);
const char *guest_id(guest_t g);           /* of one of the firmware                      */

/*----- for the web server -------------------------------------------------------------------*/

void guest_store_begin(void);              /* LittleFS is mounted                         */
void guest_store_poll(void);               /* with each pass: reads one file at most      */

enum { GS_FIRMWARE, GS_SHIPPED, GS_OWN };
typedef struct {
  char     id[GUEST_ID], name[GUEST_NAME];                                /* in the page's language */
  uint8_t  from;                           /* GS_*                                        */
  bool     on, hides;                      /* hides: a shipped one has the same id        */
  uint16_t bytes;
  char     error[160];                     /* it cannot be played                         */
  char     when[200];                      /* why it does not come now, or when it does   */
} guest_info_t;
/*  The i-th; false: there are no more. */
bool guest_info(int i, guest_info_t *o);
/*  Files not looked at yet, own ones and their bytes. *shipped: the image has some at all. */
void guest_store_sum(int *unread, int *own, uint32_t *bytes, bool *shipped);

/*  Checks a file and keeps it. In `id` the one it has, if it could be read. */
bool guest_add(const char *text, size_t len, char *id, char *why, size_t cap);
/*  "on", "off", "del" or "show". */
bool guest_do(const char *what, const char *id, char *why, size_t cap);
bool guest_path(const char *id, char *path, size_t cap);

/*  Around a new filesystem image. */
void guest_store_hold(void);
void guest_store_put_back(void);

#endif /* PANEL_SKY */
#endif /* GUEST_STORE_H */
