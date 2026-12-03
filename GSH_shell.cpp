// IMPORTENT INCLUDES

#include <iostream>
#include <string>
#include <filesystem>
#include <cstdlib>
#include <fstream>
#include <vector>
#include <csignal>
#include "AppOpener.h"
#include <sstream>
#include <iomanip>
#include <system_error>
#include <cerrno>
#include <cstring>
#include <spawn.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include "python_file_runner.h"
#include "G++_code_runner.h"

// Ctrl + C Blocker COMMAND # for windows and linux with macOs

void DisableExitHotkey()
{
    signal(SIGINT, SIG_IGN);

#ifndef _WIN32
    signal(SIGTSTP, SIG_IGN);
#endif
}

using namespace std;

// Just give a fuck

void applyChangeCommandIndex(bool is_up, const vector<string> &history, int &hist_idx, string &line, string &draft)
{
    if (history.empty())
    {
        return;
    }

    const int end_idx = static_cast<int>(history.size());

    if (is_up && hist_idx > 0)
    {
        if (end_idx == hist_idx)
        {
            draft = line;
        }

        --hist_idx;
        line = history[static_cast<size_t>(hist_idx)];
    }
    else if (!is_up && hist_idx < end_idx)
    {
        ++hist_idx;
        line = (hist_idx == end_idx) ? draft : history[static_cast<size_t>(hist_idx)];
    }
}

class TerminalInputMode
{
public:
    TerminalInputMode() : active(false)
    {
        if (!isatty(STDIN_FILENO) || tcgetattr(STDIN_FILENO, &original) == -1)
            return;

        termios input_mode = original;
        input_mode.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO));
        input_mode.c_cc[VMIN] = 1;
        input_mode.c_cc[VTIME] = 0;
        active = tcsetattr(STDIN_FILENO, TCSANOW, &input_mode) == 0;
    }

    ~TerminalInputMode()
    {
        if (active)
            tcsetattr(STDIN_FILENO, TCSANOW, &original);
    }

    bool is_active() const { return active; }

private:
    termios original{};
    bool active;
};

bool read_command_line(const string &prompt, const vector<string> &history, string &line)
{
    TerminalInputMode terminal_mode;
    cout << prompt << flush;

    if (!terminal_mode.is_active())
    {
        if (!getline(cin, line))
        {
            cout << '\n';
            return false;
        }
        return true;
    }

    int history_index = static_cast<int>(history.size());
    string draft;
    while (true)
    {
        char ch;
        if (!cin.get(ch))
        {
            cout << '\n';
            return false;
        }

        if (ch == '\n' || ch == '\r')
        {
            cout << '\n';
            return true;
        }

        if (ch == '\x04')
        {
            cout << '\n';
            return !line.empty();
        }

        if (ch == '\x1b') // Arrow keys send ESC followed by '[' and a direction.
        {
            char bracket, direction;
            if (!cin.get(bracket) || !cin.get(direction))
            {
                cout << '\n';
                return false;
            }

            const string previous_line = line;
            if (bracket == '[' && direction == 'A')
                applyChangeCommandIndex(true, history, history_index, line, draft);
            else if (bracket == '[' && direction == 'B')
                applyChangeCommandIndex(false, history, history_index, line, draft);

            if (line != previous_line)
                cout << '\r' << "\033[K" << prompt << line << flush;
            continue;
        }

        if (ch == '\x7f' || ch == '\b') // Backspace
        {
            if (!line.empty())
            {
                size_t erase_from = line.size() - 1;
                while (erase_from > 0 &&
                       (static_cast<unsigned char>(line[erase_from]) & 0xC0) == 0x80)
                    --erase_from;

                const size_t erased_bytes = line.size() - erase_from;
                line.erase(erase_from);
                for (size_t i = 0; i < erased_bytes; ++i)
                    cout << "\b \b";
                cout << flush;
            }
            continue;
        }

        if (ch == '\x15') // Ctrl+U clears the current input line.
        {
            line.clear();
            cout << '\r' << "\033[K" << prompt << flush;
            continue;
        }

        const unsigned char value = static_cast<unsigned char>(ch);
        if (value >= 0x20 && value != 0x7f)
        {
            line.push_back(ch);
            cout.put(ch).flush();
        }
    }
}

