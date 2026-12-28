#include "cleanup.h"
#include <filesystem>
#include <chrono>
#include <algorithm>
#include <fstream>
#include "core/safety/safety.h"
#include "platform/util/trash.h"

// Small adapter for optional system trash usage
static bool platform_move_to_trash_adapter(const std::string& path, std::string* out) {
    return platform::move_to_trash(path, out);
}

using namespace std::chrono;

static bool has_extension_icase(const std::string& path, const std::vector<std::string>& exts) {
    if (exts.empty())
        return false;
    auto pos = path.find_last_of('.');
    if (pos == std::string::npos)
        return false;
    std::string ext = path.substr(pos);
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
    for (auto e : exts) {
        std::string le = e;
        std::transform(le.begin(), le.end(), le.begin(), [](unsigned char c) { return std::tolower(c); });
        if (ext == le)
            return true;
    }
    return false;
}

CleanupReport cleanup_analyze(const std::string& rootPath, const CleanupOptions& opts) {
    CleanupReport report;
    std::error_code ec;
    if (!std::filesystem::exists(rootPath, ec))
        return report;

    auto now = system_clock::now();
    auto ageLimit = opts.olderThanDays > 0 ? now - hours(24 * opts.olderThanDays) : system_clock::time_point::min();

    // First pass: files
    for (auto it = std::filesystem::recursive_directory_iterator(
             rootPath, std::filesystem::directory_options::skip_permission_denied, ec);
         it != std::filesystem::recursive_directory_iterator(); ++it) {
        if (ec) {
            ec.clear();
            continue;
        }
        const auto& entry = *it;
        if (entry.is_regular_file(ec)) {
            bool match = false;
            if (!opts.extensions.empty()) {
                match = has_extension_icase(entry.path().string(), opts.extensions);
            } else {
                match = has_extension_icase(entry.path().string(), {".tmp", ".log"});
            }
            if (!match)
                continue;

            if (opts.olderThanDays > 0) {
                auto ftime = entry.last_write_time(ec);
                if (!ec) {
                    // convert to system_clock
                    auto sctp = time_point_cast<system_clock::duration>(ftime - decltype(ftime)::clock::now() +
                                                                        system_clock::now());
                    if (sctp > ageLimit)
                        continue;
                }
            }

            uint64_t sz = 0;
            if (entry.file_size(ec) && !ec)
                sz = entry.file_size();
            report.candidates.push_back({entry.path().string(), sz, false});
            report.totalSize += sz;
        }
    }

    // Second pass: empty directories (post-order so children evaluated first)
    if (opts.removeEmptyDirs) {
        // Collect directories deepest first
        std::vector<std::filesystem::path> dirs;
        for (auto it = std::filesystem::recursive_directory_iterator(
                 rootPath, std::filesystem::directory_options::skip_permission_denied, ec);
             it != std::filesystem::recursive_directory_iterator(); ++it) {
            if (ec) {
                ec.clear();
                continue;
            }
            if (it->is_directory(ec))
                dirs.push_back(it->path());
        }
        std::sort(dirs.begin(), dirs.end(), [](auto& a, auto& b) { return a.native().size() > b.native().size(); });
        for (const auto& d : dirs) {
            std::error_code ec2;
            bool empty = std::filesystem::is_empty(d, ec2);
            if (!ec2 && empty) {
                report.candidates.push_back({d.string(), 0, true});
            }
        }
    }

    return report;
}

size_t cleanup_apply(const CleanupReport& report, const CleanupOptions& opts) {
    if (opts.simulateOnly)
        return 0;
    size_t affected = 0;
    std::error_code ec;

    // Enforce Safety Mode: prefer quarantine and avoid permanent deletions.
    bool safety_no_delete = !safety::deletion_allowed();
    std::string quarantine = opts.quarantineDir;
    bool useQuarantine = opts.useQuarantine || safety_no_delete || safety::prefer_quarantine();
    if (useQuarantine) {
        if (quarantine.empty() && !report.candidates.empty()) {
            // Default quarantine alongside first candidate's parent
            std::filesystem::path p(report.candidates.front().path);
            std::filesystem::path base = p.has_parent_path() ? p.parent_path() : std::filesystem::path(".");
            quarantine = (base / ".disksense_quarantine").string();
        }
        if (!quarantine.empty()) {
            std::filesystem::create_directories(quarantine, ec);
            ec.clear();
            // touch manifest
            std::ofstream manifest(std::filesystem::path(quarantine) / "manifest.txt", std::ios::app);
        }
    }

    // Files first
    for (const auto& c : report.candidates) {
        if (!c.isDirectory) {
            if (useQuarantine) {
                // Prefer system Trash when Safety is active; fall back to local quarantine dir
                std::string trashed;
                if (!quarantine.empty()) {
                    // local quarantine mode (manifest/undo)
                    std::filesystem::path src(c.path);
                    std::filesystem::path dst = std::filesystem::path(quarantine) / src.filename();
                    int suffix = 1;
                    while (std::filesystem::exists(dst, ec)) {
                        dst = std::filesystem::path(quarantine) /
                              (src.filename().string() + "." + std::to_string(suffix++));
                    }
                    ec.clear();
                    std::filesystem::rename(src, dst, ec);
                    if (ec) {
                        ec.clear();
                    } else {
                        ++affected;
                    }
                    std::ofstream manifest(std::filesystem::path(quarantine) / "manifest.txt", std::ios::app);
                    if (manifest.is_open()) {
                        manifest << dst.string() << "|" << src.string() << "\n";
                    }
                } else {
                    // try system trash
                    extern bool platform_move_to_trash_adapter(const std::string& path, std::string* out);
                    if (platform_move_to_trash_adapter(c.path, &trashed)) {
                        ++affected;
                    }
                }
            } else {
                // Permanent deletion only if allowed by Safety Mode
                if (!safety_no_delete) {
                    std::filesystem::remove(c.path, ec);
                    if (ec) {
                        ec.clear();
                    } else {
                        ++affected;
                    }
                }
            }
        }
    }
    // Then empty directories
    if (!safety_no_delete) {
        for (const auto& c : report.candidates) {
            if (c.isDirectory) {
                std::filesystem::remove(c.path, ec);
                if (ec) {
                    ec.clear();
                } else {
                    ++affected;
                }
            }
        }
    }
    return affected;
}

size_t cleanup_undo_quarantine(const std::string& quarantineDir) {
    size_t restored = 0;
    std::error_code ec;
    std::filesystem::path q = quarantineDir;
    std::ifstream manifest(q / "manifest.txt");
    if (!manifest.is_open())
        return 0;
    std::vector<std::pair<std::filesystem::path, std::filesystem::path>> moves;
    std::string line;
    while (std::getline(manifest, line)) {
        auto pos = line.find('|');
        if (pos == std::string::npos)
            continue;
        std::filesystem::path dst = line.substr(0, pos);
        std::filesystem::path src = line.substr(pos + 1);
        moves.emplace_back(dst, src);
    }
    manifest.close();
    for (const auto& pr : moves) {
        const auto& from = pr.first; // current in quarantine
        const auto& to = pr.second;  // original path
        std::filesystem::create_directories(to.parent_path(), ec);
        ec.clear();
        std::filesystem::rename(from, to, ec);
        if (!ec)
            ++restored;
        else
            ec.clear();
    }
    return restored;
}
