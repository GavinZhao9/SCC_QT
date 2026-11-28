#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <knownfolders.h>
#include <shellapi.h>
#include <shlobj.h>

#include <cwchar>
#include <cwctype>
#include <string>
#include <vector>

namespace {

constexpr wchar_t kManifestName[] = L"MANIFEST";
constexpr wchar_t kMarkerName[] = L".ready";

struct PayloadEntry
{
    std::wstring resourceName;
    std::wstring relativePath;
    unsigned long long size = 0;
};

struct ResourceBytes
{
    const BYTE* data = nullptr;
    DWORD size = 0;
};

void showError(const std::wstring& message)
{
    MessageBoxW(nullptr, message.c_str(), L"NSCC 启动失败", MB_OK | MB_ICONERROR);
}

std::wstring utf8ToWide(const std::string& text)
{
    if (text.empty())
        return {};
    const int length =
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
                            static_cast<int>(text.size()), nullptr, 0);
    if (length <= 0)
        return {};
    std::wstring result(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
                        static_cast<int>(text.size()), result.data(), length);
    return result;
}

bool loadResource(const wchar_t* name, ResourceBytes* result)
{
    const HRSRC resource = FindResourceW(nullptr, name, RT_RCDATA);
    if (resource == nullptr)
        return false;
    const HGLOBAL loaded = LoadResource(nullptr, resource);
    if (loaded == nullptr)
        return false;
    result->data = static_cast<const BYTE*>(LockResource(loaded));
    result->size = SizeofResource(nullptr, resource);
    return result->data != nullptr && result->size > 0;
}

std::vector<std::string> splitLines(const std::string& text)
{
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= text.size()) {
        const size_t end = text.find('\n', start);
        std::string line =
            text.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (!line.empty())
            lines.push_back(std::move(line));
        if (end == std::string::npos)
            break;
        start = end + 1;
    }
    return lines;
}

std::vector<std::wstring> split(const std::wstring& text, wchar_t delimiter)
{
    std::vector<std::wstring> parts;
    size_t start = 0;
    while (start <= text.size()) {
        const size_t end = text.find(delimiter, start);
        parts.push_back(text.substr(start, end == std::wstring::npos ? std::wstring::npos
                                                                    : end - start));
        if (end == std::wstring::npos)
            break;
        start = end + 1;
    }
    return parts;
}

bool isSafeRelativePath(const std::wstring& path)
{
    if (path.empty() || path.front() == L'\\' || path.front() == L'/'
        || path.find(L':') != std::wstring::npos)
        return false;
    for (const std::wstring& part : split(path, L'\\')) {
        if (part.empty() || part == L"." || part == L"..")
            return false;
    }
    return true;
}

std::wstring joinPath(const std::wstring& left, const std::wstring& right)
{
    if (left.empty())
        return right;
    wchar_t last = left.back();
    return left + (last == L'\\' || last == L'/' ? L"" : L"\\") + right;
}

bool ensureDirectory(const std::wstring& path)
{
    const int result = SHCreateDirectoryExW(nullptr, path.c_str(), nullptr);
    return result == ERROR_SUCCESS || result == ERROR_ALREADY_EXISTS
           || result == ERROR_FILE_EXISTS;
}

bool writeResourceFile(const PayloadEntry& entry, const std::wstring& destination,
                       std::wstring* error)
{
    ResourceBytes bytes;
    if (!loadResource(entry.resourceName.c_str(), &bytes)) {
        *error = L"嵌入资源缺失：" + entry.resourceName;
        return false;
    }

    const std::wstring temporary = destination + L".tmp";
    DeleteFileW(temporary.c_str());
    const HANDLE file =
        CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        *error = L"无法写入：" + destination;
        return false;
    }
    DWORD written = 0;
    const BOOL ok = WriteFile(file, bytes.data, bytes.size, &written, nullptr);
    CloseHandle(file);
    if (!ok || written != bytes.size) {
        DeleteFileW(temporary.c_str());
        *error = L"写入不完整：" + destination;
        return false;
    }
    if (!MoveFileExW(temporary.c_str(), destination.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(temporary.c_str());
        *error = L"无法完成文件更新：" + destination;
        return false;
    }
    return true;
}

