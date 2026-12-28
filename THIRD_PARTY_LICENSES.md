# Parts by others

What this project uses that others have made, with their licences. The project's own licence is in [LICENSE.md](LICENSE.md);
it does not apply to these parts.

## In the source tree

| Part | Where | By | Licence |
|---|---|---|---|
| Sgp4 1.0.3, satellite orbits | `lib/Sgp4/` | Hopperpop, after David Vallado | MIT, [text](lib/Sgp4/LICENSE) |
| Drawing of shapes and text boxes, adapted | `src/lv_paint.cpp` | LovyanGFX, lovyan03; Adafruit GFX, Adafruit Industries | BSD, [below](#lovyangfx-adafruit-gfx-and-the-pictures-of-the-moon) |
| Start sequence and touch of the ILI9488 | `include/panel_ili9488.h` | LovyanGFX, lovyan03 | FreeBSD, [below](#lovyangfx-adafruit-gfx-and-the-pictures-of-the-moon) |
| Start sequence of the EK79007 | `include/panel_dsi.h` | Espressif Systems, esp_lcd_ek79007 | [Apache 2.0](LICENSES/Apache-2.0.txt) |
| Noto Sans Bold, as bitmaps | `tools/fonts/`, `src/lv_fonts/` | The Noto Project Authors | [OFL 1.1](LICENSES/OFL-1.1.txt) |
| Pictures of the moon | `assets/moon/`, `assets/pix*/moon/`, `data/moon/`, `data/pix*/moon/` | Bodmer, [OpenWeather](https://github.com/Bodmer/OpenWeather) | FreeBSD, [below](#lovyangfx-adafruit-gfx-and-the-pictures-of-the-moon) |

## Libraries in the firmware

PlatformIO fetches them for the build; they are not in this repository.

| Library | By | Licence |
|---|---|---|
| [arduino-esp32](https://github.com/espressif/arduino-esp32) | Espressif Systems, Arduino and others | [LGPL 2.1 or later](LICENSES/LGPL-2.1.txt) |
| [ESP-IDF](https://github.com/espressif/esp-idf) with mbedTLS, lwIP, FreeRTOS, wpa_supplicant and others | Espressif Systems and others | [Apache 2.0](LICENSES/Apache-2.0.txt); the parts' own in [Espressif's list](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/COPYRIGHT.html) |
| [esp_new_jpeg](https://components.espressif.com/components/espressif/esp_new_jpeg), the JPEG encoder of the display in the browser, on ESP32-S3 boards | Espressif Systems | ESPRESSIF MIT, for use on Espressif's products only, [below](#esp_new_jpeg) |
| [LVGL](https://github.com/lvgl/lvgl) | LVGL Kft | MIT, [below](#lvgl) |
| in LVGL: QR Code generator | Project Nayuki | MIT, [below](#qr-code-generator) |
| in LVGL: TJpgDec | ChaN | its own, [below](#tjpgdec) |
| [ArduinoJson](https://github.com/bblanchon/ArduinoJson) | Benoit Blanchon | MIT, [below](#arduinojson) |
| [PubSubClient](https://github.com/knolleary/pubsubclient) | Nicholas O'Leary | MIT, [below](#pubsubclient) |
| [PNGdec](https://github.com/bitbank2/PNGdec) | BitBank Software, Inc., copyright 2020 | [Apache 2.0](LICENSES/Apache-2.0.txt) |
| in PNGdec: zlib | Jean-loup Gailly and Mark Adler | zlib, [below](#zlib) |
| [Adafruit BME280](https://github.com/adafruit/Adafruit_BME280_Library) | Limor Fried and Kevin Townsend, Adafruit Industries | BSD, [below](#adafruit-bme280) |
| [Adafruit BusIO](https://github.com/adafruit/Adafruit_BusIO) | Adafruit Industries | MIT, [below](#adafruit-busio) |
| [Adafruit Unified Sensor](https://github.com/adafruit/Adafruit_Sensor) | Adafruit Industries | [Apache 2.0](LICENSES/Apache-2.0.txt) |

The LGPL lets you build the firmware with a changed arduino-esp32: the whole source and the build files are here.

## Data

| Data | Source | Terms |
|---|---|---|
| Cities of the airports, `data/flcity.bin` | [OurAirports](https://ourairports.com) | public domain |
| Time zones, the list in `web/index.html` | [IANA Time Zone Database](https://www.iana.org/time-zones) | public domain |
| Stars, `include/sky_data.h` | Yale Bright Star Catalogue, 5th edition | public domain |

What the display fetches while it runs, and from whom, is in the section "Data sources" of [README.en.md](README.en.md). Those
services have terms of their own, some for personal, non-commercial use only.

## Texts

### LovyanGFX, Adafruit GFX and the pictures of the moon

```text
Copyright (c) 2020 lovyan03 (https://github.com/lovyan03/LovyanGFX)
Copyright (c) 2012 Adafruit Industries
Copyright (c) 2020 Bodmer (https://github.com/Bodmer)
All rights reserved.

Redistribution and use in source and binary forms, with or without modification,
are permitted provided that the following conditions are met:
1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright notice, this
   list of conditions and the following disclaimer in the documentation and/or
   other materials provided with the distribution.
THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY
EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT
SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED
TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH
DAMAGE.
```

### esp_new_jpeg

```text
ESPRESSIF MIT License

Copyright (c) 2024 <ESPRESSIF SYSTEMS (SHANGHAI) CO.，LTD>

Permission is hereby granted for use on all ESPRESSIF SYSTEMS products, in which case,
it is free of charge, to any person obtaining a copy of this software and associated
documentation files (the "Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the Software is furnished
to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or
substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
```

### LVGL

```text
MIT licence
Copyright (c) 2025 LVGL Kft

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the “Software”), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
```

### QR Code generator

```text
QR Code generator library (C)

Copyright (c) Project Nayuki. (MIT License)
https://www.nayuki.io/page/qr-code-generator-library

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
the Software, and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:
- The above copyright notice and this permission notice shall be included in
  all copies or substantial portions of the Software.
- The Software is provided "as is", without warranty of any kind, express or
  implied, including but not limited to the warranties of merchantability,
  fitness for a particular purpose and noninfringement. In no event shall the
  authors or copyright holders be liable for any claim, damages or other
  liability, whether in an action of contract, tort or otherwise, arising from,
  out of or in connection with the Software or the use or other dealings in the
  Software.
```

### TJpgDec

```text
TJpgDec - Tiny JPEG Decompressor R0.03                      (C)ChaN, 2021
-----------------------------------------------------------------------------/
The TJpgDec is a generic JPEG decompressor module for tiny embedded systems.
This is a free software that opened for education, research and commercial
 developments under license policy of following terms.

 Copyright (C) 2021, ChaN, all right reserved.

* The TJpgDec module is a free software and there is NO WARRANTY.
* No restriction on use. You can use, modify and redistribute it for
  personal, non-profit or commercial products UNDER YOUR RESPONSIBILITY.
* Redistributions of source code must retain the above copyright notice.
```

### ArduinoJson

```text
The MIT License (MIT)
---------------------

Copyright © 2014-2026, Benoit BLANCHON

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the “Software”), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
```

### PubSubClient

```text
Copyright (c) 2008-2020 Nicholas O'Leary

Permission is hereby granted, free of charge, to any person obtaining
a copy of this software and associated documentation files (the
"Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sublicense, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice shall be
included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
```

### zlib

```text
  version 1.2.11, January 15th, 2017

  Copyright (C) 1995-2017 Jean-loup Gailly and Mark Adler

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.

  Jean-loup Gailly        Mark Adler
  jloup@gzip.org          madler@alumni.caltech.edu
```

### Adafruit BME280

```text
Copyright (c) 2015, Limor Fried & Kevin Townsend for Adafruit Industries 
All rights reserved. 

Redistribution and use in source and binary forms, with or without 
modification, are permitted provided that the following conditions are met: 

 * Redistributions of source code must retain the above copyright notice, 
   this list of conditions and the following disclaimer. 
 * Redistributions in binary form must reproduce the above copyright 
   notice, this list of conditions and the following disclaimer in the 
   documentation and/or other materials provided with the distribution. 
 * Neither the name of Adafruit Industries nor the names of its 
   contributors may be used to endorse or promote products derived from 
   this software without specific prior written permission. 

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" 
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE 
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE 
ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE 
LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR 
CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF 
SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS 
INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN 
CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) 
ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE 
POSSIBILITY OF SUCH DAMAGE.
```

### Adafruit BusIO

```text
The MIT License (MIT)

Copyright (c) 2017 Adafruit Industries

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
