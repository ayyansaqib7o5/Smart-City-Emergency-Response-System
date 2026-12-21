#pragma once
// Cryptographic helpers backed by the Windows Cryptography API: Next
// Generation (CNG, bcrypt.dll) - a vetted, OS-provided implementation.
//
//  * randomBytes / randomToken : BCryptGenRandom (system CSPRNG)
//  * hashPassword              : PBKDF2-HMAC-SHA256 (BCryptDeriveKeyPBKDF2)
//                                with a random 16-byte salt per password.
//  Stored format:  pbkdf2_sha256$<iterations>$<salt-base64>$<hash-base64>
//
// No home-made cryptography is used.
#include <cstdint>
#include <string>
#include <vector>

namespace ercs::crypto {

constexpr std::uint32_t kDefaultIterations = 310000;  // OWASP guidance for PBKDF2-SHA256

std::vector<unsigned char> randomBytes(std::size_t count);
std::string randomToken(std::size_t bytes = 32);  // lowercase hex

std::string hashPassword(const std::string& password, std::uint32_t iterations = kDefaultIterations);
bool verifyPassword(const std::string& password, const std::string& stored);

bool constantTimeEquals(const std::string& a, const std::string& b);
std::string base64Encode(const std::vector<unsigned char>& data);
std::vector<unsigned char> base64Decode(const std::string& text, bool* ok = nullptr);

}  // namespace ercs::crypto
