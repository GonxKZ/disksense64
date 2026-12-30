#ifdef _WIN32

#include "platform/util/trash.h"

#include "platform/util/paths.h"

#include <windows.h>
#include <knownfolders.h>
#include <propkey.h>
#include <shlguid.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <cstdio>
#include <memory>

namespace fs = std::filesystem;

namespace platform {

namespace {

// The folder that an item of the recycle bin was in, and when it was deleted. The headers have no name for the keys.
const PROPERTYKEY kOriginalFolder = {FMTID_Displaced, PID_DISPLACED_FROM};
const PROPERTYKEY kDeletionDate = {FMTID_Displaced, PID_DISPLACED_DATE};

// The shell only works in a thread that has called CoInitializeEx()
class Shell {
public:
    Shell()
        : m_result(::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)) {}
    ~Shell() {
        if (SUCCEEDED(m_result))
            ::CoUninitialize();
    }
    Shell(const Shell&) = delete;
    Shell& operator=(const Shell&) = delete;

private:
    HRESULT m_result; // if the thread was ready in another way, the shell works too
};

struct Release {
    void operator()(IUnknown* object) const { object->Release(); }
};
template <typename T> using Pointer = std::unique_ptr<T, Release>;

struct FreeText {
    void operator()(wchar_t* text) const { ::CoTaskMemFree(text); }
};
using Text = std::unique_ptr<wchar_t, FreeText>;

std::error_code to_error(HRESULT result) {
    if (SUCCEEDED(result))
        return {};
    const int code = HRESULT_FACILITY(result) == FACILITY_WIN32 ? HRESULT_CODE(result) : static_cast<int>(result);
    return {code, std::system_category()};
}

std::wstring name_of(IShellItem* item, SIGDN form) {
    wchar_t* name = nullptr;
    if (FAILED(item->GetDisplayName(form, &name)))
        return {};
    return Text(name).get();
}

// Windows tells it what it does with each file
class RecycleSink final : public IFileOperationProgressSink {
public:
    HRESULT result() const { return m_result; }
    const fs::path& recycled() const { return m_recycled; }

    // Without this, what does not fit in the recycle bin, or is in a disk that has none, would be deleted for good
    STDMETHODIMP PreDeleteItem(DWORD flags, IShellItem*) override {
        return (flags & TSF_DELETE_RECYCLE_IF_POSSIBLE) ? S_OK : E_ABORT;
    }
    STDMETHODIMP PostDeleteItem(DWORD, IShellItem*, HRESULT result, IShellItem* created) override {
        m_result = result;
        if (created)
            m_recycled = name_of(created, SIGDN_FILESYSPATH);
        return S_OK;
    }

    STDMETHODIMP QueryInterface(REFIID id, void** object) override {
        const bool known = id == __uuidof(IUnknown) || id == __uuidof(IFileOperationProgressSink);
        *object = known ? this : nullptr;
        return known ? S_OK : E_NOINTERFACE;
    }
    // It lives in the stack of recycle(), so nobody has to count who uses it
    STDMETHODIMP_(ULONG) AddRef() override { return 2; }
    STDMETHODIMP_(ULONG) Release() override { return 1; }

    STDMETHODIMP StartOperations() override { return S_OK; }
    STDMETHODIMP FinishOperations(HRESULT) override { return S_OK; }
    STDMETHODIMP PreRenameItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    STDMETHODIMP PostRenameItem(DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    STDMETHODIMP PreMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    STDMETHODIMP PostMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    STDMETHODIMP PreCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    STDMETHODIMP PostCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    STDMETHODIMP PreNewItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    STDMETHODIMP PostNewItem(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) override {
        return S_OK;
    }
    STDMETHODIMP UpdateProgress(UINT, UINT) override { return S_OK; }
    STDMETHODIMP ResetTimer() override { return S_OK; }
    STDMETHODIMP PauseTimer() override { return S_OK; }
    STDMETHODIMP ResumeTimer() override { return S_OK; }

private:
    HRESULT m_result = E_ABORT; // until Windows says that it has done it
    fs::path m_recycled;
};

} // namespace

std::error_code recycle(const Place& place, fs::path& trashed) {
    FileStatus status;
    if (const std::error_code error = place.look(status))
        return error;

    const Shell shell;
    IFileOperation* raw_operation = nullptr;
    HRESULT result = ::CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&raw_operation));
    if (FAILED(result))
        return to_error(result);
    const Pointer<IFileOperation> operation(raw_operation);
    IShellItem* raw_item = nullptr;
    result = ::SHCreateItemFromParsingName(place.path().c_str(), nullptr, IID_PPV_ARGS(&raw_item));
    if (FAILED(result))
        return to_error(result);
    const Pointer<IShellItem> item(raw_item);

    RecycleSink sink;
    result = operation->SetOperationFlags(FOF_ALLOWUNDO | FOF_NO_UI | FOFX_RECYCLEONDELETE | FOFX_EARLYFAILURE);
    if (SUCCEEDED(result))
        result = operation->DeleteItem(item.get(), &sink);
    if (SUCCEEDED(result))
        result = operation->PerformOperations();
    if (SUCCEEDED(result))
        result = sink.result();
    if (FAILED(result))
        return to_error(result);
    // It can also say that everything went well when it has skipped the file
    BOOL aborted = FALSE;
    if (FAILED(operation->GetAnyOperationsAborted(&aborted)) || aborted || !place.look(status))
        return std::make_error_code(std::errc::operation_canceled);
    trashed = sink.recycled();
    return {};
}

