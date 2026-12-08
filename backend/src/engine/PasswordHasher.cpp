#include "engine/PasswordHasher.hpp"

#include <iomanip>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <sstream>
#include <vector>

namespace semesta::engine {

static std::string toHex(const unsigned char* data, size_t len) {
    std::ostringstream oss;
    for (size_t i = 0; i < len; ++i) {
        oss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(data[i]);
    }
    return oss.str();
}

std::string PasswordHasher::sha256Hex(const std::string& input) {
    unsigned char hash[EVP_MAX_MD_SIZE];
    unsigned int hashLen = 0;
    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr);
    EVP_DigestUpdate(ctx, input.data(), input.size());
    EVP_DigestFinal_ex(ctx, hash, &hashLen);
    EVP_MD_CTX_free(ctx);
    return toHex(hash, hashLen);
}

std::string PasswordHasher::hashPassword(const std::string& password) {
    unsigned char buf[16];
    RAND_bytes(buf, sizeof(buf));
    std::string salt = toHex(buf, sizeof(buf));
    std::string digest = sha256Hex(salt + ":" + password);
    return "sha256$" + salt + "$" + digest;
}

bool PasswordHasher::verifyPassword(const std::string& password, const std::string& storedHash) {
    if (storedHash.rfind("sha256$", 0) != 0) {
        return false;
    }
    size_t p1 = storedHash.find('$', 7);
    if (p1 == std::string::npos) return false;
    std::string salt = storedHash.substr(7, p1 - 7);
    std::string expected = storedHash.substr(p1 + 1);
    std::string actual = sha256Hex(salt + ":" + password);
    return actual == expected;
}

std::string PasswordHasher::generateSessionToken() {
    unsigned char buf[32];
    RAND_bytes(buf, sizeof(buf));
    return toHex(buf, sizeof(buf));
}

} // namespace semesta::engine

