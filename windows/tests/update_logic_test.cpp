#include <cstdio>

#include "update_logic.h"

using namespace cronq::update_logic;
#define CHECK(x)                                        \
    do {                                                \
        if (!(x)) {                                     \
            std::printf("FAIL %d: %s\n", __LINE__, #x); \
            return 1;                                   \
        }                                               \
    } while (0)

int main() {
    CHECK(CompareVersions("v1.2.0", "1.1.1") > 0);
    CHECK(CompareVersions("1.1.1", "v1.1.1") == 0);
    CHECK(CompareVersions("1.1", "1.1.0") == 0);
    CHECK(CompareVersions("1.10.0", "1.9.9") > 0);  // numeric, not text
    CHECK(CompareVersions("1.2.0-beta", "1.2.0") == 0);
    CHECK(CompareVersions("0.9", "1.0") < 0);

    CHECK(TagName(R"({"url":"x","tag_name": "v1.2.0","name":"v1.2.0"})") == "v1.2.0");
    CHECK(TagName(R"({"message":"Not Found"})").empty());
    CHECK(TagName(R"({"tag_name":"v1;rm -rf"})").empty());  // only version-like tags

    const std::string sums =
        "0123456789ABCDEF0123456789abcdef0123456789abcdef0123456789abcdef  cronq-setup.exe\r\n"
        "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff  other.exe\n";
    CHECK(Sha256For(sums, "cronq-setup.exe") == "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
    CHECK(Sha256For(sums, "other.exe").size() == 64);
    CHECK(Sha256For(sums, "missing.exe").empty());
    CHECK(Sha256For("short  cronq-setup.exe", "cronq-setup.exe").empty());
    const std::string full = "https://github.com/rizz-architect/cronq-overlay/releases/download/v0.5/cronq-direct-win64.zip";
    CHECK(IsReleaseArchive(full, false));
    CHECK(IsReleaseArchive(full, true));
    CHECK(!IsReleaseArchive(full + ".backup", true));
    CHECK(!IsReleaseArchive("https://example.invalid/cronq-direct-win64.zip", false));
    const std::string digest = "sha256:" + std::string(64, 'a');
    const std::string changed = "sha256:" + std::string(64, 'b');
    CHECK(CanUsePublishedUrl(digest, digest));
    CHECK(!CanUsePublishedUrl(digest, changed));
    CHECK(!CanUsePublishedUrl("", ""));
    CHECK(!IsNewerRelease("1.2.3", "", "1.2.1", digest));
    CHECK(!IsNewerRelease("1.2.3", "1.2.1|" + changed, "v0.1", digest));
    CHECK(IsNewerRelease("1.2.3", "", "1.2.4", digest));
    CHECK(!IsNewerRelease("1.2.3", "1.2.4|" + digest, "v1.2.4", digest));
    CHECK(IsNewerRelease("1.2.3", "1.2.4|" + digest, "v1.2.4", changed));
    CHECK(!IsNewerRelease("1.2.3", "", "1.2.4", ""));
    CHECK(CompareVersions("0.1", "0.2") < 0);
    CHECK(CompareVersions("0.2", "0.9") < 0);
    CHECK(CompareVersions("0.9", "0.10") < 0);
    CHECK(CompareVersions("0.10", "0.9") > 0);
    CHECK(CompareVersions("0.10", "0.99") < 0);
    CHECK(CompareVersions("0.99", "1.0") < 0);
    CHECK(!IsNewerRelease("0.2", "1.2.4|" + digest, "v0.2", digest));
    CHECK(IsNewerRelease("0.2", "1.2.4|" + digest, "v0.3", digest));
    CHECK(IsNewerRelease("0.9", "0.9|" + digest, "v0.10", digest));
    CHECK(!IsNewerRelease("0.10", "0.10|" + digest, "v0.9", digest));
    CHECK(IsNewerRelease("0.10", "0.10|" + digest, "v0.99", digest));
    CHECK(IsNewerRelease("0.99", "0.99|" + digest, "v1.0", digest));
    CHECK(!IsNewerRelease("0.2", "", "0.1", digest));
    CHECK(CompareVersions("0.6.1", "0.6") > 0);
    CHECK(CompareVersions("0.7", "0.6.1") > 0);
    CHECK(IsNewerRelease("0.6", "0.6|" + digest, "v0.6.1", digest));
    std::puts("update_logic_test: all checks passed");
}
