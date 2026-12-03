#include "cy_json.h"

namespace cy {

/* ---------- writer ---------- */
void JsonWriter::put(char c) {
  if (len_ >= static_cast<int>(sizeof(buf_))) flush();
  buf_[len_++] = c;
}
void JsonWriter::puts(const char *s) {
  while (*s) put(*s++);
}
void JsonWriter::flush() {
  if (len_) sink_.write(buf_, len_);
  len_ = 0;
}
void JsonWriter::quoted(const char *s) {
  static const char HEXD[] = "0123456789abcdef";
  put('"');
  for (; *s; s++) {
    uint8_t c = static_cast<uint8_t>(*s);
    if (c == '"' || c == '\\') {
      put('\\');
      put(*s);
    } else if (c < 0x20) {
      puts("\\u00");
      put(HEXD[c >> 4]);
      put(HEXD[c & 15]);
    } else {
      put(*s);
    }
  }
  put('"');
}
void JsonWriter::prefix(const char *key) {
  if (comma_) put(',');
  comma_ = true;
  if (key) {
    quoted(key);
    put(':');
  }
}
void JsonWriter::open(const char *key, char c) {
  prefix(key);
  put(c);
  comma_ = false;
}
void JsonWriter::close(char c) {
  put(c);
  comma_ = true;
}
void JsonWriter::digits(uint32_t v) {
  char tmp[12];
  int n = 0;
  do { tmp[n++] = '0' + (v % 10); v /= 10; } while (v);
  while (n) put(tmp[--n]);
}
void JsonWriter::num(const char *key, int32_t v) {
  prefix(key);
  if (v < 0) {
    put('-');
    digits(static_cast<uint32_t>(-(v + 1)) + 1);
  } else {
    digits(static_cast<uint32_t>(v));
  }
}
void JsonWriter::unum(const char *key, uint32_t v) {
  prefix(key);
  digits(v);
}
void JsonWriter::boolean(const char *key, bool v) {
  prefix(key);
  puts(v ? "true" : "false");
}
void JsonWriter::str(const char *key, const char *v) {
  prefix(key);
  quoted(v);
}
void JsonWriter::null(const char *key) {
  prefix(key);
  puts("null");
}
void JsonWriter::color(const char *key, int32_t value) {
  static const char HEXD[] = "0123456789abcdef";
  char s[8];
  s[0] = '#';
  for (int i = 0; i < 6; i++) s[1 + i] = HEXD[(value >> (20 - i * 4)) & 15];
  s[7] = 0;
  str(key, s);
}

/* ---------- reader ---------- */
namespace {

constexpr int MAX_DEPTH = 6;

const char *skipWs(const char *p, const char *end) {
  while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++;
  return p;
}

const char *skipString(const char *p, const char *end) {
  if (p >= end || *p != '"') return nullptr;
  for (p++; p < end; p++) {
    uint8_t c = static_cast<uint8_t>(*p);
    if (c == '"') return p + 1;
    if (c < 0x20) return nullptr;
    if (c == '\\') {
      if (++p >= end) return nullptr;
      if (*p == 'u') {
        for (int i = 0; i < 4; i++) {
          if (++p >= end || hexDigit(*p) < 0) return nullptr;
        }
      } else if (!(*p == '"' || *p == '\\' || *p == '/' || *p == 'b' || *p == 'f' ||
                   *p == 'n' || *p == 'r' || *p == 't')) {
        return nullptr;
      }
    }
  }
  return nullptr;
}

const char *skipLiteral(const char *p, const char *end, const char *word) {
  while (*word) {
    if (p >= end || *p++ != *word++) return nullptr;
  }
  return p;
}

bool isDigit(const char *p, const char *end) { return p < end && *p >= '0' && *p <= '9'; }

const char *skipNumber(const char *p, const char *end) {
  if (p < end && *p == '-') p++;
  if (!isDigit(p, end)) return nullptr;
  while (isDigit(p, end)) p++;
  if (p < end && *p == '.') {
    p++;
    if (!isDigit(p, end)) return nullptr;
    while (isDigit(p, end)) p++;
  }
  if (p < end && (*p == 'e' || *p == 'E')) {
    p++;
    if (p < end && (*p == '+' || *p == '-')) p++;
    if (!isDigit(p, end)) return nullptr;
    while (isDigit(p, end)) p++;
  }
  return p;
}

/* Returns the position after the value, or nullptr when malformed. */
const char *skipValue(const char *p, const char *end, int depth) {
  p = skipWs(p, end);
  if (p >= end) return nullptr;
  if (*p == '"') return skipString(p, end);
  if (*p == 't') return skipLiteral(p, end, "true");
  if (*p == 'f') return skipLiteral(p, end, "false");
  if (*p == 'n') return skipLiteral(p, end, "null");
  if (*p != '{' && *p != '[') return skipNumber(p, end);
  if (depth >= MAX_DEPTH) return nullptr;
  const bool object = *p == '{';
  const char closer = object ? '}' : ']';
  p = skipWs(p + 1, end);
  if (p < end && *p == closer) return p + 1;
  while (p && p < end) {
    if (object) {
      p = skipString(skipWs(p, end), end);
      if (!p) return nullptr;
      p = skipWs(p, end);
      if (p >= end || *p != ':') return nullptr;
      p++;
    }
    p = skipValue(p, end, depth + 1);
    if (!p) return nullptr;
    p = skipWs(p, end);
    if (p >= end) return nullptr;
    if (*p == closer) return p + 1;
    if (*p != ',') return nullptr;
    p++;
  }
  return nullptr;
}

/* Decode a validated string. Returns false if it does not fit. */
bool decodeString(const char *p, const char *end, char *out, int cap) {
  int n = 0;
  for (p++; p < end && *p != '"'; p++) {
    uint32_t cp = static_cast<uint8_t>(*p);
    bool raw = true;
    if (*p == '\\') {
      p++;
      switch (*p) {
        case 'b': cp = '\b'; break;
        case 'f': cp = '\f'; break;
        case 'n': cp = '\n'; break;
        case 'r': cp = '\r'; break;
        case 't': cp = '\t'; break;
        case 'u':
          cp = 0;
          for (int i = 0; i < 4; i++) cp = (cp << 4) | hexDigit(*++p);
          raw = false;
          break;
        default: cp = static_cast<uint8_t>(*p); break;
      }
    }
    char enc[3];
    int len = 1;
    if (raw || cp < 0x80) {
      enc[0] = static_cast<char>(cp);
    } else if (cp < 0x800) {
      enc[0] = static_cast<char>(0xC0 | (cp >> 6));
      enc[1] = static_cast<char>(0x80 | (cp & 63));
      len = 2;
    } else {
      if (cp >= 0xD800 && cp <= 0xDFFF) cp = '?';  // surrogate halves are not joined
      if (cp < 0x80) {
        enc[0] = static_cast<char>(cp);
      } else {
        enc[0] = static_cast<char>(0xE0 | (cp >> 12));
        enc[1] = static_cast<char>(0x80 | ((cp >> 6) & 63));
        enc[2] = static_cast<char>(0x80 | (cp & 63));
        len = 3;
      }
    }
    if (n + len >= cap) {
      out[n] = 0;
      return false;
    }
    for (int i = 0; i < len; i++) out[n++] = enc[i];
  }
  out[n] = 0;
  return true;
}

}  // namespace

bool jsonValidate(const char *text, size_t len, JsonValue &root) {
  const char *end = text + len;
  const char *p = skipWs(text, end);
  const char *after = skipValue(p, end, 0);
  if (!after || skipWs(after, end) != end) return false;
  root.p = p;
  root.end = end;
  return true;
}

bool JsonValue::getInt(int32_t &out) const {
  if (!p) return false;
  if (*p == 't') { out = 1; return true; }
  if (*p == 'f') { out = 0; return true; }
  const char *q = p;
  bool neg = false;
  if (*q == '-') { neg = true; q++; }
  if (!isDigit(q, end)) return false;
  int32_t v = 0;
  int n = 0;
  while (isDigit(q, end)) {
    if (++n > 9) return false;
    v = v * 10 + (*q++ - '0');
  }
  if (q < end && (*q == '.' || *q == 'e' || *q == 'E')) return false;
  out = neg ? -v : v;
  return true;
}

bool JsonValue::getString(char *out, int cap) const {
  if (!isString() || cap <= 0) return false;
  return decodeString(p, end, out, cap);
}

JsonValue JsonValue::member(const char *key) const {
  if (isObject()) {
    JsonIter it(*this);
    char name[24];
    JsonValue v;
    while (it.next(name, sizeof(name), v)) {
      if (strEq(name, key)) return v;
    }
  }
  return JsonValue();
}

JsonIter::JsonIter(const JsonValue &v)
    : p_(v.valid() && (v.isObject() || v.isArray()) ? v.p + 1 : nullptr),
      end_(v.end),
      object_(v.isObject()) {}

bool JsonIter::next(char *key, int keyCap, JsonValue &value) {
  if (!p_) return false;
  const char *p = skipWs(p_, end_);
  if (p >= end_ || *p == '}' || *p == ']') {
    p_ = nullptr;
    return false;
  }
  if (*p == ',') p = skipWs(p + 1, end_);
  if (object_) {
    const char *afterKey = skipString(p, end_);
    if (!afterKey) return false;
    if (key && !decodeString(p, end_, key, keyCap) && keyCap > 1) {
      key[0] = '\x01';  // too long: make sure it matches nothing
      key[1] = 0;
    }
    p = skipWs(afterKey, end_);
    p = skipWs(p + 1, end_);  // past ':'
  }
  value.p = p;
  value.end = end_;
  p_ = skipValue(p, end_, 1);
  return true;
}

}  // namespace cy
