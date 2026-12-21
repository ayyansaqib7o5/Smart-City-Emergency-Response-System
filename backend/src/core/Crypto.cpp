#include "core/Crypto.hpp"

#include <stdexcept>

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#else
#error "This project uses the Windows CNG API (bcrypt) for password hashing and secure randomness."
#endif

#ifndef NT_SUCCESS
#define NT_SUCCESS(status) (((NTSTATUS)(status)) >= 0)
#endif

namespace ercs::crypto {

std::vector<unsigned char> randomBytes(std::size_t count) {
    std::vector<unsigned char> out(count);
    if (count == 0) return out;
    NTSTATUS st = BCryptGenRandom(nullptr, out.data(), static_cast<ULONG>(count), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (!NT_SUCCESS(st)) throw std::runtime_error("Secure random number generator failed");
    return out;
}

std::string randomToken(std::size_t bytes) {
    static const char* hex = "0123456789abcdef";
    auto raw = randomBytes(bytes);
    std::string out;
    out.reserve(bytes * 2);
    for (unsigned char b : raw) {
        out.push_back(hex[b >> 4]);
        out.push_back(hex[b & 0x0F]);
    }
    return out;
}

static std::vector<unsigned char> pbkdf2(const std::string& password, const std::vector<unsigned char>& salt,
                                         std::uint32_t iterations, std::size_t length) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    NTSTATUS st = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG);
    if (!NT_SUCCESS(st)) throw std::runtime_error("Unable to open SHA-256 provider");
    std::vector<unsigned char> key(length);
    st = BCryptDeriveKeyPBKDF2(alg,
                               reinterpret_cast<PUCHAR>(const_cast<char*>(password.data())),
                               static_cast<ULONG>(password.size()),
                               const_cast<PUCHAR>(salt.data()), static_cast<ULONG>(salt.size()),
                               iterations, key.data(), static_cast<ULONG>(key.size()), 0);
    BCryptCloseAlgorithmProvider(alg, 0);
    if (!NT_SUCCESS(st)) throw std::runtime_error("PBKDF2 key derivation failed");
    return key;
}

std::string hashPassword(const std::string& password, std::uint32_t iterations) {
    if (iterations < 1000) iterations = 1000;
    auto salt = randomBytes(16);
    auto hash = pbkdf2(password, salt, iterations, 32);
    return "pbkdf2_sha256$" + std::to_string(iterations) + "$" + base64Encode(salt) + "$" + base64Encode(hash);
}

bool verifyPassword(const std::string& password, const std::string& stored) {
    // Parse pbkdf2_sha256$iter$salt$hash
    std::vector<std::string> parts;
    std::size_t start = 0;
    for (std::size_t i = 0; i <= stored.size(); ++i) {
        if (i == stored.size() || stored[i] == '$') {
            parts.push_back(stored.substr(start, i - start));
            start = i + 1;
        }
    }
    if (parts.size() != 4 || parts[0] != "pbkdf2_sha256") return false;
    std::uint32_t iterations = 0;
    try {
        unsigned long v = std::stoul(parts[1]);
        if (v < 1000 || v > 10000000) return false;
        iterations = static_cast<std::uint32_t>(v);
    } catch (...) {
        return false;
    }
    bool okSalt = false, okHash = false;
    auto salt = base64Decode(parts[2], &okSalt);
    auto expected = base64Decode(parts[3], &okHash);
    if (!okSalt || !okHash || salt.empty() || expected.empty()) return false;
    auto actual = pbkdf2(password, salt, iterations, expected.size());
    return constantTimeEquals(std::string(actual.begin(), actual.end()),
                              std::string(expected.begin(), expected.end()));
}

bool constantTimeEquals(const std::string& a, const std::string& b) {
    // Compares every byte regardless of where the first difference is.
    unsigned char diff = static_cast<unsigned char>(a.size() != b.size());
    std::size_t n = a.size() < b.size() ? a.size() : b.size();
    for (std::size_t i = 0; i < n; ++i) diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    return diff == 0;
}

static const char* kB64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string base64Encode(const std::vector<unsigned char>& data) {
    std::string out;
    out.reserve((data.size() + 2) / 3 * 4);
    std::size_t i = 0;
    for (; i + 2 < data.size(); i += 3) {
        unsigned v = (data[i] << 16) | (data[i + 1] << 8) | data[i + 2];
        out += kB64[(v >> 18) & 63];
        out += kB64[(v >> 12) & 63];
        out += kB64[(v >> 6) & 63];
        out += kB64[v & 63];
    }
    if (i < data.size()) {
        unsigned v = data[i] << 16;
        if (i + 1 < data.size()) v |= data[i + 1] << 8;
        out += kB64[(v >> 18) & 63];
        out += kB64[(v >> 12) & 63];
        out += (i + 1 < data.size()) ? kB64[(v >> 6) & 63] : '=';
        out += '=';
    }
    return out;
}

std::vector<unsigned char> base64Decode(const std::string& text, bool* ok) {
    auto val = [](char c) -> int {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '+') return 62;
        if (c == '/') return 63;
        return -1;
    };
    std::vector<unsigned char> out;
    if (ok) *ok = false;
    if (text.size() % 4 != 0) return out;
    for (std::size_t i = 0; i < text.size(); i += 4) {
        int v[4];
        int pad = 0;
        for (int k = 0; k < 4; ++k) {
            char c = text[i + k];
            if (c == '=') {
                if (i + 4 != text.size() || k < 2) return {};
                v[k] = 0;
                ++pad;
            } else {
                if (pad) return {};
                v[k] = val(c);
                if (v[k] < 0) return {};
            }
        }
        unsigned triple = (v[0] << 18) | (v[1] << 12) | (v[2] << 6) | v[3];
        out.push_back(static_cast<unsigned char>((triple >> 16) & 0xFF));
        if (pad < 2) out.push_back(static_cast<unsigned char>((triple >> 8) & 0xFF));
        if (pad < 1) out.push_back(static_cast<unsigned char>(triple & 0xFF));
    }
    if (ok) *ok = true;
    return out;
}

}  // namespace ercs::crypto