// Find Open Folder COMMAND

string make_prompt(const filesystem::path &current, const filesystem::path &home, bool last_command_succeeded)
{
    const string home_str = home.lexically_normal().string();
    const string curr_str = current.lexically_normal().string();
    string prompt;

    if (curr_str == home_str)
        prompt = "gsh ~ $ ";
    else if (curr_str.rfind(home_str + "/") == 0)
        prompt = "gsh ~" + curr_str.substr(home_str.size()) + " $ ";
    else
        prompt = "gsh " + curr_str + " $ ";

    return string(last_command_succeeded ? "\033[32m" : "\033[31m") + prompt + "\033[0m";
}

bool run_as_root(const string &command)
{
    vector<char> shell_command(command.begin(), command.end());
    shell_command.push_back('\0');

    char sudo_name[] = "sudo";
    char option_separator[] = "--";
    char shell_name[] = "sh";
    char shell_option[] = "-c";
    char *arguments[] = {
        sudo_name,
        option_separator,
        shell_name,
        shell_option,
        shell_command.data(),
        nullptr};

    posix_spawnattr_t attributes;
    int error = posix_spawnattr_init(&attributes);
    if (error != 0)
    {
        cerr << "root: " << strerror(error) << '\n';
        return false;
    }

    sigset_t default_signals;
    sigemptyset(&default_signals);
    sigaddset(&default_signals, SIGINT);
    sigaddset(&default_signals, SIGTSTP);
    error = posix_spawnattr_setsigdefault(&attributes, &default_signals);
    if (error == 0)
        error = posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSIGDEF);

    pid_t child = -1;
    if (error == 0)
        error = posix_spawnp(&child, "sudo", nullptr, &attributes, arguments, environ);
    posix_spawnattr_destroy(&attributes);

    if (error != 0)
    {
        cerr << "root: could not start sudo: " << strerror(error) << '\n';
        return false;
    }

    int status = 0;
    pid_t waited;
    do
    {
        waited = waitpid(child, &status, 0);
    } while (waited == -1 && errno == EINTR);

    if (waited == -1)
    {
        cerr << "root: could not wait for command: " << strerror(errno) << '\n';
        return false;
    }
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0)
        return true;

    if (WIFEXITED(status))
        cerr << "root: command failed with exit code " << WEXITSTATUS(status) << '\n';
    else if (WIFSIGNALED(status))
        cerr << "root: command stopped by signal " << WTERMSIG(status) << '\n';
    return false;
}

// Open Folder COMMAND

void open_folder(const string &arg, const filesystem::path &home, bool &succeeded)
{
    filesystem::path target = arg;
    if (arg == "~")
        target = home;
    else if (arg.rfind("~/") == 0)
        target = home / arg.substr(2);

    error_code ec;
    if (!filesystem::exists(target, ec) || ec)
    {
        cerr << "gsh cd: no such path: " << arg << '\n';
        succeeded = false;
        return;
    }

    if (!filesystem::is_directory(target, ec) || ec)
    {
        cerr << "gsh cd: not a directory: " << arg << '\n';
        succeeded = false;
        return;
    }

    filesystem::current_path(target, ec);
    if (ec)
    {
        cerr << "gsh cd: " << ec.message() << '\n';
        succeeded = false;
    }
}

// Set-Home COMMAND

filesystem::path getHome()
{
    const char *HomeEnv = getenv("HOME");

    if (HomeEnv != nullptr)
    {
        filesystem::path homepath(HomeEnv);
        if (filesystem::exists(homepath) && filesystem::is_directory(homepath))
        {
            return homepath;
        }
    }

    return filesystem::current_path();
}

// Open Folder COMMAND

bool open_file(const string &filename, const string &text)
{
    ofstream file(filename, ios::app);
    if (!file)
        return false;

    file << text << "\n";
    return static_cast<bool>(file);
}

// touch COMMAND

