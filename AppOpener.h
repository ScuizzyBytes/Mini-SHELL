#pragma once

#include <csignal>
#include <spawn.h>
#include <string>
#include <vector>
#include <sys/types.h>

extern "C" char **environ;

class AppOpener {
public:
    static bool open(const std::string &app) {
        if (app.empty()) {
            return false;
        }

        // Let the operating system reap launched applications after they exit.
        std::signal(SIGCHLD, SIG_IGN);

        std::vector<char> executable(app.begin(), app.end());
        executable.push_back('\0');
        char *arguments[] = {executable.data(), nullptr};
        pid_t process_id = 0;

        // Spawn directly; do not pass user input through a shell command.
        return posix_spawnp(
                   &process_id,
                   executable.data(),
                   nullptr,
                   nullptr,
                   arguments,
                   environ) == 0;
    }
};
