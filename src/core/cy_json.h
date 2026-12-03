/*
 * Minimal JSON support.
 *  - JsonWriter streams output through a sink in small chunks, so large
 *    responses never need to be assembled in RAM.
 *  - JsonValue is a read-only view over an input buffer. jsonValidate() must
 *    succeed before values are walked.
 */
#pragma once

#include "cy_types.h"

namespace cy {

class Sink {
 public:
  virtual void write(const char *data, int len) = 0;
};

class JsonWriter {
 public:
  explicit JsonWriter(Sink &sink) : sink_(sink) {}

  void beginObject(const char *key = nullptr) { open(key, '{'); }
  void endObject() { close('}'); }
  void beginArray(const char *key = nullptr) { open(key, '['); }
  void endArray() { close(']'); }

  void num(const char *key, int32_t v);
  void unum(const char *key, uint32_t v);
  void boolean(const char *key, bool v);
  void str(const char *key, const char *v);
  void null(const char *key);
  void color(const char *key, int32_t rgb);  // "#rrggbb"
  void flush();

 private:
  void open(const char *key, char c);
  void close(char c);
  void prefix(const char *key);
  void put(char c);
  void puts(const char *s);
  void quoted(const char *s);
  void digits(uint32_t v);

  Sink &sink_;
  char buf_[256];
  int len_ = 0;
  bool comma_ = false;
};

struct JsonValue {
  const char *p = nullptr;
  const char *end = nullptr;

  bool valid() const { return p != nullptr; }
  bool isObject() const { return p && *p == '{'; }
  bool isArray() const { return p && *p == '['; }
  bool isString() const { return p && *p == '"'; }

  bool getInt(int32_t &out) const;      // integers only; true/false give 1/0
  bool getString(char *out, int cap) const;  // fails if it does not fit
  JsonValue member(const char *key) const;
};

/* Iterates the members of an object or the elements of an array. */
class JsonIter {
 public:
  explicit JsonIter(const JsonValue &v);
  /* For objects, key receives the member name (truncated names never match). */
  bool next(char *key, int keyCap, JsonValue &value);

 private:
  const char *p_;
  const char *end_;
  bool object_;
};

/* Checks the whole buffer is one well-formed JSON document (depth <= 6). */
bool jsonValidate(const char *text, size_t len, JsonValue &root);

}  // namespace cy
