/*======================================================================================
 *  layout — where everything on the pages goes, for all three panels
 *
 *  Plain preprocessor: no drawing code, no library. It needs SCREEN_W, SCREEN_H and
 *  the PANEL_FONT_* figures from panel_geom.h and nothing else, so a program on a PC
 *  (docs/manual_tools/screens) can draw with the same constants at each resolution.
 *====================================================================================*/
#ifndef LAYOUT_H
#define LAYOUT_H

#if !defined(SCREEN_W) || !defined(SCREEN_H) || !defined(PANEL_FONT_SMALL_PX)
#error "layout.h needs SCREEN_W, SCREEN_H and PANEL_FONT_*: include panel_geom.h first"
#endif

/*  SCREEN_W and SCREEN_H come from include/panel_geom.h, which derives them from
 *  the one PANEL_* macro platformio.ini defines for the environment being built.
 *  Nothing below is allowed to assume a particular value.
 *
 *  HOW THE LAYOUT SCALES
 *
 *  Every tuned constant in this file was picked by eye on the 480 x 320 panel with
 *  the 15 px font. Rather than keep three sets of them, each one is expressed as a
 *  scaling of the value that was tuned there, through one of three functions:
 *
 *      SX(v)   horizontal geometry      v * SCREEN_W / 480
 *      SY(v)   vertical geometry        v * SCREEN_H / 320
 *      SF(v)   anything set by the text v * font size / 15
 *
 *  Which one applies is a question about what the number means, and the answer is
 *  in the comment beside it. A box that tiles the screen scales with the screen; a
 *  row pitch that has to clear the glyph height scales with the font; an inset of
 *  one or two pixels is a hairline and does not scale at all.
 *
 *  The three panels are not similar rectangles — 1.50, 1.67 and 1.71 — so a single
 *  factor would stretch one axis. Hence the split, and hence nothing here uses a
 *  diagonal or an area.
 *
 *  At 480 x 320 with the 15 px font all three functions multiply and divide by the
 *  same number, so every constant below is exactly the integer it was tuned to. What
 *  goes wrong on the other two when a layout is stretched, and has to be looked at
 *  there: a box wider than the screen, a plot with no height left, text rows
 *  overflowing their box.
 *
 *  Integer division truncates, which is deliberate: it keeps everything on whole
 *  pixels and makes the derived widths tile exactly, since the last column always
 *  takes the remainder rather than a computed share. */
#define REF_W                480         /* the panel the constants were tuned on */
#define REF_H                320
#define REF_FONT              15         /* ... and the font they were tuned with */

#define SX(v)                ((v) * SCREEN_W / REF_W)
#define SY(v)                ((v) * SCREEN_H / REF_H)
#define SF(v)                ((v) * PANEL_FONT_SMALL_PX / REF_FONT)

/*  A strip that has to hold `rows` lines of the small font plus `pad` pixels of
 *  padding. The right way to size anything that holds text, and not the same thing
 *  as SF() of the height it has at 480 x 320: the font's real line height does not
 *  scale with its nominal size (16, 24, 32 for 15, 20, 26 px), so SF(18) comes out
 *  one pixel short of a 32 px line and the footer clips its descenders. */
#define ST(rows, pad)        ((rows) * PANEL_FONT_SMALL_H + SF(pad))

/*  Where the middle of a line of digits is, counted from the top of the text box
 *  (the y given to drawString with DAT_TL). The icons in front of the readings
 *  are centred on it; see icon_on_text() in draw.h.
 *
 *  Taken from the glyph metrics of the NotoSansBold fonts: the digits stand
 *  (font ascent - glyph dY) below the top and are h rows tall -
 *
 *      15 px   ascent 14, digits dY 11, h 11   -> rows  3..13, middle  8
 *      20 px   ascent 19, digits dY 15, h 15   -> rows  4..18, middle 11
 *      26 px   ascent 25, digits dY 19, h 19   -> rows  6..24, middle 15 */
#if   PANEL_FONT_SMALL_PX == 15
  #define TXT_DIGIT_MID       8
#elif PANEL_FONT_SMALL_PX == 20
  #define TXT_DIGIT_MID      11
#elif PANEL_FONT_SMALL_PX == 26
  #define TXT_DIGIT_MID      15
#else
  #error "TXT_DIGIT_MID: no value for this font size - measure it as described above"
