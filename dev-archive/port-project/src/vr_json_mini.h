// The Darkness VR: a small reader for the files Enhanced VR Presence writes (2026-12-28, DRK-039): objects, lists,
// numbers, strings, true / false / null. Pure, header only; used by vr_spheres_logic.cpp and vr_body_logic.cpp and
// covered by their tests. Not a general JSON library: no \u escapes (a backslash keeps the next character as it is),
// nesting held to kDepthMax.
#pragma once

#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace dkjson {

struct Val {
  enum Kind { NONE, NUM, STR, BOOL, ARR, OBJ } kind = NONE;
  double n = 0.0;
  bool b = false;
  std::string s;
  std::vector<Val> arr;
  std::map<std::string, Val> obj;
  const Val* get(const char* key) const {
    if (kind != OBJ) return nullptr;
    const auto it = obj.find(key);
    return it == obj.end() ? nullptr : &it->second;
  }
};

constexpr int kDepthMax = 12;

namespace detail {
inline void Blank(const std::string& t, size_t* i) {
  while (*i < t.size() && (t[*i] == ' ' || t[*i] == '\t' || t[*i] == '\r' || t[*i] == '\n')) ++*i;
}
inline bool Str(const std::string& t, size_t* i, std::string* out) {
  if (*i >= t.size() || t[*i] != '"') return false;
  for (++*i; *i < t.size(); ++*i) {
    if (t[*i] == '"') { ++*i; return true; }
    if (t[*i] == '\\' && *i + 1 < t.size()) ++*i;
    out->push_back(t[*i]);
  }
  return false;
}
inline bool Value(const std::string& t, size_t* i, Val* v, int depth) {
  Blank(t, i);
  if (*i >= t.size() || depth > kDepthMax) return false;
  const char c = t[*i];
  if (c == '{') {
    v->kind = Val::OBJ;
    ++*i;
    Blank(t, i);
    if (*i < t.size() && t[*i] == '}') { ++*i; return true; }
    for (;;) {
      Blank(t, i);
      std::string key;
      if (!Str(t, i, &key)) return false;
      Blank(t, i);
      if (*i >= t.size() || t[*i] != ':') return false;
      ++*i;
      if (!Value(t, i, &v->obj[key], depth + 1)) return false;
      Blank(t, i);
      if (*i >= t.size()) return false;
      if (t[*i] == ',') { ++*i; continue; }
      if (t[*i] == '}') { ++*i; return true; }
      return false;
    }
  }
  if (c == '[') {
    v->kind = Val::ARR;
    ++*i;
    Blank(t, i);
    if (*i < t.size() && t[*i] == ']') { ++*i; return true; }
    for (;;) {
      v->arr.emplace_back();
      if (!Value(t, i, &v->arr.back(), depth + 1)) return false;
      Blank(t, i);
      if (*i >= t.size()) return false;
      if (t[*i] == ',') { ++*i; continue; }
      if (t[*i] == ']') { ++*i; return true; }
      return false;
    }
  }
  if (c == '"') { v->kind = Val::STR; return Str(t, i, &v->s); }
  if (t.compare(*i, 4, "true") == 0) { v->kind = Val::BOOL; v->b = true; *i += 4; return true; }
  if (t.compare(*i, 5, "false") == 0) { v->kind = Val::BOOL; v->b = false; *i += 5; return true; }
  if (t.compare(*i, 4, "null") == 0) { *i += 4; return true; }
  char* end = nullptr;
  const double d = std::strtod(t.c_str() + *i, &end);
  if (end == t.c_str() + *i) return false;
  v->kind = Val::NUM;
  v->n = d;
  *i = static_cast<size_t>(end - t.c_str());
  return true;
}
}  // namespace detail

// The whole text as one value. False = not whole (a file caught half-written).
inline bool Parse(const std::string& text, Val* out) {
  size_t i = 0;
  Val v;
  if (!detail::Value(text, &i, &v, 0)) return false;
  *out = std::move(v);
  return true;
}
// A number of an object, or the fallback when it is not there, not a number or not finite.
inline float Num(const Val& o, const char* key, float fallback) {
  const Val* x = o.get(key);
  return x != nullptr && x->kind == Val::NUM && std::isfinite(x->n) ? static_cast<float>(x->n) : fallback;
}

}  // namespace dkjson
