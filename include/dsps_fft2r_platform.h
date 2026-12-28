/*  Stand-in for the esp-dsp header that PNGdec's src/s3_simd_rgb565.S includes.
 *
 *  Why this file exists
 *  --------------------
 *  PNGdec 1.0.3 and later ship an ESP32-S3 SIMD routine, s3_rgb565(). Its two
 *  halves disagree about how to detect the platform:
 *
 *    src/s3_simd_rgb565.S   #ifdef ARDUINO_ARCH_ESP32
 *                           #include "dsps_fft2r_platform.h"
 *                           #if (dsps_fft2r_sc16_aes3_enabled == 1)
 *
 *    src/png.inl   line 564 #ifdef ARDUINO_ESP32S3_DEV
 *                           s3_rgb565(...)
 *
 *  dsps_fft2r_platform.h belongs to esp-dsp. When the Arduino core does not put
 *  it on the include path, the assembler stops with
 *  "fatal error: dsps_fft2r_platform.h: No such file or directory".
 *
 *  Defining the symbol to 1 rather than 0 is deliberate. PlatformIO defines
 *  ARDUINO_ESP32S3_DEV for board = esp32-s3-devkitc-1, so png.inl compiles the
 *  call unconditionally; with 0 the assembly would compile away and the link
 *  would fail on an undefined reference to s3_rgb565. With 1 the routine is
 *  assembled and the call resolves, and the value is correct anyway: the SIMD
 *  (AES3) instructions the routine uses do exist on the ESP32-S3.
 *
 *  Only s3_rgb565 is affected, and it is reached solely from the truecolor PNG
 *  path that ignores alpha. The radar images are 8-bit palette PNGs
 *  (PNG_PIXEL_INDEXED), so this code never actually runs here - it only has to
 *  assemble and link.
 *
 *  If a future core puts the real esp-dsp header back on the include path, this
 *  file can simply be deleted. Alternatively, pin the library to the last
 *  release without the SIMD source:  bitbank2/PNGdec@1.0.2
 */
#ifndef DSPS_FFT2R_PLATFORM_H
#define DSPS_FFT2R_PLATFORM_H

#include <sdkconfig.h>
#ifdef CONFIG_IDF_TARGET_ESP32S3
#define dsps_fft2r_sc16_aes3_enabled 1
#else                                     /* the P4: no such instructions, no such call */
#define dsps_fft2r_sc16_aes3_enabled 0
#endif

#endif /* DSPS_FFT2R_PLATFORM_H */
