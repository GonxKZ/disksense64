#include "monitor.h"
#include <chrono>
#include <iostream>
#include <vector>
#include <filesystem>
#include "libs/utils/utils.h"

FsMonitor::FsMonitor()
    : m_running(false) {}
FsMonitor::~FsMonitor() { stop(); }

bool FsMonitor::start(const std::string& rootPath, std::function<void(const ScanEvent&)> onEvent) {
    if (m_running.exchange(true))
        return false;
    m_root = rootPath;
    m_cb = std::move(onEvent);
    m_thread = std::thread(&FsMonitor::run, this);
    return true;
}

void FsMonitor::stop() {
    if (!m_running.exchange(false))
        return;
    if (m_thread.joinable())
        m_thread.join();
}

#if defined(_WIN32)
#include <windows.h>
#include <winioctl.h>
#ifdef __MINGW32__
// MinGW-w64 13 only has the first version of this structure, and gives it no number
using READ_USN_JOURNAL_DATA_V0 = READ_USN_JOURNAL_DATA;
#endif
static std::string to_utf8(const std::wstring& ws) { return std::string(ws.begin(), ws.end()); }
static std::wstring volume_to_device(const std::string& path) {
    wchar_t drive = L'C';
    if (!path.empty()) {
        char c = (char)toupper(path[0]);
        if (c >= 'A' && c <= 'Z')
            drive = (wchar_t)c;
    }
    std::wstring dev = L"\\\\.\\";
    dev.push_back(drive);
    dev.push_back(L':');
    return dev;
}
#endif

#if defined(__linux__)
#include <sys/inotify.h>
#include <unistd.h>
#include <unordered_map>
#endif

void FsMonitor::run() {
#if defined(_WIN32)
    // USN incremental monitor: open volume and read journal changes continuously
    std::wstring dev = volume_to_device(m_root);
    HANDLE hVol = CreateFileW(dev.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (hVol == INVALID_HANDLE_VALUE) {
        m_running = false;
        return;
    }

    DWORD br = 0;
    USN_JOURNAL_DATA jdata{};
    if (!DeviceIoControl(hVol, FSCTL_QUERY_USN_JOURNAL, NULL, 0, &jdata, sizeof(jdata), &br, NULL)) {
        CloseHandle(hVol);
        m_running = false;
        return;
    }
    READ_USN_JOURNAL_DATA_V0 readData{};
    readData.StartUsn = jdata.NextUsn; // start from current tail
    readData.ReasonMask = 0xFFFFFFFF;
    readData.ReturnOnlyOnClose = FALSE;
    readData.Timeout = 0;
    readData.BytesToWaitFor = 0;
    readData.UsnJournalID = jdata.UsnJournalID;

    const DWORD BUF = 1024 * 1024;
    std::vector<BYTE> buf(BUF);
    while (m_running.load()) {
        DWORD out = 0;
        BOOL ok =
            DeviceIoControl(hVol, FSCTL_READ_USN_JOURNAL, &readData, sizeof(readData), buf.data(), BUF, &out, NULL);
        if (!ok) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }
        BYTE* p = buf.data();
        USN* pUSN = reinterpret_cast<USN*>(p);
        USN next = *pUSN;
        p += sizeof(USN);
        BYTE* end = buf.data() + out;
        while (p + sizeof(USN_RECORD) <= end) {
            auto rec = reinterpret_cast<USN_RECORD*>(p);
            if (rec->RecordLength == 0)
                break;
            // Build a basic event for files (skip dirs)
            if (!(rec->FileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                std::wstring name(rec->FileName, rec->FileName + rec->FileNameLength / sizeof(WCHAR));
                // We don't have absolute path cheaply; emit name only or derive later (optional: cache FRN->path)
                FileEntry fe;
                fe.volumeId = 1;
                fe.fileId = (FileId)rec->FileReferenceNumber;
                fe.fullPath = to_utf8(name);
                fe.sizeLogical = 0;
                fe.sizeOnDisk = 0;
                if (rec->Reason & (USN_REASON_FILE_CREATE | USN_REASON_RENAME_NEW_NAME)) {
                    if (m_cb)
                        m_cb(ScanEvent(ScanEventType::FileAdded, fe));
                }
                if (rec->Reason & (USN_REASON_FILE_DELETE | USN_REASON_RENAME_OLD_NAME)) {
                    if (m_cb)
                        m_cb(ScanEvent(ScanEventType::FileRemoved, fe));
                }
            }
            p += rec->RecordLength;
        }
        readData.StartUsn = next; // advance
    }
    CloseHandle(hVol);
#elif defined(__linux__)
#include <sys/inotify.h>
#include <unistd.h>
#include <unordered_map>
    // inotify recursive watcher: add watches per directory under root and emit add/remove
    int fd = inotify_init1(IN_NONBLOCK);
    if (fd < 0) {
        m_running = false;
        return;
    }
    // Map wd -> path
    std::unordered_map<int, std::string> wdmap;
    auto add_watch = [&](const std::string& p) {
        int wd = inotify_add_watch(fd, p.c_str(), IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO);
        if (wd >= 0)
            wdmap[wd] = p;
    };
    try {
        add_watch(m_root);
        for (auto it = std::filesystem::recursive_directory_iterator(m_root);
             it != std::filesystem::recursive_directory_iterator(); ++it) {
            std::error_code ec;
            if (it->is_directory(ec))
                add_watch(it->path().string());
        }
    } catch (const std::exception& e) {
        std::cerr << "Warning: Could not watch everything in " << StringUtils::printable(m_root + ": " + e.what())
                  << std::endl;
    }
    std::vector<char> buf(64 * 1024);
    while (m_running.load()) {
        const ssize_t n = read(fd, buf.data(), buf.size());
        if (n <= 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }
        size_t i = 0;
        while (i < static_cast<size_t>(n)) {
            struct inotify_event* ev = (struct inotify_event*)(buf.data() + i);
            auto it = wdmap.find(ev->wd);
            std::string dir = (it != wdmap.end() ? it->second : m_root);
            std::string name = ev->len ? std::string(ev->name) : std::string();
            std::string full = dir + (dir.back() == '/' ? "" : "/") + name;
            // Newly created directory → add watch
            if (ev->mask & IN_ISDIR) {
                if (ev->mask & (IN_CREATE | IN_MOVED_TO)) {
                    add_watch(full);
                }
            } else {
                if (ev->mask & (IN_CREATE | IN_MOVED_TO)) {
                    FileEntry fe;
                    fe.volumeId = 1;
                    fe.fileId = 0;
                    fe.fullPath = full;
                    fe.sizeLogical = 0;
                    fe.sizeOnDisk = 0;
                    if (m_cb)
                        m_cb(ScanEvent(ScanEventType::FileAdded, fe));
                }
                if (ev->mask & (IN_DELETE | IN_MOVED_FROM)) {
                    FileEntry fe;
                    fe.volumeId = 1;
                    fe.fileId = 0;
                    fe.fullPath = full;
                    fe.sizeLogical = 0;
                    fe.sizeOnDisk = 0;
                    if (m_cb)
                        m_cb(ScanEvent(ScanEventType::FileRemoved, fe));
                }
            }
            i += sizeof(struct inotify_event) + ev->len;
        }
    }
    close(fd);
#else
    // Stub for unsupported platforms
    while (m_running.load())
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
#endif
}
