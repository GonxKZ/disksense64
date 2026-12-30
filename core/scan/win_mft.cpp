// Windows NTFS MFT/USN enumerator
#include "win_mft.h"

#ifdef _WIN32
#include <windows.h>
#include <winioctl.h>
#include <vector>
#include <string>
#include <unordered_map>
#include <memory>
#endif

namespace winfs {

#ifdef _WIN32

// Helpers -------------------------------------------------------------
static std::string to_utf8(const std::wstring& ws) { return std::string(ws.begin(), ws.end()); }

static std::wstring volume_to_device(const std::string& path) {
    // Accepts "C:", "C:\\folder" and returns "\\\\.\\C:"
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

struct Node {
    ULONGLONG frn = 0;
    ULONGLONG parent = 0;
    std::wstring name;
    DWORD attrs = 0;
};

static bool get_file_size_w(const std::wstring& path, ULONGLONG& sizeOut) {
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad))
        return false;
    ULARGE_INTEGER li;
    li.HighPart = fad.nFileSizeHigh;
    li.LowPart = fad.nFileSizeLow;
    sizeOut = li.QuadPart;
    return true;
}

// Enumerate full MFT via FSCTL_ENUM_USN_DATA and reconstruct paths using parent FRN
static bool enumerate_mft_impl(const std::string& volumePath, std::function<void(const ScanEvent&)> cb) {
    std::wstring dev = volume_to_device(volumePath);
    HANDLE hVol = CreateFileW(dev.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (hVol == INVALID_HANDLE_VALUE)
        return false;

    // Prepare enum data
    MFT_ENUM_DATA enumData{};
    enumData.StartFileReferenceNumber = 0;
    enumData.LowUsn = 0;
    enumData.HighUsn = MAXLONGLONG;

    const DWORD BUF_SIZE = 1024 * 1024; // 1MB buffer of USN records
    std::unique_ptr<BYTE[]> buffer(new BYTE[BUF_SIZE]);
    DWORD bytesRet = 0;

    std::unordered_map<ULONGLONG, Node> nodes;
    nodes.reserve(100000);

    while (DeviceIoControl(hVol, FSCTL_ENUM_USN_DATA, &enumData, sizeof(enumData), buffer.get(), BUF_SIZE, &bytesRet,
                           nullptr)) {
        // First 8 bytes are USN at start
        BYTE* ptr = buffer.get();
        USN* pUSN = reinterpret_cast<USN*>(ptr);
        (void)pUSN;
        ptr += sizeof(USN);
        BYTE* end = buffer.get() + bytesRet;
        while (ptr + sizeof(USN_RECORD) <= end) {
            auto rec = reinterpret_cast<USN_RECORD*>(ptr);
            if (rec->RecordLength == 0)
                break;
            Node n;
            n.frn = rec->FileReferenceNumber;
            n.parent = rec->ParentFileReferenceNumber;
            n.attrs = rec->FileAttributes;
            n.name.assign(rec->FileName, rec->FileName + rec->FileNameLength / sizeof(WCHAR));
            nodes[n.frn] = std::move(n);
            ptr += rec->RecordLength;
        }
        // Advance StartFileReferenceNumber to USN returned at start of buffer
        enumData.StartFileReferenceNumber = *reinterpret_cast<USN*>(buffer.get());
    }
    CloseHandle(hVol);

    if (nodes.empty())
        return false;

    // Drive root for full paths
    wchar_t drive = L'C';
    if (!volumePath.empty() && isalpha((unsigned char)volumePath[0]))
        drive = (wchar_t)toupper(volumePath[0]);
    std::wstring root;
    root.push_back(drive);
    root += L":\\";
    DWORD volume = 0;
    GetVolumeInformationW(root.c_str(), nullptr, 0, &volume, nullptr, nullptr, nullptr, 0);

    // Reconstruct path and emit files
    std::unordered_map<ULONGLONG, std::wstring> pathCache;
    pathCache.reserve(nodes.size());
    auto buildPath = [&](ULONGLONG frn) -> std::wstring {
        auto it = pathCache.find(frn);
        if (it != pathCache.end())
            return it->second;
        std::wstring parts;
        ULONGLONG cur = frn;
        int guard = 0; // guard to prevent infinite loops
        while (cur != 0 && guard++ < 1024) {
            auto nit = nodes.find(cur);
            if (nit == nodes.end())
                break;
            const Node& nd = nit->second;
            if (!parts.empty())
                parts = nd.name + L"\\" + parts;
            else
                parts = nd.name;
            if (nd.parent == cur)
                break; // root safety
            cur = nd.parent;
            if (nodes.find(cur) == nodes.end())
                break;
        }
        std::wstring full = root + parts;
        pathCache.emplace(frn, full);
        return full;
    };

    for (const auto& kv : nodes) {
        const Node& n = kv.second;
        if (n.attrs & FILE_ATTRIBUTE_DIRECTORY)
            continue; // emit only files
        std::wstring wfull = buildPath(n.frn);
        // file info
        ULONGLONG fsize = 0;
        get_file_size_w(wfull, fsize);
        FileEntry entry;
        entry.volumeId = volume;
        entry.fileId = (FileId)n.frn;
        entry.pathId = 0;
        entry.fullPath = to_utf8(wfull);
        entry.sizeLogical = (uint64_t)fsize;
        entry.sizeOnDisk = entry.sizeLogical;
        ScanEvent ev(ScanEventType::FileAdded, entry);
        cb(ev);
    }
    return true;
}

#endif // _WIN32

bool enumerate_mft(const std::string& volumePath, std::function<void(const ScanEvent&)> cb) {
#ifdef _WIN32
    return enumerate_mft_impl(volumePath, cb);
#else
    (void)volumePath;
    (void)cb;
    return false;
#endif
}

} // namespace winfs
