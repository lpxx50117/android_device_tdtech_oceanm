/*
 * 1) libhwcam_utils → libhiview.so (missing from extract): HiView/HiEvent no-ops.
 * 2) libmtkcam_stdutils → android::PropertyMap String8 API (A10 libutils).
 * 3) libcam.halsensor → String8::toUpper() (removed from A17 libutils; toLower remains).
 *
 * PropertyMap lives in a side-table keyed by `this` so we do not depend on the
 * caller's sizeof(PropertyMap). String8 helpers use the real AOSP header so
 * inline c_str()/size()/lockBuffer() resolve at compile time.
 */
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <mutex>
#include <string>
#include <unordered_map>

#include <utils/String8.h>

extern "C" {

void _ZN7HiEventC1Ei(void* /*self*/, int /*id*/) {}
void _ZN7HiEventD1Ev(void* /*self*/) {}

void* _ZN7HiEvent9PutStringERKNSt3__112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEES8_(
        void* self, const void* /*key*/, const void* /*value*/) {
    return self;
}

void _ZN6HiView6ReportER7HiEvent(void* /*event*/) {}

// android::String8::toUpper() — A10 ABI, gone from A17 libutils.
void _ZN7android7String87toUpperEv(android::String8* self) {
    const size_t length = self->size();
    if (length == 0) return;
    char* buf = self->lockBuffer(length);
    for (size_t i = 0; i < length; ++i) {
        buf[i] = static_cast<char>(toupper(static_cast<unsigned char>(buf[i])));
    }
    self->unlockBuffer(length);
}

}  // extern "C"

namespace {

using PropTable = std::unordered_map<std::string, std::string>;
using ObjTable = std::unordered_map<void*, PropTable>;

// Heap singletons: PropertyMap ctors run from other .so static initializers
// before our own static C++ objects would be constructed.
ObjTable& maps() {
    static ObjTable* t = new ObjTable();
    return *t;
}

std::mutex& mapsLock() {
    static std::mutex* m = new std::mutex();
    return *m;
}

}  // namespace

extern "C" {

void _ZN7android11PropertyMapC1Ev(void* self) {
    std::lock_guard<std::mutex> lock(mapsLock());
    maps()[self].clear();
}

void _ZN7android11PropertyMapD1Ev(void* self) {
    std::lock_guard<std::mutex> lock(mapsLock());
    maps().erase(self);
}

void _ZN7android11PropertyMap5clearEv(void* self) {
    std::lock_guard<std::mutex> lock(mapsLock());
    maps()[self].clear();
}

void _ZN7android11PropertyMap11addPropertyERKNS_7String8ES3_(
        void* self, const android::String8& key, const android::String8& value) {
    std::lock_guard<std::mutex> lock(mapsLock());
    maps()[self][key.c_str()] = value.c_str();
}

uint8_t _ZNK7android11PropertyMap11hasPropertyERKNS_7String8E(
        void* self, const android::String8& key) {
    std::lock_guard<std::mutex> lock(mapsLock());
    return maps()[self].count(key.c_str()) ? 1 : 0;
}

uint8_t _ZNK7android11PropertyMap14tryGetPropertyERKNS_7String8ERS1_(
        void* self, const android::String8& key, android::String8& out) {
    std::lock_guard<std::mutex> lock(mapsLock());
    auto it = maps()[self].find(key.c_str());
    if (it == maps()[self].end()) return 0;
    out.setTo(it->second.c_str());
    return 1;
}

uint8_t _ZNK7android11PropertyMap14tryGetPropertyERKNS_7String8ERb(
        void* self, const android::String8& key, bool& out) {
    std::lock_guard<std::mutex> lock(mapsLock());
    auto it = maps()[self].find(key.c_str());
    if (it == maps()[self].end()) return 0;
    const std::string& v = it->second;
    out = (v == "1" || v == "true" || v == "TRUE" || v == "True");
    return 1;
}

uint8_t _ZNK7android11PropertyMap14tryGetPropertyERKNS_7String8ERi(
        void* self, const android::String8& key, int& out) {
    std::lock_guard<std::mutex> lock(mapsLock());
    auto it = maps()[self].find(key.c_str());
    if (it == maps()[self].end()) return 0;
    out = static_cast<int>(strtol(it->second.c_str(), nullptr, 0));
    return 1;
}

uint8_t _ZNK7android11PropertyMap14tryGetPropertyERKNS_7String8ERf(
        void* self, const android::String8& key, float& out) {
    std::lock_guard<std::mutex> lock(mapsLock());
    auto it = maps()[self].find(key.c_str());
    if (it == maps()[self].end()) return 0;
    out = strtof(it->second.c_str(), nullptr);
    return 1;
}

}  // extern "C"