bool move_to_trash(const std::string& path, std::string* trashed_path) {
    Place place;
    fs::path trashed;
    if (Place::open(path_from_utf8(path), place) || recycle(place, trashed))
        return false;
    if (trashed_path)
        *trashed_path = path_to_utf8(trashed);
    return true;
}

static std::string date_of(IShellItem2* item) {
    FILETIME date;
    FILETIME local;
    SYSTEMTIME parts;
    if (FAILED(item->GetFileTime(kDeletionDate, &date)) || !::FileTimeToLocalFileTime(&date, &local) ||
        !::FileTimeToSystemTime(&local, &parts))
        return {};
    char text[32];
    std::snprintf(text, sizeof(text), "%04u-%02u-%02uT%02u:%02u:%02u", parts.wYear, parts.wMonth, parts.wDay,
                  parts.wHour, parts.wMinute, parts.wSecond);
    return text;
}

static TrashEntry entry_of(IShellItem* item) {
    TrashEntry entry;
    entry.trashed_path = path_to_utf8(name_of(item, SIGDN_FILESYSPATH));
    IShellItem2* raw_details = nullptr;
    if (FAILED(item->QueryInterface(IID_PPV_ARGS(&raw_details))))
        return entry;
    const Pointer<IShellItem2> details(raw_details);
    wchar_t* raw_folder = nullptr;
    wchar_t* raw_name = nullptr;
    const HRESULT has_folder = details->GetString(kOriginalFolder, &raw_folder);
    const HRESULT has_name = details->GetString(PKEY_ItemNameDisplay, &raw_name);
    const Text folder(raw_folder);
    const Text name(raw_name);
    if (SUCCEEDED(has_folder) && SUCCEEDED(has_name))
        entry.original_path = path_to_utf8(fs::path(folder.get()) / name.get());
    entry.deletion_date = date_of(details.get());
    return entry;
}

std::vector<TrashEntry> list_trash() {
    std::vector<TrashEntry> entries;
    const Shell shell;
    IShellItem* raw_bin = nullptr;
    if (FAILED(::SHGetKnownFolderItem(FOLDERID_RecycleBinFolder, KF_FLAG_DEFAULT, nullptr, IID_PPV_ARGS(&raw_bin))))
        return entries;
    const Pointer<IShellItem> bin(raw_bin);
    IEnumShellItems* raw_items = nullptr;
    if (FAILED(bin->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&raw_items))))
        return entries;
    const Pointer<IEnumShellItems> items(raw_items);
    IShellItem* raw_item = nullptr;
    while (items->Next(1, &raw_item, nullptr) == S_OK)
        entries.push_back(entry_of(Pointer<IShellItem>(raw_item).get()));
    return entries;
}

// $Recycle.Bin has the file as $Rxxxxxx.txt and its note as $Ixxxxxx.txt
fs::path trash_note(const fs::path& trashed) {
    std::wstring name = trashed.filename().wstring();
    if (name.size() < 2 || name[0] != L'$' || name[1] != L'R')
        return {};
    name[1] = L'I';
    return trashed.parent_path() / name;
}

bool is_in_trash(const Place& place) {
    for (const fs::path& part : place.path()) {
        if (::_wcsicmp(part.c_str(), L"$Recycle.Bin") == 0)
            return true;
    }
    return false;
}

} // namespace platform

#endif // _WIN32
