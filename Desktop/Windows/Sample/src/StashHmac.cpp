#include "Sample.hpp"

#include <bcrypt.h>
#include <wincrypt.h>

#include <chrono>

namespace sample {

static std::string base64Encode(const std::vector<BYTE> &bytes) {
    DWORD size = 0;
    if (!CryptBinaryToStringA(bytes.data(), static_cast<DWORD>(bytes.size()), CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, nullptr, &size)) {
        return "";
    }
    std::string out(size, '\0');
    if (!CryptBinaryToStringA(bytes.data(), static_cast<DWORD>(bytes.size()), CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, &out[0], &size)) {
        return "";
    }
    out.resize(size);
    while (!out.empty() && out.back() == '\0') {
        out.pop_back();
    }
    return out;
}

// Decodes a trimmed, standard base64 secret with complete or missing '=' padding; a 4n+1 length
// never decodes and a complete group takes no padding. The same rule as the iOS sample's
// StashHmac.secretData and the Android sample's MainViewModel.isValidBase64, so a secret works on
// every sample or on none.
static bool decodeSecret(const std::string &secretB64, std::vector<BYTE> &out) {
    size_t first = secretB64.find_first_not_of(" \t\r\n");
    size_t last = secretB64.find_last_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return false;
    }
    std::string trimmed = secretB64.substr(first, last - first + 1);
    std::string unpadded = trimmed;
    while (!unpadded.empty() && unpadded.back() == '=') {
        unpadded.pop_back();
    }
    size_t padding = trimmed.size() - unpadded.size();
    size_t remainder = unpadded.size() % 4;
    bool alphabet = true;
    for (char c : unpadded) {
        alphabet = alphabet && ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '+' || c == '/');
    }
    if (unpadded.empty() || remainder == 1 || !alphabet || (padding != 0 && (remainder == 0 || remainder + padding != 4))) {
        return false;
    }
    std::string padded = unpadded + std::string((4 - remainder) % 4, '=');
    DWORD size = 0;
    if (!CryptStringToBinaryA(padded.c_str(), static_cast<DWORD>(padded.size()), CRYPT_STRING_BASE64, nullptr, &size, nullptr, nullptr)) {
        return false;
    }
    out.resize(size);
    return CryptStringToBinaryA(padded.c_str(), static_cast<DWORD>(padded.size()), CRYPT_STRING_BASE64, out.data(), &size, nullptr,
                                nullptr) != FALSE;
}

bool hmacSignature(const std::string &appId, const std::string &ingressSecretB64, const std::string &body, std::string &out) {
    std::vector<BYTE> key;
    if (!decodeSecret(ingressSecretB64, key) || key.empty()) {
        return false;
    }
    long long unixMillis = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    std::string message = std::to_string(unixMillis) + "." + body;

    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) != 0) {
        return false;
    }
    std::vector<BYTE> mac(32);
    BCRYPT_HASH_HANDLE hash = nullptr;
    bool ok = BCryptCreateHash(algorithm, &hash, nullptr, 0, key.data(), static_cast<ULONG>(key.size()), 0) == 0 &&
              BCryptHashData(hash, reinterpret_cast<PUCHAR>(&message[0]), static_cast<ULONG>(message.size()), 0) == 0 &&
              BCryptFinishHash(hash, mac.data(), static_cast<ULONG>(mac.size()), 0) == 0;
    if (hash != nullptr) {
        BCryptDestroyHash(hash);
    }
    BCryptCloseAlgorithmProvider(algorithm, 0);
    if (!ok) {
        return false;
    }
    out = "v1;" + appId + ";" + std::to_string(unixMillis) + ";" + base64Encode(mac);
    return true;
}

}  // namespace sample
