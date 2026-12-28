/* The file system as the *_shot.cpp need it: LVGL reads the images itself, the history files are
 * not there. Real are only the guests of the sky: /guests is data/guests, /plugins a folder of the
 * PC named by HOST_PLUGINS, if there is one; HOST_GUESTS names another one for the first. */
#pragma once
#include <Arduino.h>
#include <filesystem>
#include <memory>

static inline std::string host_path(const char *p)
{
  const char *own = getenv("HOST_PLUGINS"), *image = getenv("HOST_GUESTS");
  if (!strncmp(p, "/guests", 7)) return image ? std::string(image) + (p + 7) : std::string(LV_FS_STDIO_PATH) + p;
  return !strncmp(p, "/plugins", 8) && own ? std::string(own) + (p + 8) : "";
}

struct File {
  std::shared_ptr<FILE> f;
  std::string           path, leaf;
  std::shared_ptr<std::filesystem::directory_iterator> dir;
  File() {}
  File(const std::string &p, const char *mode) : path(p), leaf(std::filesystem::path(p).filename().string())
  {
    if (std::filesystem::is_directory(p)) dir = std::make_shared<std::filesystem::directory_iterator>(p);
    else if (FILE *o = p.empty() ? nullptr : fopen(p.c_str(), *mode == 'w' ? "wb" : "rb")) f.reset(o, fclose);
  }
  explicit operator bool() const { return f || dir; }
  bool   isDirectory() const { return (bool)dir; }
  File   openNextFile()
  {
    if (*dir == std::filesystem::directory_iterator()) return File();
    const std::string p = (*dir)->path().string();
    ++*dir;
    return File(p, "r");
  }
  const char *name() const { return leaf.c_str(); }
  size_t read(uint8_t *b, size_t n)        { return f ? fread(b, 1, n, f.get()) : 0; }
  size_t write(const uint8_t *b, size_t n) { return f ? fwrite(b, 1, n, f.get()) : 0; }
  bool   seek(size_t) { return false; }
  size_t size() const { return f ? (size_t)std::filesystem::file_size(path) : 0; }
  void   close() { f.reset(); }
};
struct host_fs {
  bool exists(const char *p) { return strstr(p, "symb01.bin") || (*host_path(p).c_str() && std::filesystem::exists(host_path(p))); }
  File open(const char *p, const char *mode = "r") { return File(host_path(p), mode); }
  bool remove(const char *p) { std::error_code e; const std::string q = host_path(p); return q.empty() || std::filesystem::remove(q, e); }
  bool rename(const char *a, const char *b)
  {
    std::error_code e;
    std::filesystem::rename(host_path(a), host_path(b), e);
    return !e;
  }
  bool   mkdir(const char *) { return true; }
  size_t totalBytes() { return 4 << 20; }
  size_t usedBytes()  { return 1 << 20; }
};
static host_fs LittleFS;