#endif

/*----- the wind rose of the weather page -------------------------------------------
 *  The arrow turns about the ring's centre, in a square of WIND_BOX_PX around it.
 *  Everything else is derived, so the drawn circle and the arrow's centre of rotation
 *  cannot drift apart.
 *
 *  WIND_ARROW_OFFSET_DEG covers the two things this end cannot know: which way the
 *  bitmap points when unrotated, and which convention you want. OpenWeather's
 *  wind_deg is the direction the wind blows FROM, which is the meteorological
 *  convention and the same one compass_point() prints on the aircraft page - "N"
 *  means a wind out of the north. With an up-pointing bitmap and 0 here, the arrow
 *  therefore points at where the air is coming from, like a weather vane. Put 180
 *  here to show where it is going instead, or 90/270 if the bitmap turns out to
 *  point sideways. The longer white tick on the ring is north, so you can read the
 *  answer straight off the screen. */
#define WIND_ARROW_IMG       "/icons/red-arrow16px"
/*  SY throughout: the rose is a graphic, not text. The arrow bitmap itself does not
 *  scale - it is a file on the filesystem - so regenerate /icons/red-arrow16px.bmp at
 *  about SY(16) for the bigger panels (tools/scale_assets.py does) or the arrow will
 *  look lost inside the ring. wx_compass() centres whatever size it finds, so a
 *  mismatch is cosmetic, not broken. */
#define WIND_BOX_PX          SY(60)
#define WIND_PIVOT           (WIND_BOX_PX / 2)
/*  The hub is computed from the font and is WIND_HUB_R at least. It stays well inside the
 *  ring — at 1024 x 600 it is 22 px against 43 — and the needle orbits between them. */
#define WIND_RADIUS          SY(23)      /* the compass ring                     */
#define WIND_HUB_R           SY(11)      /* floor for the disc behind the number */
#define WIND_ARROW_OFFSET_DEG 0

/*----- the band of an official warning, at the top of the weather page --------------*/
#define NINA_BAND_H          (ST(1, 4) + 2 - SF(1))

/*----- the two chart pages ---------------------------------------------------------*/
#define PLOT_R_MARGIN        SX(6)      /* right-hand inset of both              */

/*----- PAGE_HOURLY: temperature above, precipitation and probability below ---------*/
/*  Chained upward from the bottom edge, because the summary strip and the hour
 *  labels are font-sized and fixed while the plots should absorb whatever height
 *  is left over. On a taller panel the temperature trace grows and everything
 *  else stays where it belongs. */
#define HR_X0                SF(36)     /* left edge of both plots, label gutter */
#define HR_X1               (SCREEN_W - PLOT_R_MARGIN)
#define HR_SUM_H             ST(2, 22)  /* summary strip, two text rows          */
#define HR_SUM_Y             (SCREEN_H - HR_SUM_H)
#define HR_AX_H              ST(1, 5)   /* hour labels                           */
#define HR_AX_Y              (HR_SUM_Y - HR_AX_H)
#define HR_P_Y1              (HR_AX_Y - 3)
#define HR_P_H               SY(58)     /* precipitation and PoP plot            */
#define HR_P_Y0              (HR_P_Y1 - HR_P_H)
/*  The summary strip's four cells: icon at the origin, text HR_SUM_TXT_DX in.
 *  The origins are tuned to the widest label each cell can hold rather than
 *  being a uniform grid, so they are constants to retune on a wider panel, not
 *  derivations. Pairing icon and text through one origin at least stops the two
 *  drifting apart. */
#define HR_SUM_C0_X          SF(4)
#define HR_SUM_C1_X          SF(126)
#define HR_SUM_C2_X          SF(266)
#define HR_SUM_C3_X          SF(386)
#define HR_SUM_TXT_DX        SF(18)
#define HR_T_Y0              SF(28)     /* temperature plot, under the header    */
#define HR_T_Y1              (HR_P_Y0 - 12)

/*----- PAGE_CLIMATE: three stacked traces over a derived-values strip --------------*/
/*  Three equal trace rows between the header and the derived-values block, which
 *  is anchored to the bottom edge. The pitch falls out of the space between them,
 *  so the rows stretch on a taller panel instead of leaving a gap. */
