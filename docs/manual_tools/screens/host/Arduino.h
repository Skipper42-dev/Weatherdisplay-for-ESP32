/* What the firmware's own headers and pages need of Arduino to run on a PC with the real
 * painter and LVGL (pages_shot.cpp). The clock, the semaphores and strlcpy() are those of the
 * smaller stand-in (../mock); here come a full String and a few more names. */
#pragma once
#include "../mock/Arduino.h"
#include <ctime>               /* here: later it would take the time() below away again */
#include <ctype.h>
#include <functional>
#include <limits.h>
#include <type_traits>

static inline time_t host_time(time_t *p) { if (p) *p = mock_now; return mock_now; }
#define time(p) host_time(p)

#define PROGMEM
typedef void *TaskHandle_t;
#define portMAX_DELAY 0
static inline void  delay(uint32_t) {}
static inline void *ps_malloc(size_t n) { return malloc(n); }
static inline bool  getLocalTime(struct tm *o, uint32_t = 0) { time_t t = mock_now; mock_localtime(&t, o); return true; }
using std::max;
using std::min;

class String {
  std::string s;
public:
  String(const char *c = "") : s(c ? c : "") {}
  String(const std::string &c) : s(c) {}
  explicit String(char c) : s(1, c) {}
  template <class T, class = typename std::enable_if<std::is_integral<T>::value && !std::is_same<T, char>::value>::type>
  explicit String(T v) : s(std::to_string(v)) {}
  explicit String(float v, int dp = 2)  { char b[40]; snprintf(b, sizeof(b), "%.*f", dp, v); s = b; }
  explicit String(double v, int dp = 2) { char b[40]; snprintf(b, sizeof(b), "%.*f", dp, v); s = b; }
  unsigned    length() const { return (unsigned)s.size(); }
  const char *c_str() const { return s.c_str(); }
  char        operator[](unsigned i) const { return s[i]; }
  String      substring(int a, int b = -1) const { return String(s.substr(a, b < 0 ? std::string::npos : b - a)); }
  int         indexOf(char c, int from = 0) const { const size_t p = s.find(c, from); return p == std::string::npos ? -1 : (int)p; }
  int         lastIndexOf(char c, int from) const { const size_t p = s.rfind(c, from); return p == std::string::npos ? -1 : (int)p; }
  void        remove(int i) { s.erase(i); }
  void        trim() { while (!s.empty() && s[0] == ' ') s.erase(0, 1); while (!s.empty() && s.back() == ' ') s.pop_back(); }
  String     &operator+=(const String &o) { s += o.s; return *this; }
  bool        operator==(const String &o) const { return s == o.s; }
  friend String operator+(const String &a, const String &b) { return String(a.s + b.s); }
  friend String operator+(const String &a, const char *b) { return String(a.s + b); }
  friend String operator+(const char *a, const String &b) { return String(a + b.s); }
};

class Stream {
public:
  virtual ~Stream() {}
  virtual size_t write(uint8_t) = 0;
  virtual size_t write(const uint8_t *, size_t) = 0;
  virtual int  available() = 0;
  virtual int  read() = 0;
  virtual int  peek() = 0;
  virtual void flush() {}
};
