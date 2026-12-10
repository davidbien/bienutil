#pragma once
// timepoint_lohmann.inl
// JSON serialization support for std::chrono::system_clock::time_point using nlohmann::json.
// dbien
// 21MAR2024

#include <chrono>
#include <cstdio>
#include <ctime>
#include <string>

namespace nlohmann {
using namespace __BIENUTIL_USE_NAMESPACE;

template<>
struct adl_serializer<std::chrono::system_clock::time_point> {
    static void to_json(json& j, const std::chrono::system_clock::time_point& tp) {
        auto tt = std::chrono::system_clock::to_time_t(tp);
        std::tm tm{};
#ifdef _WIN32
        gmtime_s(&tm, &tt);
#else
        gmtime_r(&tt, &tm);
#endif
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            tp.time_since_epoch() % std::chrono::seconds(1));
        if (ms.count() < 0) {
            ms += std::chrono::seconds(1);
            tt -= 1;
#ifdef _WIN32
            gmtime_s(&tm, &tt);
#else
            gmtime_r(&tt, &tm);
#endif
        }
        
        char buffer[48];
        size_t nLen = std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &tm);
        // Three digits of milliseconds - ".5Z" reads as 500ms anywhere else.
        std::snprintf(buffer + nLen, sizeof(buffer) - nLen, ".%03dZ", int(ms.count()));
        j = std::string(buffer);
    }

    static void from_json(const json& j, std::chrono::system_clock::time_point& tp) {
        std::string iso8601 = j.get<std::string>();
        std::tm tm = {};
        int milliseconds = 0;
        const int nParsed = sscanf(iso8601.c_str(), "%d-%d-%dT%d:%d:%d.%dZ",
               &tm.tm_year, &tm.tm_mon, &tm.tm_mday,
               &tm.tm_hour, &tm.tm_min, &tm.tm_sec,
               &milliseconds);
        if (nParsed < 6) {
            throw std::runtime_error("Invalid ISO8601 timestamp: " + iso8601);
        }
        
        tm.tm_year -= 1900;
        tm.tm_mon -= 1;
        
        // The string is UTC (to_json() writes gmtime()) - timegm(), not mktime(), which took it as local time and moved every
        //  date by the time zone's offset each time it was read back and written again.
#ifdef _WIN32
        tp = std::chrono::system_clock::from_time_t(_mkgmtime(&tm));
#else
        tp = std::chrono::system_clock::from_time_t(timegm(&tm));
#endif
        tp += std::chrono::milliseconds(milliseconds);
    }
};

} // namespace nlohmann 