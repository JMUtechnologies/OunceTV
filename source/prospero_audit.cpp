// Uses ProsperoTV's GPL-3.0-or-later catalog parser to audit M3U imports.
#include "prospero_audit.h"
#include "iptv_catalog.h"
#include <string_view>

extern "C" void prosperoAuditM3u(const char *text, size_t size, ProsperoAudit *out)
{
    *out = {};
    if (!text) return;
    iptv::ParseLimits limits;
    limits.max_channels = 60000;
    iptv::ParseReport report;
    auto catalog = iptv::ParseExtendedM3u(std::string_view(text, size), 0, limits, &report);
    out->accepted = report.accepted;
    out->duplicates = report.duplicates;
    out->skipped = report.skipped;
    out->memory_bytes = catalog.MemoryBytes();
    out->full = report.catalog_full;
}
