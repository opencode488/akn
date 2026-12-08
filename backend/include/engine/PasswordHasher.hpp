#pragma once

#include <string>

namespace semesta::engine {

class PasswordHasher {
public:
    // Hash password dengan salt acak: format "sha256$<salt>$<hex>"
    static std::string hashPassword(const std::string& password);
    static bool verifyPassword(const std::string& password, const std::string& storedHash);
    static std::string generateSessionToken();
    static std::string sha256Hex(const std::string& input);
};

} // namespace semesta::engine