bool create_file(const string &filename)
{
    error_code ec;
    filesystem::path target(filename);

    if (filesystem::exists(target, ec) && !ec)
    {
        filesystem::last_write_time(target, filesystem::file_time_type::clock::now(), ec);
        return !ec;
    }

    if (ec)
        return false;

    ofstream file(target, ios::app);
    return static_cast<bool>(file);
}

// clear COMMAND

bool clearTerm()
{
    return system("clear") == 0;
}

// Current Folder PATH COMMAND

void print_pwd()
{
    cout << filesystem::current_path().string() << "\n";
}

// List folder COMMAND

bool cmd_ls(const filesystem::path &target = filesystem::current_path())
{
    error_code ec;
    filesystem::directory_iterator it(target, ec);

    if (ec)
    {
        cerr << "ls: " << ec.message() << '\n';
        return false;
    }

    for (const auto &entry : it)
    {
        string name = entry.path().filename().string();

        if (entry.is_directory(ec))
        {
            cout << "\033[34m" << name << "/\033[0m  ";
        }
        else
        {
            cout << "\033[35m" << name << "  \033[0m";
        }
    }
    cout << "\n";
    return !ec;
}

// rm <item> COMMAND

bool RemoveItems(const string &nameItem)
{
    error_code ec;
    const bool removed = filesystem::remove(nameItem, ec);
    return removed && !ec;
}

// mkdir <directory> COMMAND

bool Create_Directory(const string &nameDirectory)
{
    error_code ec;
    const bool created = filesystem::create_directory(nameDirectory, ec);
    return created && !ec;
}

// cat <file> COMMAND

bool CatCommand(const string &filename)
{
    ifstream file(filename);
    if (!file)
        return false;

    string line;
    while (getline(file, line))
        cout << line << "\n";

    return !file.bad();
}

// main function COMMAND

