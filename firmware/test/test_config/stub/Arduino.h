// Masaüstü testi için Arduino String'in LampConfig'in kullandığı kadarı.
#pragma once
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string>

class String {
    std::string s_;
public:
    String() {}
    String(const char* s) : s_(s) {}
    String(const std::string& s) : s_(s) {}
    unsigned length() const { return unsigned(s_.size()); }
    const char* c_str() const { return s_.c_str(); }
    char operator[](unsigned i) const { return s_[i]; }
    bool endsWith(const char* t) const {
        const size_t n = strlen(t);
        return s_.size() >= n && s_.compare(s_.size() - n, n, t) == 0;
    }
    int indexOf(char c, unsigned from = 0) const {
        const size_t p = s_.find(c, from);
        return p == std::string::npos ? -1 : int(p);
    }
    String substring(unsigned a, unsigned b) const { return String(s_.substr(a, b - a)); }
    String substring(unsigned a) const { return String(s_.substr(a)); }
    long toInt() const { return strtol(s_.c_str(), nullptr, 10); }
    void toCharArray(char* out, unsigned n) const {
        strncpy(out, s_.c_str(), n - 1);
        out[n - 1] = 0;
    }
    bool operator==(const char* t) const { return s_ == t; }
    bool operator==(const String& t) const { return s_ == t.s_; }
    bool operator!=(const String& t) const { return s_ != t.s_; }
};

inline bool isDigit(char c) { return c >= '0' && c <= '9'; }