std::wstring localAppDataPath()
{
    PWSTR path = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &path)))
        return {};
    std::wstring result(path != nullptr ? path : L"");
    CoTaskMemFree(path);
    return result;
}

std::wstring forwardedArguments()
{
    const wchar_t* cursor = GetCommandLineW();
    if (cursor == nullptr)
        return {};
    if (*cursor == L'"') {
        ++cursor;
        while (*cursor != L'\0' && *cursor != L'"')
            ++cursor;
        if (*cursor == L'"')
            ++cursor;
    } else {
        while (*cursor != L'\0' && !iswspace(*cursor))
            ++cursor;
    }
    while (iswspace(*cursor))
        ++cursor;
    return cursor;
}

bool fileMatchesSize(const std::wstring& path, unsigned long long expected)
{
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data))
        return false;
    const unsigned long long size =
        (static_cast<unsigned long long>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
    return size == expected;
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    ResourceBytes manifestResource;
    if (!loadResource(kManifestName, &manifestResource)) {
        showError(L"单文件包缺少内置清单，文件可能已损坏。");
        return 2;
    }

    const std::string manifestBytes(
        reinterpret_cast<const char*>(manifestResource.data), manifestResource.size);
    const std::vector<std::string> lines = splitLines(manifestBytes);
    if (lines.size() < 2 || lines.front() != "NSCC_SINGLE_FILE_V1") {
        showError(L"单文件包清单格式无效。");
        return 3;
    }

    const size_t runtimeSeparator = lines[1].find('|');
    if (runtimeSeparator == std::string::npos) {
        showError(L"单文件包缺少运行时标识。");
        return 4;
    }

    const std::wstring runtimeId =
        utf8ToWide(lines[1].substr(runtimeSeparator + 1));
    std::vector<PayloadEntry> entries;
    entries.reserve(lines.size() - 2);
    for (size_t i = 2; i < lines.size(); ++i) {
        const std::wstring line = utf8ToWide(lines[i]);
        const std::vector<std::wstring> fields = split(line, L'|');
        if (fields.size() != 3)
            continue;
        PayloadEntry entry;
        entry.resourceName = fields[0];
        entry.size = wcstoull(fields[1].c_str(), nullptr, 10);
        entry.relativePath = fields[2];
        for (wchar_t& ch : entry.relativePath) {
            if (ch == L'/')
                ch = L'\\';
        }
        if (entry.resourceName.empty() || !isSafeRelativePath(entry.relativePath))
            continue;
        entries.push_back(std::move(entry));
    }

    if (runtimeId.empty() || entries.empty()) {
        showError(L"单文件包中没有可启动的程序文件。");
        return 5;
    }

    const std::wstring appData = localAppDataPath();
    if (appData.empty()) {
        showError(L"无法定位当前用户的本地应用数据目录。");
        return 6;
    }

    const std::wstring runtimeRoot =
        joinPath(joinPath(joinPath(appData, L"NSCC"), L"Runtime"), runtimeId);
    const std::wstring marker = joinPath(runtimeRoot, kMarkerName);
    bool needsExtract = !ensureDirectory(runtimeRoot)
                        || GetFileAttributesW(marker.c_str()) == INVALID_FILE_ATTRIBUTES;
    if (!needsExtract) {
        for (const PayloadEntry& entry : entries) {
            if (!fileMatchesSize(joinPath(runtimeRoot, entry.relativePath), entry.size)) {
                needsExtract = true;
                break;
            }
        }
    }

    if (needsExtract) {
        DeleteFileW(marker.c_str());
        for (const PayloadEntry& entry : entries) {
            const std::wstring destination = joinPath(runtimeRoot, entry.relativePath);
            const size_t slash = destination.find_last_of(L'\\');
            if (slash != std::wstring::npos
                && !ensureDirectory(destination.substr(0, slash))) {
                showError(L"无法创建运行目录：" + destination.substr(0, slash));
                return 7;
            }
            std::wstring error;
            if (!writeResourceFile(entry, destination, &error)) {
                showError(error);
                return 8;
            }
        }
        const HANDLE ready =
            CreateFileW(marker.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                        FILE_ATTRIBUTE_HIDDEN, nullptr);
        if (ready != INVALID_HANDLE_VALUE)
            CloseHandle(ready);
    }

    const std::wstring executable = joinPath(runtimeRoot, L"NSCC.exe");
    if (GetFileAttributesW(executable.c_str()) == INVALID_FILE_ATTRIBUTES) {
        showError(L"解包后未找到 NSCC.exe。");
        return 9;
    }

    std::wstring commandLine = L"\"" + executable + L"\"";
    const std::wstring arguments = forwardedArguments();
    if (!arguments.empty())
        commandLine += L" " + arguments;

    const bool mcpMode = arguments.find(L"--mcp") != std::wstring::npos;
    HANDLE childInput = nullptr;
    HANDLE childOutput = nullptr;
    HANDLE childError = nullptr;
    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    std::vector<BYTE> attributeStorage;
    if (mcpMode) {
        const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
        const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
        const HANDLE error = GetStdHandle(STD_ERROR_HANDLE);
        DuplicateHandle(GetCurrentProcess(), input, GetCurrentProcess(), &childInput, 0,
                        TRUE, DUPLICATE_SAME_ACCESS);
        DuplicateHandle(GetCurrentProcess(), output, GetCurrentProcess(), &childOutput, 0,
                        TRUE, DUPLICATE_SAME_ACCESS);
        DuplicateHandle(GetCurrentProcess(), error, GetCurrentProcess(), &childError, 0,
                        TRUE, DUPLICATE_SAME_ACCESS);

        startup.StartupInfo.dwFlags |= STARTF_USESTDHANDLES;
        startup.StartupInfo.hStdInput = childInput;
        startup.StartupInfo.hStdOutput = childOutput;
        startup.StartupInfo.hStdError = childError;

        SIZE_T attributeSize = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &attributeSize);
        attributeStorage.resize(attributeSize);
        startup.lpAttributeList =
            reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attributeStorage.data());
        if (!InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0,
                                               &attributeSize)) {
            showError(L"无法初始化 MCP 标准输入输出转发。");
            return 11;
        }
        HANDLE handles[] = {childInput, childOutput, childError};
        if (!UpdateProcThreadAttribute(startup.lpAttributeList, 0,
                                       PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles,
                                       sizeof(handles), nullptr, nullptr)) {
            DeleteProcThreadAttributeList(startup.lpAttributeList);
            showError(L"无法配置 MCP 标准输入输出转发。");
            return 12;
        }
    }

    PROCESS_INFORMATION process{};
    std::vector<wchar_t> mutableCommand(commandLine.begin(), commandLine.end());
    mutableCommand.push_back(L'\0');
    const DWORD creationFlags =
        CREATE_UNICODE_ENVIRONMENT | (mcpMode ? EXTENDED_STARTUPINFO_PRESENT : 0);
    const BOOL created =
        CreateProcessW(executable.c_str(), mutableCommand.data(), nullptr, nullptr,
                       mcpMode ? TRUE : FALSE, creationFlags, nullptr, runtimeRoot.c_str(),
                       &startup.StartupInfo, &process);
    const DWORD creationError = GetLastError();
    if (mcpMode && startup.lpAttributeList != nullptr)
        DeleteProcThreadAttributeList(startup.lpAttributeList);
    for (HANDLE handle : {childInput, childOutput, childError}) {
        if (handle != nullptr)
            CloseHandle(handle);
    }
    if (!created) {
        showError(L"无法启动 NSCC.exe。错误代码：" + std::to_wstring(creationError));
        return 10;
    }

    CloseHandle(process.hThread);
    if (mcpMode) {
        WaitForSingleObject(process.hProcess, INFINITE);
        DWORD exitCode = 0;
        GetExitCodeProcess(process.hProcess, &exitCode);
        CloseHandle(process.hProcess);
        return static_cast<int>(exitCode);
    }
    CloseHandle(process.hProcess);
    return 0;
}