#define CL_X0                SF(80)     /* traces start right of the labels     */
#define CL_X1               (SCREEN_W - PLOT_R_MARGIN)
#define CL_DERIVED_H         ST(3, 18)  /* dew point, absolute humidity, trend  */
#define CL_DERIVED_Y         (SCREEN_H - CL_DERIVED_H)
#define CL_ROW0_Y            SF(24)
#define CL_ROW_PITCH         ((CL_DERIVED_Y - CL_ROW0_Y) / 3)
/*  Inside one trace row: the plot stops CL_ROW_GAP short of the row, and the label
 *  column beside it holds three lines of text - name, indoor value, outdoor value
 *  - at CL_ROW_TXT_PITCH. */
#define CL_ROW_GAP           SF(10)
#define CL_ROW_TXT_PITCH     ST(1, 4)
/*  With an SCD4x there are four rows in the same space - temperature, humidity,
 *  CO2 and pressure - so each is three quarters as tall. The gap under each plot
 *  shrinks with them, and clim_row() closes up the three text lines of the label
 *  column to whatever the shorter row leaves. */
#define CL4_ROW_PITCH        ((CL_DERIVED_Y - CL_ROW0_Y) / 4)
#define CL4_ROW_GAP          SF(6)
#define CL_ROW1_Y            (CL_ROW0_Y + CL_ROW_PITCH)
#define CL_ROW2_Y            (CL_ROW0_Y + 2 * CL_ROW_PITCH)
/*  The derived block's two rows: icon, then a label, then a second column. The
 *  second column starts in a different place on each row because the labels to
 *  its left are different lengths — text-tuned, not screen-derived. */
#define CL_D_ICON_X          SF(5)
#define CL_D_TXT_X           SF(24)
#define CL_D_VENT_X          SF(250)
#define CL_D_TREND_ICON_X    SF(196)
#define CL_D_TREND_TXT_X     SF(216)

/*----- PAGE_AIR: pollution block over the pollen list ------------------------------*/
#define AQ_TOP_Y             SF(24)
#define AQ_TOP_H             SY(96)
#define AQ_GAP               SY(26)     /* between the AQI block and the list   */
#define AQ_LIST_Y            (AQ_TOP_Y + AQ_TOP_H + AQ_GAP)
#define AQ_ROW_H             ST(1, 5)
/*  The pollutant bars: two rows of two, then one line of legend under them. */
#define AQ_BAR_Y             (AQ_TOP_Y + SF(38))
#define AQ_BAR_PITCH         ST(1, 8)
#define AQ_LEGEND_Y          (AQ_BAR_Y + AQ_BAR_PITCH + ST(1, 6))
/*  The pollen list's three columns: name, bar, verdict. The name and verdict
 *  columns are text, so they scale with the font, and the bar takes what is left. */
#define AQ_PL_BAR_X          SF(112)                 /* clears the widest name    */
#define AQ_PL_TXT_X          (SCREEN_W - SF(134))    /* verdict column, left edge */
#define AQ_PL_BAR_W          (AQ_PL_TXT_X - SF(6) - AQ_PL_BAR_X)

/*----- PAGE_ELBE: two text rows over the water level curve -------------------------*/
/*  Chained like the hourly page: the two text rows hang under the header, the hour
 *  labels and the footer are measured up from the bottom edge, and the plot takes
 *  whatever is left in between.
 *
 *      480 x 320    rows 26 / 48   plot  72..278   axis 281   foot 300
 *      800 x 480    rows 34 / 66   plot 100..420   axis 423   foot 451
 *     1024 x 600    rows 44 / 86   plot 131..522   axis 525   foot 562  */
#define EL_X0                SF(38)     /* plot left edge, metre labels left of it */
#define EL_X1               (SCREEN_W - PLOT_R_MARGIN)
#define EL_ROW1_Y            (SF(21) + SF(5))
#define EL_ROW2_Y            (EL_ROW1_Y + ST(1, 6))
#define EL_P_Y0              (EL_ROW2_Y + ST(1, 8))
#define EL_FOOT_H            ST(1, 4)
#define EL_FOOT_Y            (SCREEN_H - EL_FOOT_H)
#define EL_AX_H              ST(1, 3)
#define EL_AX_Y              (EL_FOOT_Y - EL_AX_H)
#define EL_P_Y1              (EL_AX_Y - 3)
/*  The second row lists the next three high and low waters in equal columns. */
#define EL_TIDE_COLS          3
#define EL_TIDE_X0           SF(4)
#define EL_TIDE_PITCH        ((SCREEN_W - 2 * EL_TIDE_X0) / EL_TIDE_COLS)

