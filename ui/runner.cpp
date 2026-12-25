#include "runner.hpp"

#include "runner_bridge.hpp"
#include "qsim/json_io.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <mutex>
#include <optional>
#include <random>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

#include <nlohmann/json.hpp>

namespace fs = std::filesystem;
using nlohmann::json;
using namespace std::chrono_literals;

namespace {
constexpr auto run_limit = 60s, install_limit = 1200s;
constexpr std::uintmax_t output_limit = 20'000'000;

struct Stopped : std::runtime_error {
    using std::runtime_error::runtime_error;
};

std::string read(const fs::path& file, std::size_t most = 1'000'000) {
    std::ifstream in(file, std::ios::binary);
    std::string out(most, '\0');
    in.read(out.data(), static_cast<std::streamsize>(most));
    out.resize(static_cast<std::size_t>(in.gcount()));
    return out;
}

struct Folder {
    fs::path path;
    Folder() {
        std::random_device random;
        path = fs::temp_directory_path() / ("qforge-" + std::to_string(random()) + std::to_string(random()));
        fs::create_directory(path);
        std::error_code ignored;
        fs::permissions(path, fs::perms::owner_all, ignored);
    }
    ~Folder() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
    Folder(const Folder&) = delete;
    Folder& operator=(const Folder&) = delete;
};

// Runs a program without a shell and returns its exit code. `alive` is asked now and then and throws to end it.
#ifdef _WIN32
int execute(const std::vector<std::string>& command, const fs::path& folder, const std::function<void()>& alive) {
    std::wstring line;
    for (const auto& part : command) {
        // Standard Windows quoting: backslashes double only in front of a quote.
        std::wstring quoted = L"\"";
        std::size_t slashes = 0;
        for (wchar_t c : fs::u8path(part).wstring()) {
            if (c == L'\\') {
                ++slashes;
                continue;
            }
            quoted.append(c == L'"' ? 2 * slashes + 1 : slashes, L'\\');
            slashes = 0;
            quoted += c;
        }
        quoted.append(2 * slashes, L'\\');
        line += (line.empty() ? L"" : L" ") + quoted + L"\"";
    }
    SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
    auto open = [&](const fs::path& file, DWORD access, DWORD mode) {
        return CreateFileW(file.c_str(), access, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, mode, 0, nullptr);
    };
    const HANDLE in = open("NUL", GENERIC_READ, OPEN_EXISTING), out = open(folder / "out", GENERIC_WRITE, CREATE_ALWAYS),
                 err = open(folder / "err", GENERIC_WRITE, CREATE_ALWAYS);
    STARTUPINFOW start{};
    start.cb = sizeof(start);
    start.dwFlags = STARTF_USESTDHANDLES;
    start.hStdInput = in;
    start.hStdOutput = out;
    start.hStdError = err;
    PROCESS_INFORMATION child{};
    // The job takes programs started by the code down with it.
    const HANDLE group = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit{};
    limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(group, JobObjectExtendedLimitInformation, &limit, sizeof(limit));
    const BOOL started = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED,
                                        nullptr, folder.c_str(), &start, &child);
    for (HANDLE h : {in, out, err}) CloseHandle(h);
    if (!started) {
        CloseHandle(group);
        return 127;
    }
    AssignProcessToJobObject(group, child.hProcess);
    ResumeThread(child.hThread);
    DWORD code = 1;
    try {
        while (WaitForSingleObject(child.hProcess, 30) == WAIT_TIMEOUT) alive();
        GetExitCodeProcess(child.hProcess, &code);
    } catch (...) {
        TerminateJobObject(group, 1);
        WaitForSingleObject(child.hProcess, 5000);
        for (HANDLE h : {child.hThread, child.hProcess, group}) CloseHandle(h);
        throw;
    }
    for (HANDLE h : {child.hThread, child.hProcess, group}) CloseHandle(h);
    return static_cast<int>(code);
}
#else
int execute(const std::vector<std::string>& command, const fs::path& folder, const std::function<void()>& alive) {
    std::vector<char*> args;
    for (const auto& part : command) args.push_back(const_cast<char*>(part.c_str()));
    args.push_back(nullptr);
    const std::string out = (folder / "out").string(), err = (folder / "err").string();
    posix_spawn_file_actions_t files;
    posix_spawn_file_actions_init(&files);
    posix_spawn_file_actions_addopen(&files, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&files, 1, out.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    posix_spawn_file_actions_addopen(&files, 2, err.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    // Its own group, so programs started by the code end with it. The app ignores SIGPIPE, Python shouldn't.
    posix_spawnattr_t options;
    posix_spawnattr_init(&options);
    sigset_t defaults;
    sigemptyset(&defaults);
    sigaddset(&defaults, SIGPIPE);
    posix_spawnattr_setsigdefault(&options, &defaults);
    posix_spawnattr_setpgroup(&options, 0);
    posix_spawnattr_setflags(&options, POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSIGDEF);
    pid_t child = 0;
    const int failed = posix_spawn(&child, args[0], &files, &options, args.data(), environ);
    posix_spawn_file_actions_destroy(&files);
    posix_spawnattr_destroy(&options);
    if (failed) return 127;
    int status = 0;
    try {
        for (;;) {
            const pid_t ended = waitpid(child, &status, WNOHANG);
            if (ended == child) break;
            if (ended < 0 && errno != EINTR) return 1;
            alive();
            std::this_thread::sleep_for(15ms);
        }
    } catch (...) {
        kill(-child, SIGKILL);
        waitpid(child, &status, 0);
        throw;
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}
#endif

std::function<void()> guard(const runner::Job& job, const fs::path& folder, std::chrono::seconds limit) {
    const auto end = std::chrono::steady_clock::now() + limit;
    return [&job, folder, limit, end] {
        if (job.stop) throw Stopped("Stopped.");
        if (std::chrono::steady_clock::now() > end)
            throw Stopped("Stopped after " + std::to_string(limit.count()) + " seconds. Is there a loop that never ends?");
        std::error_code ignored;
        for (const char* name : {"out", "err"})
            if (const auto size = fs::file_size(folder / name, ignored); !ignored && size > output_limit)
                throw Stopped("Stopped because the code printed too much.");
    };
}

fs::path environment(const fs::path& home) {
#ifdef _WIN32
    return home / "Scripts" / "python.exe";
#else
    return home / "bin" / "python3";
#endif
}

std::string variable(const char* name) {
    const char* value = std::getenv(name);
    return value ? value : "";
}

// Apps opened from the desktop get a short PATH, so the usual places are searched too.
std::vector<std::string> interpreters(const fs::path& home, bool for_install) {
    std::vector<fs::path> found;
    auto add = [&](const fs::path& file) {
        std::error_code ignored;
        if (fs::exists(file, ignored) && std::find(found.begin(), found.end(), file) == found.end()) found.push_back(file);
    };
    if (!for_install) {
        add(environment(home));
        if (const auto active = variable("VIRTUAL_ENV"); !active.empty()) add(environment(active));
        if (const auto active = variable("CONDA_PREFIX"); !active.empty()) {
#ifdef _WIN32
            add(fs::path(active) / "python.exe");
#else
            add(environment(active));
#endif
        }
    }
    std::vector<fs::path> folders;
    std::istringstream path(variable("PATH"));
#ifdef _WIN32
    for (std::string part; std::getline(path, part, ';');)
        // The Store's placeholder opens a shop window instead of running Python.
        if (!part.empty() && part.find("WindowsApps") == std::string::npos) folders.push_back(part);
    std::error_code ignored;
    for (const auto& entry : fs::directory_iterator(fs::path(variable("LOCALAPPDATA")) / "Programs" / "Python", ignored))
        folders.push_back(entry.path());
    const fs::path user = variable("USERPROFILE");
    for (const char* name : {"miniconda3", "anaconda3", "miniforge3"}) folders.push_back(user / name);
    for (const auto& folder : folders) add(folder / "python.exe");
#else
    for (std::string part; std::getline(path, part, ':');)
        if (!part.empty()) folders.push_back(part);
    const fs::path user = variable("HOME");
    for (const char* name : {"/opt/homebrew/bin", "/usr/local/bin"}) folders.push_back(name);
    for (const char* name : {".local/bin", "miniconda3/bin", "anaconda3/bin", "miniforge3/bin", ".pyenv/shims"})
        folders.push_back(user / name);
    for (const char* name : {"3.13", "3.12", "3.14", "3.11"})
        folders.push_back(fs::path("/Library/Frameworks/Python.framework/Versions") / name / "bin");
    folders.push_back("/usr/bin");
#ifdef __APPLE__
    // Without Apple's developer tools this one is a stub that opens an installer window.
    if (!fs::exists("/Library/Developer/CommandLineTools/usr/bin/python3") && !fs::exists("/Applications/Xcode.app"))
        std::erase(folders, fs::path("/usr/bin"));
#endif
    // The newest Python often has no ready-made packages yet, so it comes last.
    for (const char* name : {"python3.13", "python3.12", "python3.11", "python3.14", "python3"})
        for (const auto& folder : folders) add(folder / name);
#endif
    std::vector<std::string> out;
    for (const auto& file : found) out.push_back(file.string());
    return out;
}

std::string module(qsim::Framework framework) { return framework == qsim::Framework::Qiskit ? "qiskit" : "pennylane"; }

bool has_library(const std::string& python, const runner::Job& job, const fs::path& folder) {
    // Really importing it also catches installs that are there but broken.
    const std::string test = "import " + module(job.framework);
    try {
        return execute({python, "-c", test}, folder, guard(job, folder, 40s)) == 0;
    } catch (const Stopped&) {
        if (job.stop) throw;
        return false;  // this Python hangs
    }
}

std::mutex known_lock;
std::map<std::string, std::string> known;  // library to interpreter

std::optional<std::string> find_python(const runner::Job& job, const fs::path& home, const fs::path& folder) {
    {
        std::lock_guard hold(known_lock);
        if (auto it = known.find(module(job.framework)); it != known.end() && fs::exists(it->second)) return it->second;
    }
    for (const auto& python : interpreters(home, false))
        if (has_library(python, job, folder)) {
            std::lock_guard hold(known_lock);
            return known[module(job.framework)] = python;
        }
    return {};
}

std::string last_line(const std::string& text) {
    std::istringstream in(text);
    std::string out;
    for (std::string line; std::getline(in, line);)
        if (line.find_first_not_of(" \t\r") != std::string::npos) out = line;
    return out;
}

void run_code(runner::Job& job, const std::string& code, std::string python, const fs::path& home) {
    const Folder folder;
    const std::string name = runner::library(job.framework);
    if (python.empty()) {
        const auto found = find_python(job, home, folder.path);
        if (!found) {
            job.missing = true;
            throw std::runtime_error(name + " isn't installed on this computer.");
        }
        python = *found;
    } else if (!fs::exists(python)) {
        throw std::runtime_error("The Python you chose isn't there anymore.");
    } else if (!has_library(python, job, folder.path)) {
        job.missing = true;
        throw std::runtime_error("The Python you chose doesn't have " + name + ".");
    }
    job.phase = runner::Phase::Running;
    const auto script = folder.path / "qforge_bridge.py", source = folder.path / "qforge_code.py",
               result = folder.path / "result.json";
    {
        std::ofstream out(script, std::ios::binary);
        for (const char* part : runner::bridge) out << part;
    }
    std::ofstream(source, std::ios::binary) << code;
    try {
        execute({python, "-X", "utf8", script.string(), module(job.framework), source.string(), result.string()},
                folder.path, guard(job, folder.path, run_limit));
    } catch (...) {
        job.output = read(folder.path / "out", 20'000);
        throw;
    }
    job.output = read(folder.path / "out", 20'000);
    const auto answer = json::parse(read(result, 8'000'000), nullptr, false);
    if (!answer.is_object()) {
        const auto reason = last_line(read(folder.path / "err"));
        throw std::runtime_error(reason.empty() ? "Python stopped before it finished." : reason);
    }
    if (answer.contains("error")) {
        job.line = answer.value("line", 0);
        job.packages = answer.value("packages", std::vector<std::string>{});
        throw std::runtime_error(answer["error"].get<std::string>());
    }
    job.circuit = qsim::packed(qsim::circuit_from_json(answer.at("circuit").dump()));
    job.version = answer.at("version").get<std::string>();
    job.note = answer.value("note", "");
    std::string others;
    for (const auto& other : answer.at("others")) others += (others.empty() ? "" : ", ") + other.get<std::string>();
    if (!others.empty()) job.note += (job.note.empty() ? "" : " ") + std::string("Showing ") + answer.at("name").get<std::string>() + ". Also in your code: " + others + ".";
}

void install_library(runner::Job& job, const fs::path& home, const std::vector<std::string>& packages) {
    const Folder folder;
    const auto alive = guard(job, folder.path, install_limit);
    const auto python = environment(home).string();
    if (!fs::exists(python)) {
        const std::string test = "import sys, venv, ensurepip; sys.exit(0 if sys.version_info >= (3, 11) else 3)";
        std::string base;
        for (const auto& candidate : interpreters(home, true))
            if (execute({candidate, "-c", test}, folder.path, alive) == 0) {
                base = candidate;
                break;
            }
        if (base.empty()) throw std::runtime_error("This needs Python 3.11 or newer. You can get it from python.org.");
        fs::create_directories(home.parent_path());
        if (execute({base, "-m", "venv", home.string()}, folder.path, alive) != 0)
            throw std::runtime_error("Couldn't set up Python: " + last_line(read(folder.path / "err")));
    }
    std::vector<std::string> command{python, "-m", "pip", "install", "--disable-pip-version-check", module(job.framework)};
    command.insert(command.end(), packages.begin(), packages.end());
    if (execute(command, folder.path, alive) != 0)
        throw std::runtime_error("The install failed. " + last_line(read(folder.path / "err")));
    std::lock_guard hold(known_lock);
    known[module(job.framework)] = python;
}

template <typename Work>
std::shared_ptr<runner::Job> start(qsim::Framework framework, bool install, Work work, std::vector<std::string> packages = {}) {
    auto job = std::make_shared<runner::Job>();
    job->framework = framework;
    job->install = install;
    job->packages = std::move(packages);
    if (install) job->phase = runner::Phase::Installing;
    std::thread([job, work = std::move(work)] {
        try {
            work(*job);
        } catch (const std::exception& problem) {
            job->error = problem.what();
        }
        job->done = true;
    }).detach();
    return job;
}
}  // namespace

namespace runner {
const char* library(qsim::Framework framework) {
    return framework == qsim::Framework::Qiskit ? "Qiskit" : "PennyLane";
}

std::shared_ptr<Job> run(const std::string& code, qsim::Framework framework, const std::string& python, const fs::path& home) {
    return start(framework, false, [=](Job& job) { run_code(job, code, python, home); });
}

std::shared_ptr<Job> install(qsim::Framework framework, const fs::path& home, const std::vector<std::string>& packages) {
    return start(framework, true, [=](Job& job) { install_library(job, home, packages); }, packages);
}
}  // namespace runner
