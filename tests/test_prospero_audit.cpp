#include "prospero_audit.h"
#include <cassert>
#include <cstring>
#include <string>

int main()
{
    const char *list = "#EXTM3U\n"
        "#EXTINF:-1 tvg-id=\"a\" group-title=\"News\",Channel A\nhttps://example.test/a.ts\n"
        "#EXTINF:-1 tvg-id=\"b\" group-title=\"Sports\",Channel B\nhttps://example.test/b.ts\n";
    ProsperoAudit result{};
    prosperoAuditM3u(list, std::strlen(list), &result);
    assert(result.accepted == 2 && result.skipped == 0 && !result.full);
    assert(result.memory_bytes > 0);
    std::string large = "#EXTM3U\n";
    for (int i = 0; i < 41000; ++i)
        large += "#EXTINF:-1 tvg-id=\"id" + std::to_string(i) + "\" group-title=\"G\",C" +
                 std::to_string(i) + "\nhttps://example.test/" + std::to_string(i) + ".ts\n";
    prosperoAuditM3u(large.data(), large.size(), &result);
    assert(result.accepted == 41000 && result.skipped == 0 && !result.full);
}