/*  The full-screen message screens, offset from the vertical centre so the block
 *  stays centred whatever the panel height. The spacings are text spacings and do
 *  not scale with the screen. */
#define MSG_TITLE_Y          (SCREEN_H / 2 - SF(105))
#define MSG_L1_Y             (SCREEN_H / 2 - SF( 45))
#define MSG_L2_Y             (SCREEN_H / 2 - SF( 15))
#define MSG_L3_Y             (SCREEN_H / 2 + SF( 35))
#define MSG_RADAR_Y          (SCREEN_H / 2 - SF( 30))
#define MSG_RADAR_SUB_Y      (SCREEN_H / 2)
#define MSG_WAIT_Y           (SCREEN_H / 2 - SF( 10))
/*  The WiFi setup screen: the title, then two QR codes side by side - join the
 *  setup network, open the setup page - each with its caption underneath. The QR
 *  frames take whatever is left of the height; PQ_SIDE is the most either may use,
 *  and wifi_ui_ap() fits whole pixels per module into it. */
#define PQ_TITLE_Y           SF(8)
#define PQ_TOP               (PQ_TITLE_Y + ST(1, 10))        /* top of the frames */
#define PQ_CAP_GAP           SF(8)                           /* frame to caption  */
#define PQ_CAP_PITCH         ST(1, 4)
#define PQ_CAP_H             (2 * PQ_CAP_PITCH + PANEL_FONT_SMALL_H)
#define PQ_SIDE_W            (SCREEN_W / 2 - SX(24))
#define PQ_SIDE_H            (SCREEN_H - PQ_TOP - PQ_CAP_GAP - PQ_CAP_H - SY(6))
#define PQ_SIDE              (PQ_SIDE_W < PQ_SIDE_H ? PQ_SIDE_W : PQ_SIDE_H)
#define PQ_CX1               (SCREEN_W / 4)
#define PQ_CX2               (SCREEN_W * 3 / 4)

/*  The "no data yet" notice a data page shows in place of its content. */
#define PG_WAIT_Y            (SCREEN_H / 2 - SF( 20))
#define PG_WAIT_SUB_Y        (SCREEN_H / 2 + SF(  6))

/*  The boot progress list: a label column, a status column, and six rows the
 *  block of which is centred vertically. BOOT_STATUS_X is set by the longest
 *  label, so it is a text constant rather than a fraction of the width. */
#define BOOT_X               SF(20)
#define BOOT_STATUS_X        SF(220)
#define BOOT_ROWS             6
#define BOOT_PITCH           ST(1, 4)
#define BOOT_Y0              ((SCREEN_H - BOOT_ROWS * BOOT_PITCH) / 2)
#define BOOT_ROW(n)          (BOOT_Y0 + (n) * BOOT_PITCH)

/*----- radar page overlays, measured up from the bottom edge -----------------------*/
#define RD_FOOT_H            ST(1, 2)   /* attribution, scale, frame time       */
/*  The 60 nowcast bars are right-aligned to the panel edge and the label takes
 *  whatever is left, so the strip follows the screen width instead of needing a
 *  hand-picked start column. The bar width scales but the 1 px gap does not: at SX(5)
 *  the bars grow with the panel while the hairline between them stays a hairline, which
 *  is what keeps 60 of them legible rather than turning into a solid block. */
#define RD_MIN_BAR_W         SX(5)
#define RD_MIN_BAR_GAP        1
#define RD_MIN_BARS          60
#define RD_MIN_PITCH         (RD_MIN_BAR_W + RD_MIN_BAR_GAP)
#define RD_MIN_R_MARGIN      SX(4)
#define RD_MIN_X             (SCREEN_W - RD_MIN_R_MARGIN \
                              - RD_MIN_BARS * RD_MIN_PITCH)
#define RD_MIN_H             ST(1, 8)   /* 60-minute precipitation strip        */
#define RD_ALERT_H           ST(1, 4)   /* one line per warning                 */
#define RD_ALERT_MAX          2          /* ... and at most this many on the map */

#endif /* LAYOUT_H */
