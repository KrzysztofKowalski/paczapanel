#include "hid_util.h"

#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace pacza {

namespace fs = std::filesystem;

namespace {

// Read the HID_ID line from a uevent file: "HID_ID=0003:00000BDA:00001100"
// Returns {bus, vid, pid} or nothing.
std::optional<std::tuple<int, uint16_t, uint16_t>> read_hid_id(const fs::path& uevent) {
    std::ifstream f(uevent);
    if (!f) return std::nullopt;
    std::string line;
    while (std::getline(f, line)) {
        if (line.rfind("HID_ID=", 0) != 0) continue;
        // Format: HID_ID=0003:00000BDA:00001100
        std::istringstream ss(line.substr(7));
        std::string bus_s, vid_s, pid_s;
        if (!std::getline(ss, bus_s, ':')) return std::nullopt;
        if (!std::getline(ss, vid_s, ':')) return std::nullopt;
        if (!std::getline(ss, pid_s, ':')) return std::nullopt;
        try {
            int bus = std::stoi(bus_s, nullptr, 16);
            uint16_t vid = static_cast<uint16_t>(std::stoul(vid_s, nullptr, 16));
            uint16_t pid = static_cast<uint16_t>(std::stoul(pid_s, nullptr, 16));
            return std::tuple{bus, vid, pid};
        } catch (...) {
            return std::nullopt;
        }
    }
    return std::nullopt;
}

}  // namespace

std::vector<std::string> find_all_hidraw(uint16_t vid, uint16_t pid) {
    std::vector<std::string> result;
    const fs::path sys_class("/sys/class/hidraw");
    if (!fs::is_directory(sys_class)) return result;

    for (const auto& entry : fs::directory_iterator(sys_class)) {
        const std::string name = entry.path().filename().string();
        if (name.rfind("hidraw", 0) != 0) continue;

        // uevent lives at /sys/class/hidraw/hidrawN/device/uevent
        const fs::path uevent = entry.path() / "device" / "uevent";
        auto ids = read_hid_id(uevent);
        if (!ids) continue;
        auto [bus, v, p] = *ids;
        (void)bus;
        if (v == vid && p == pid) {
            result.push_back("/dev/" + name);
        }
    }
    return result;
}

std::optional<std::string> find_hidraw(uint16_t vid, uint16_t pid) {
    auto all = find_all_hidraw(vid, pid);
    if (all.empty()) return std::nullopt;
    return all.front();
}

bool parse_hex_color(const std::string& hex, uint8_t& r, uint8_t& g, uint8_t& b) {
    std::string s = hex;
    if (!s.empty() && s.front() == '#') s.erase(s.begin());
    if (s.size() != 6) return false;
    auto hexval = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    auto byte = [&](size_t i) -> int {
        int hi = hexval(s[i]);
        int lo = hexval(s[i + 1]);
        if (hi < 0 || lo < 0) return -1;
        return (hi << 4) | lo;
    };
    int rv = byte(0), gv = byte(2), bv = byte(4);
    if (rv < 0 || gv < 0 || bv < 0) return false;
    r = static_cast<uint8_t>(rv);
    g = static_cast<uint8_t>(gv);
    b = static_cast<uint8_t>(bv);
    return true;
}

}  // namespace pacza
