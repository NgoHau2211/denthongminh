#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <signal.h>
#include <string>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>
#include <chrono>
#include <thread>

namespace fs = std::filesystem;

int main(int argc, char *argv[])
{
    char executablePath[4096]{};
    const ssize_t length =
        readlink("/proc/self/exe", executablePath, sizeof(executablePath) - 1);
    if (length < 0) {
        std::fprintf(stderr, "Cannot locate launcher: %s\n", std::strerror(errno));
        return 127;
    }
    executablePath[length] = '\0';

    const fs::path installDirectory = fs::path(executablePath).parent_path();
    const fs::path nativePiDashboard =
        "/home/pi/smartlight/build/smartlight-dashboard";
    // Qt Creator's cross-deploy can overwrite /usr/local/bin/smartlight-dashboard
    // with a binary linked against a newer Qt than the Pi runtime.  The native
    // Pi build is ABI-compatible with the installed Qt, so always prefer it.
    const fs::path dashboard = fs::exists(nativePiDashboard)
        ? nativePiDashboard
        : installDirectory / "smartlight-dashboard";
    const char *home = std::getenv("HOME");
    const fs::path dataDirectory = home != nullptr
        ? fs::path(home) / ".local/share/smartlight"
        : fs::path("/tmp/smartlight");

    std::error_code error;
    fs::create_directories(dataDirectory / "database", error);
    if (error) {
        std::fprintf(stderr, "Cannot create %s: %s\n",
                     dataDirectory.c_str(), error.message().c_str());
        return 127;
    }

    const auto seedFile = [&installDirectory, &dataDirectory](
                              const char *sourceName, const fs::path &destination,
                              bool overwrite) {
        std::error_code copyError;
        if (overwrite || !fs::exists(destination))
            fs::copy_file(installDirectory / sourceName, destination,
                          overwrite ? fs::copy_options::overwrite_existing
                                    : fs::copy_options::none,
                          copyError);
        return copyError;
    };

    if (const auto copyError = seedFile("smartlight-config.ini",
                                        dataDirectory / "config.ini", true)) {
        std::fprintf(stderr, "Cannot initialize config.ini: %s\n",
                     copyError.message().c_str());
        return 127;
    }
    if (const auto copyError = seedFile("smartlight-schema.sql",
                                        dataDirectory / "database/schema.sql", false)) {
        std::fprintf(stderr, "Cannot initialize schema.sql: %s\n",
                     copyError.message().c_str());
        return 127;
    }
    if (chdir(dataDirectory.c_str()) != 0) {
        std::fprintf(stderr, "Cannot enter %s: %s\n",
                     dataDirectory.c_str(), std::strerror(errno));
        return 127;
    }

    const std::string dashboardString = dashboard.string();
    constexpr int maximumRestarts = 3;
    for (int attempt = 0; attempt <= maximumRestarts; ++attempt) {
        int errorPipe[2];
        if (pipe(errorPipe) != 0) return 127;
        const pid_t child = fork();
        if (child == 0) {
            close(errorPipe[0]);
            dup2(errorPipe[1], STDERR_FILENO);
            close(errorPipe[1]);
            prctl(PR_SET_PDEATHSIG, SIGTERM);
            argv[0] = const_cast<char *>(dashboardString.c_str());
            execv(dashboardString.c_str(), argv);
            _exit(127);
        }
        close(errorPipe[1]);
        if (child < 0) { close(errorPipe[0]); return 127; }
        FILE *stream = fdopen(errorPipe[0], "r");
        char line[4096];
        while (stream != nullptr && std::fgets(line, sizeof(line), stream)) {
            const std::string message(line);
            if (message.find("libQt6Qml.so.6: no version information available") ==
                std::string::npos) std::fputs(line, stderr);
        }
        if (stream != nullptr) std::fclose(stream);
        int status = 0;
        if (waitpid(child, &status, 0) < 0) return 127;
        if (WIFEXITED(status) && WEXITSTATUS(status) == 0) return 0;
        const bool crashed = WIFSIGNALED(status) ||
            (WIFEXITED(status) && WEXITSTATUS(status) >= 128);
        if (!crashed || attempt == maximumRestarts)
            return WIFEXITED(status) ? WEXITSTATUS(status)
                                    : 128 + WTERMSIG(status);
        std::fprintf(stderr, "UI crashed; restarting (%d/%d)\n",
                     attempt + 1, maximumRestarts);
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    return 127;
}
