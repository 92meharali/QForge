#include "profiles.hpp"

#include <bit>
#include <cctype>
#include <fstream>
#include <random>

#include <nlohmann/json.hpp>

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

constexpr int hash_rounds = 600000;

using State = std::array<std::uint32_t, 8>;

constexpr State initial{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};

constexpr std::uint32_t constants[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

void compress(State& state, const std::uint8_t* block) {
    std::uint32_t w[64];
    for (int i = 0; i < 16; ++i)
        w[i] = std::uint32_t(block[4 * i]) << 24 | std::uint32_t(block[4 * i + 1]) << 16 |
               std::uint32_t(block[4 * i + 2]) << 8 | block[4 * i + 3];
    for (int i = 16; i < 64; ++i) {
        const auto s0 = std::rotr(w[i - 15], 7) ^ std::rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        const auto s1 = std::rotr(w[i - 2], 17) ^ std::rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    auto [a, b, c, d, e, f, g, h] = state;
    for (int i = 0; i < 64; ++i) {
        const auto s1 = std::rotr(e, 6) ^ std::rotr(e, 11) ^ std::rotr(e, 25);
        const auto t1 = h + s1 + ((e & f) ^ (~e & g)) + constants[i] + w[i];
        const auto s0 = std::rotr(a, 2) ^ std::rotr(a, 13) ^ std::rotr(a, 22);
        const auto t2 = s0 + ((a & b) ^ (a & c) ^ (b & c));
        h = g, g = f, f = e, e = d + t1, d = c, c = b, b = a, a = t1 + t2;
    }
    const State add{a, b, c, d, e, f, g, h};
    for (int i = 0; i < 8; ++i) state[i] += add[i];
}

// Finishes SHA-256 from a state that has already consumed `before` bytes.
Hash digest(State state, std::string_view tail, std::uint64_t before = 0) {
    std::string data(tail);
    data += '\x80';
    while (data.size() % 64 != 56) data += '\0';
    const std::uint64_t bits = (before + tail.size()) * 8;
    for (int shift = 56; shift >= 0; shift -= 8) data += static_cast<char>(bits >> shift);
    for (std::size_t i = 0; i < data.size(); i += 64)
        compress(state, reinterpret_cast<const std::uint8_t*>(data.data()) + i);
    Hash out;
    for (int i = 0; i < 32; ++i) out[i] = static_cast<std::uint8_t>(state[i / 4] >> (24 - 8 * (i % 4)));
    return out;
}

std::string_view view(const Hash& hash) { return {reinterpret_cast<const char*>(hash.data()), hash.size()}; }

std::string hex(std::string_view bytes) {
    std::string out;
    for (unsigned char b : bytes) {
        out += "0123456789abcdef"[b >> 4];
        out += "0123456789abcdef"[b & 15];
    }
    return out;
}

// Folder name for a profile, empty when the name is not allowed. Upper and lower case count as the same.
std::string id_for(const std::string& name) {
    if (name.empty() || name.size() > Profiles::max_name) return {};
    std::string id;
    for (unsigned char c : name) {
        if (c < 128 && std::isalnum(c))
            id += static_cast<char>(std::tolower(c));
        else if (c == ' ' || c == '_' || c == '-')
            id += c == ' ' ? '_' : static_cast<char>(c);
        else
            return {};
    }
    return id;
}

json read(const fs::path& path) {
    std::ifstream in(path);
    return in ? json::parse(in, nullptr, false) : json{};
}

}  // namespace

Hash hash_password(std::string_view password, std::string_view salt, int iterations) {
    std::array<std::uint8_t, 64> key{};
    const Hash shortened = digest(initial, password);
    const std::string_view source = password.size() > key.size() ? view(shortened) : password;
    for (std::size_t i = 0; i < source.size(); ++i) key[i] = static_cast<std::uint8_t>(source[i]);

    State inner = initial, outer = initial;
    for (auto& b : key) b ^= 0x36;
    compress(inner, key.data());
    for (auto& b : key) b ^= 0x36 ^ 0x5c;
    compress(outer, key.data());
    auto mac = [&](std::string_view message) { return digest(outer, view(digest(inner, message, 64)), 64); };

    Hash u = mac(std::string(salt) + std::string("\0\0\0\1", 4)), out = u;
    // Every later message is one 32-byte hash, so the padded block can be reused.
    std::array<std::uint8_t, 64> block{};
    block[32] = 0x80;
    block[62] = 3;  // (64 + 32) * 8 = 768 bits
    auto round = [&](State state) {
        compress(state, block.data());
        for (int i = 0; i < 32; ++i) block[i] = static_cast<std::uint8_t>(state[i / 4] >> (24 - 8 * (i % 4)));
    };
    for (int i = 0; i < 32; ++i) block[i] = u[i];
    for (int n = 1; n < iterations; ++n) {
        round(inner);
        round(outer);
        for (int i = 0; i < 32; ++i) out[i] ^= block[i];
    }
    return out;
}

void Profiles::open(fs::path root) {
    root_ = std::move(root);
    name_.clear();
    id_.clear();
    const auto last = read(root_ / "last.json");
    if (!last.is_object() || !last.contains("name") || !last["name"].is_string()) return;
    const auto name = last["name"].get<std::string>();
    const auto id = id_for(name);
    if (id.empty() || !fs::exists(root_ / id / "profile.json")) return;
    name_ = name;
    id_ = id;
}

bool Profiles::any() const {
    std::error_code ignored;
    for (const auto& entry : fs::directory_iterator(root_, ignored))
        if (fs::exists(entry.path() / "profile.json", ignored)) return true;
    return false;
}

fs::path Profiles::dir() const { return signed_in() ? root_ / id_ : fs::path{}; }

void Profiles::remember() const { std::ofstream(root_ / "last.json") << json{{"name", name_}}.dump(); }

std::string Profiles::log_in(const std::string& name, const std::string& password) {
    const auto id = id_for(name);
    if (id.empty() || !fs::exists(root_ / id / "profile.json")) return "There is no profile with that name.";
    try {
        const auto saved = read(root_ / id / "profile.json");
        const auto hash =
            hash_password(password, saved.at("salt").get<std::string>(), saved.at("rounds").get<int>());
        if (hex(view(hash)) != saved.at("hash").get<std::string>()) return "Wrong password.";
        name_ = saved.at("name").get<std::string>();
    } catch (const json::exception&) {
        return "This profile's file is damaged.";
    }
    id_ = id;
    remember();
    return {};
}

std::string Profiles::sign_up(const std::string& name, const std::string& password) {
    const auto id = id_for(name);
    if (id.empty())
        return "Use up to " + std::to_string(max_name) + " letters, numbers, spaces, dashes or underscores.";
    if (static_cast<int>(password.size()) < min_password)
        return "Use at least " + std::to_string(min_password) + " characters for the password.";
    if (fs::exists(root_ / id)) return "That name is taken.";

    std::random_device random;
    std::string salt;
    for (int i = 0; i < 16; ++i) salt += static_cast<char>(random());
    salt = hex(salt);
    std::error_code error;
    fs::create_directories(root_ / id, error);
    std::ofstream out(root_ / id / "profile.json");
    out << json{{"name", name},
                {"salt", salt},
                {"rounds", hash_rounds},
                {"hash", hex(view(hash_password(password, salt, hash_rounds)))}}
               .dump(2);
    out.close();
    if (!out) return "Couldn't save the profile in " + root_.string() + ".";
    name_ = name;
    id_ = id;
    remember();
    return {};
}

void Profiles::log_out() {
    name_.clear();
    id_.clear();
    std::error_code ignored;
    fs::remove(root_ / "last.json", ignored);
}
