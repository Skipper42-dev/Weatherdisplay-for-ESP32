#pragma once
struct host_log {
  template <class... A> void printf(const char *, A...) {}
  template <class... A> void println(A...) {}
};
static host_log Log;