int main()
{
    DisableExitHotkey();

    string lines_char(30, '=');
    string help_lines(61, '=');
    string header = "Welcome to GSH (Genius Shell) - A simple shell implementation";

    const filesystem::path home = getHome();
    error_code ec;
    filesystem::current_path(home, ec);
    if (ec)
    {
        cerr << "Could not change to home directory: " << ec.message() << '\n';
        return 1;
    }

    bool last_command_succeeded = true;
    vector<string> command_history;

    cout << "\033[1;36m" << help_lines << "\033[0m\n"
         << "\033[1;32m" << header << "\033[0m\n"
         << "\033[1;36m" << help_lines << "\033[0m\n";

    while (true)
    {
        string input_line;
        const string prompt = make_prompt(filesystem::current_path(), home, last_command_succeeded);
        if (!read_command_line(prompt, command_history, input_line))
            break;

        if (!input_line.empty())
            command_history.push_back(input_line);

        istringstream iss(input_line);
        string command, arg;
        if (!(iss >> command))
            continue;

        last_command_succeeded = true;

        if (command == "cd")
        {
            if (iss >> quoted(arg))
                open_folder(arg, home, last_command_succeeded);
            else
            {
                cerr << "gsh cd: path required\n";
                last_command_succeeded = false;
            }
        }
        else if (command == "open")
        {
            if (!(iss >> quoted(arg)))
            {
                cerr << "gsh open: filename required\n";
                last_command_succeeded = false;
                continue;
            }

            string text_file;
            cout << "write one line to append: ";
            if (!getline(cin, text_file))
                break;
            if (!open_file(arg, text_file))
            {
                cerr << "gsh open: could not write file: " << arg << '\n';
                last_command_succeeded = false;
            }
        }
        else if (command == "cat")
        {
            if (!(iss >> quoted(arg)))
            {
                cerr << "gsh cat: filename required\n";
                last_command_succeeded = false;
            }
            else if (!CatCommand(arg))
            {
                cerr << "gsh cat: could not read file: " << arg << '\n';
                last_command_succeeded = false;
            }
        }
        else if (command == "help")
        {
            cout << "\033[1;36m" << help_lines << "\033[0m\n";
            cout << "Available commands:\n";
            cout << "cd <path>       - Change directory\n";
            cout << "open <file>     - Open a file and append text\n";
            cout << "cat <file>      - Display the contents of a file\n";
            cout << "echo <text>     - Print text to the console\n";
            cout << "set-home        - Set the current directory as home\n";
            cout << "ls [path]       - List files and directories\n";
            cout << "pwd             - Print the current working directory\n";
            cout << "clear           - Clear the terminal screen\n";
            cout << "touch <file>    - Create an empty file\n";
            cout << "mkdir <dir>     - Create a new directory\n";
            cout << "app <program>   - Open an application\n";
            cout << "rm <item>       - Remove a file or directory\n";
            cout << "root <command>  - Run a command with sudo privileges\n";
            cout << "exit            - Exit the shell\n";
            cout << "\033[1;36m" << help_lines << "\033[0m\n";
        }
        else if (command == "mv")
        {
            string source, destination;
            if (!(iss >> quoted(source) >> quoted(destination)))
            {
                cerr << "gsh mv: source and destination required\n";
                last_command_succeeded = false;
                continue;
            }
            else
            {
                error_code ec;
                filesystem::rename(source, destination, ec);
                if (ec)
                {
                    cerr << "gsh mv: could not move: " << source << " to " << destination << ": " << ec.message() << '\n';
                    last_command_succeeded = false;
                }
            }
        }
        else if (command == "rn") {
            string newname, oldname;
            if (!(iss >> quoted(oldname) >> quoted(newname))) {
                cerr << "gsh rn: old name and new name required\n";
                last_command_succeeded = false;
                continue;
            } else {
                error_code ec;
                filesystem::rename(oldname, newname, ec);
                if (ec) {
                    cerr << "gsh rn: could not rename: " << oldname << " to " << newname << ": " << ec.message() << '\n';
                    last_command_succeeded = false;
                }
            }
        }
        else if (command == "cp")
        {
            string source, destination;
            if (!(iss >> quoted(source) >> quoted(destination)))
            {
                cerr << "gsh cp: source and destination required\n";
                last_command_succeeded = false;
                continue;
            }
            else
            {
                error_code ec;
                filesystem::copy(source, destination, ec);
                if (ec)
                {
                    cerr << "gsh cp: could not copy: " << source << " to " << destination << ": " << ec.message() << '\n';
                    last_command_succeeded = false;
                }
            }
        }
        else if (command == "echo")
        {
            string line;
            if (getline(iss, line))
            {
                cout << line << '\n';
            }
        }
        else if (command == "set-home")
        {
            filesystem::current_path(home, ec);
            if (ec)
            {
                cerr << "set-home: " << ec.message() << '\n';
                last_command_succeeded = false;
            }
        }
        else if (command == "ls")
        {
            if (iss >> quoted(arg))
                last_command_succeeded = cmd_ls(arg);
            else
                last_command_succeeded = cmd_ls();
        }
        else if (command == "pwd")
            print_pwd();
        else if (command == "clear")
        {
            if (!clearTerm())
            {
                cerr << "gsh clear: could not clear terminal\n";
                last_command_succeeded = false;
            }
        }
        else if (command == "touch")
        {
            if (!(iss >> quoted(arg)))
            {
                cerr << "gsh touch: filename required\n";
                last_command_succeeded = false;
            }
            else if (!create_file(arg))
            {
                cerr << "gsh touch: could not create file: " << arg << '\n';
                last_command_succeeded = false;
            }
        }
        else if (command == "mkdir")
        {
            if (!(iss >> quoted(arg)))
            {
                cerr << "gsh mkdir: directory name required\n";
                last_command_succeeded = false;
            }
            else if (!Create_Directory(arg))
            {
                cerr << "gsh mkdir: could not create directory: " << arg << '\n';
                last_command_succeeded = false;
            }
        }
        else if (command == "app")
        {
            if (!(iss >> quoted(arg)))
            {
                cerr << "gsh app: program name required\n";
                last_command_succeeded = false;
            }
            else if (!AppOpener::open(arg))
            {
                cerr << "gsh app: could not start: " << arg << '\n';
                last_command_succeeded = false;
            }
            else
                cout << "gsh app Started: " << arg << '\n';
        }
        else if (command == "python")
        {
            if (!(iss >> quoted(arg)))
            {
                cerr << "gsh python: file path required\n";
                last_command_succeeded = false;
            }
            else
            {
                PythonFileRunner pythonRunner;
                pythonRunner.runPythonFile(arg);
            }
        }
        else if (command == "gsh")
        {
            cout << "\033[1;36m" << help_lines << "\033[0m\n"
                 << "GSH (Genius Shell) - A simple shell implementation\n"
                 << "Version: 0.2.0\n";
        }
        else if (command == "stat") {
            if (!(iss >> quoted(arg))) {
                cerr << "gsh stat file: file path required\n";
                last_command_succeeded = false;
            } else {
                error_code ec;
                filesystem::file_status status = filesystem::status(arg, ec);
                if (ec) {
                    cerr << "gsh stat file: could not retrieve status for: " << arg << ": " << ec.message() << '\n';
                    last_command_succeeded = false;
                } else {
                    cout << "File: " << arg << "\n";
                    cout << "Type: " << (status.type() == filesystem::file_type::regular ? "Regular File" :
                                         status.type() == filesystem::file_type::directory ? "Directory" :
                                         status.type() == filesystem::file_type::symlink ? "Symbolic Link" : "Other") << "\n";
                    cout << "Size: " << filesystem::file_size(arg, ec) << " bytes\n";
                    cout << "Permissions: "
                         << ((status.permissions() & filesystem::perms::owner_read) != filesystem::perms::none ? 'r' : '-')
                         << ((status.permissions() & filesystem::perms::owner_write) != filesystem::perms::none ? 'w' : '-')
                         << ((status.permissions() & filesystem::perms::owner_exec) != filesystem::perms::none ? 'x' : '-') << "\n";
                }
            }
        }
        else if (command == "g++")
        {
            if (!(iss >> quoted(arg)))
            {
                cerr << "gsh g++: file path required\n";
                last_command_succeeded = false;
            }
            else
            {
                GPPCodeRunner gppRunner;
                gppRunner.runGPPCode(arg);
            }
        }
        else if (command == "kill") {
            if (!(iss >> quoted(arg))) {
                cerr << "gsk kill: failed to read PID\n";
                last_command_succeeded = false;
            }
            else {
                try {
                    int pid = stoi(arg);
                    if (kill(pid, SIGKILL) == 0) {
                        cout << "signal SIGKILL sentot procces: " << pid << "\n";
                        last_command_succeeded = true;
                    }
                    else if (errno == ESRCH) {
                        cerr << "gsh kill: no such process with PID " << pid << '\n';
                        last_command_succeeded = false;
                    }
                    else if (errno == EPERM) {
                        cerr << "gsh kill: permission denied to send signal to PID " << pid << '\n';
                        last_command_succeeded = false;
                    }
                    else {
                        cerr << "gsh kill: failed to send signal to PID " << pid << ": " << strerror(errno) << '\n';
                        last_command_succeeded = false;
                    }
                }
                catch (const std::invalid_argument&) {
                    cerr << "gsh kill: invalid PID\n";
                    last_command_succeeded = false;
                }
                catch (const std::out_of_range&) {
                    cerr << "gsh kill: PID out of range\n";
                    last_command_succeeded = false;
                }
            }
        }
        else if (command == "rm")
        {
            if (!(iss >> quoted(arg)))
            {
                cerr << "gsh rm: path required\n";
                last_command_succeeded = false;
            }
            else if (!RemoveItems(arg))
            {
                cerr << " gsh rm: could not remove: " << arg << '\n';
                last_command_succeeded = false;
            }
        }
        else if (command == "exit")
        {
            cout << lines_char << "\nYou exited successfully\n"
                 << lines_char << '\n';
            return 0;
        }
        else
        {
            cerr << "gsh Unknown command: " << command << '\n';
            last_command_succeeded = false;
        }
    }

    return 0;
}