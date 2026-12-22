// NVS yerine bellekte anahtar-bayt tablosu.
#pragma once
#include <cstring>
#include <map>
#include <string>
#include <vector>

struct FakeNvs {
    static std::map<std::string, std::vector<unsigned char>>& data() {
        static std::map<std::string, std::vector<unsigned char>> d; return d; }
    static std::map<std::string, size_t>& writes() {
        static std::map<std::string, size_t> w; return w; }
    // Bu anahtara yapılan bir sonraki yazma başarısız olur, eski değer kalır.
    static std::string& failNext() { static std::string k; return k; }
    // Hatadan önce aynı anahtara yapılacak başarılı yazma sayısı.
    static unsigned& skip() { static unsigned n = 0; return n; }
};

class Preferences {
public:
    bool begin(const char*, bool) { return true; }
    bool isKey(const char* k) { return FakeNvs::data().count(k) > 0; }
    size_t getBytesLength(const char* k) { return isKey(k) ? FakeNvs::data()[k].size() : 0; }
    size_t getBytes(const char* k, void* out, size_t n) {
        if (!isKey(k)) return 0;
        const auto& v = FakeNvs::data()[k];
        if (v.size() > n) return 0;
        memcpy(out, v.data(), v.size());
        return v.size();
    }
    size_t putBytes(const char* k, const void* in, size_t n) {
        if (FakeNvs::failNext() == k && FakeNvs::skip()) --FakeNvs::skip();
        else if (FakeNvs::failNext() == k) { FakeNvs::failNext().clear(); return 0; }
        ++FakeNvs::writes()[k];
        const unsigned char* p = static_cast<const unsigned char*>(in);
        FakeNvs::data()[k] = std::vector<unsigned char>(p, p + n);
        return n;
    }
};
