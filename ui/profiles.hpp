#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

using Hash = std::array<std::uint8_t, 32>;

// PBKDF2-HMAC-SHA256, first block.
Hash hash_password(std::string_view password, std::string_view salt, int iterations);

// Profiles on this computer. Each one is a folder holding its own settings and circuits.
// The password keeps profiles apart inside the app. It does not encrypt the files.
class Profiles {
public:
    static constexpr int max_name = 20;
    static constexpr int min_password = 4;

    void open(std::filesystem::path root);  // also restores the last login
    bool any() const;
    bool signed_in() const { return !name_.empty(); }
    const std::string& name() const { return name_; }
    std::filesystem::path dir() const;  // empty when logged out

    // Both return a message to show, or an empty string on success.
    std::string log_in(const std::string& name, const std::string& password);
    std::string sign_up(const std::string& name, const std::string& password);
    void log_out();

private:
    void remember() const;

    std::filesystem::path root_;
    std::string name_, id_;
};
