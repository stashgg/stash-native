#include "Sample.hpp"

#include <shlobj.h>
#include <wincrypt.h>

#include <filesystem>
#include <fstream>
#include <vector>

namespace sample {

static std::filesystem::path vaultPath() {
    wchar_t folder[MAX_PATH] = {};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, folder))) {
        return {};
    }
    return std::filesystem::path(folder) / L"Stash" / L"NativeSample" / L"instances.dat";
}

bool loadSampleState(std::string &text) {
    const auto path = vaultPath();
    if (path.empty()) return false;
    std::error_code error;
    if (!std::filesystem::exists(path, error)) return !error;
    const auto size = std::filesystem::file_size(path, error);
    if (error || size == 0 || size > 2 * 1024 * 1024) return false;
    std::ifstream input(path, std::ios::binary);
    std::vector<char> bytes(static_cast<size_t>(size));
    if (!input.read(bytes.data(), static_cast<std::streamsize>(bytes.size()))) return false;
    DATA_BLOB encrypted = {static_cast<DWORD>(bytes.size()), reinterpret_cast<BYTE *>(bytes.data())};
    DATA_BLOB plain = {};
    if (!CryptUnprotectData(&encrypted, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &plain)) return false;
    bool valid = plain.cbData <= 1024 * 1024;
    if (valid) text.assign(reinterpret_cast<const char *>(plain.pbData), plain.cbData);
    SecureZeroMemory(plain.pbData, plain.cbData);
    LocalFree(plain.pbData);
    return valid;
}

bool saveSampleState(const std::string &text) {
    if (text.size() > 1024 * 1024) return false;
    const auto path = vaultPath();
    if (path.empty()) return false;
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    if (error) return false;
    DATA_BLOB plain = {static_cast<DWORD>(text.size()), reinterpret_cast<BYTE *>(const_cast<char *>(text.data()))};
    DATA_BLOB encrypted = {};
    if (!CryptProtectData(&plain, L"Stash Native sample instances", nullptr, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &encrypted)) return false;
    auto temporary = path;
    temporary += L".tmp";
    std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
    output.write(reinterpret_cast<const char *>(encrypted.pbData), encrypted.cbData);
    output.close();
    LocalFree(encrypted.pbData);
    if (!output || !MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::filesystem::remove(temporary, error);
        return false;
    }
    return true;
}

}  // namespace sample
