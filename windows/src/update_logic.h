// Pure helpers for `cronq update` (no Win32, unit-testable).
#pragma once

#include <string>

namespace cronq {
namespace update_logic {

// "v1.10.2" / "1.10.2" -> compares numerically, part by part. <0 if a<b, 0 equal, >0 if a>b.
// Text after the numbers (e.g. "-beta") is ignored.
int CompareVersions(const std::string& a, const std::string& b);

// Launcher archives must have the expected package name on the public release repository.
bool IsReleaseArchive(const std::string& url, bool portable);
bool HasReleaseDigest(const std::string& digest);
bool CanUsePublishedUrl(const std::string& expectedDigest, const std::string& publishedDigest);
bool IsNewerRelease(const std::string& localVersion, const std::string& installedRelease,
                    const std::string& remoteVersion, const std::string& remoteDigest);

// "tag_name" from GitHub's releases/latest JSON; empty if absent.
std::string TagName(const std::string& json);

// The lower-case SHA-256 hex for fileName from a SHA256SUMS.txt ("<hex>  <name>" lines); empty if absent.
std::string Sha256For(const std::string& sums, const std::string& fileName);

}  // namespace update_logic
}  // namespace cronq
