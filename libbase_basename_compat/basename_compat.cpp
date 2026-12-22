/*
 * OEM libnvram.so (A10) still references old android::base APIs:
 *   Basename(const std::string&)
 *   Trim(const std::string&)
 * A17 Basename is string_view-only; Trim is a header-only template with
 * different mangling. LD_PRELOAD this into nvram_daemon / fuelgauged_nvram.
 */
#include <android-base/file.h>

#include <cctype>
#include <string>
#include <string_view>

namespace android {
namespace base {

std::string Basename(const std::string& path) {
    return Basename(std::string_view(path));
}

// Non-template ABI expected by OEM libnvram; do not call A17 Trim<> (different
// mangling / extern-template).
std::string Trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() &&
           std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start &&
           std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

}  // namespace base
}  // namespace android
