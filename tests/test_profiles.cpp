#include "profiles.hpp"

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace {

std::string hex(const Hash& hash) {
    std::string out;
    for (auto b : hash) {
        out += "0123456789abcdef"[b >> 4];
        out += "0123456789abcdef"[b & 15];
    }
    return out;
}

struct Folder {
    fs::path path = fs::temp_directory_path() / "qforge-profile-test";
    Folder() { fs::remove_all(path); }
    ~Folder() { fs::remove_all(path); }
};

}  // namespace

TEST_CASE("Password hash matches published PBKDF2 vectors", "[profiles]") {
    CHECK(hex(hash_password("password", "salt", 1)) ==
          "120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b");
    CHECK(hex(hash_password("password", "salt", 4096)) ==
          "c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a");
    CHECK(hex(hash_password("passwordPASSWORDpassword", "saltSALTsaltSALTsaltSALTsaltSALTsalt", 4096)) ==
          "348c89dbcbd32b2f32d814b8116e84cf2b17347ebc1800181c4e2a1fb8dd53e1");
}

TEST_CASE("Profiles sign up, log in and stay apart", "[profiles]") {
    const Folder folder;
    Profiles p;
    p.open(folder.path);
    CHECK_FALSE(p.any());
    CHECK_FALSE(p.signed_in());
    CHECK(p.dir().empty());

    CHECK_FALSE(p.sign_up("../evil", "secret").empty());
    CHECK_FALSE(p.sign_up("", "secret").empty());
    CHECK_FALSE(p.sign_up("Ana", "abc").empty());
    CHECK_FALSE(p.any());

    REQUIRE(p.sign_up("Ana B", "secret").empty());
    CHECK(p.any());
    CHECK(p.name() == "Ana B");
    const auto ana = p.dir();
    std::stringstream file;
    file << std::ifstream(ana / "profile.json").rdbuf();
    CHECK(file.str().find("secret") == std::string::npos);

    REQUIRE(p.sign_up("Ben", "secret").empty());
    CHECK(p.dir() != ana);
    CHECK_FALSE(p.sign_up("ana b", "another").empty());

    Profiles restarted;
    restarted.open(folder.path);
    CHECK(restarted.name() == "Ben");
    restarted.log_out();
    CHECK_FALSE(restarted.signed_in());
    restarted.open(folder.path);
    CHECK_FALSE(restarted.signed_in());

    CHECK_FALSE(restarted.log_in("Ana B", "wrong").empty());
    CHECK_FALSE(restarted.log_in("Nobody", "secret").empty());
    CHECK_FALSE(restarted.signed_in());
    CHECK(restarted.log_in("ANA B", "secret").empty());
    CHECK(restarted.name() == "Ana B");
    CHECK(restarted.dir() == ana);

    std::ofstream(ana / "profile.json") << "{";
    CHECK_FALSE(restarted.log_in("Ana B", "secret").empty());
}
