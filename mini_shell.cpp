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

// Ctrl + C Blocker COMMAND # for windows and linux with macOs

void DisableExitHotkey()
{
    signal(SIGINT, SIG_IGN);

#ifndef _WIN32
    signal(SIGTSTP, SIG_IGN);
#endif
}

using namespace std;
namespace filesystem = std::filesystem;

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

// Find Open Folder COMMAND

string make_prompt(const filesystem::path &current, const filesystem::path &home)
{
    const string home_str = home.lexically_normal().string();
    const string curr_str = current.lexically_normal().string();

    if (curr_str == home_str)
        return "\033[32mMINI-SHELL ~ $ \033[0m";

    if (curr_str.starts_with(home_str + "/"))
        return "\033[32mMINI-SHELL ~" + curr_str.substr(home_str.size()) + " $ \033[0m";

    return "\033[32mMINI-SHELL " + curr_str + " $ \033[0m";
}

// Open Folder COMMAND

string open_folder(const string &arg, const filesystem::path &home)
{
    filesystem::path target = arg;
    if (arg == "~")
        target = home;
    else if (arg.starts_with("~/"))
        target = home / arg.substr(2);

    error_code ec;
    if (!filesystem::exists(target, ec) || ec)
    {
        cerr << "cd: no such path: " << arg << '\n';
        return make_prompt(filesystem::current_path(), home);
    }

    if (!filesystem::is_directory(target, ec) || ec)
    {
        cerr << "cd: not a directory: " << arg << '\n';
        return make_prompt(filesystem::current_path(), home);
    }

    filesystem::current_path(target, ec);
    if (ec)
    {
        cerr << "cd: " << ec.message() << '\n';
        return make_prompt(filesystem::current_path(), home);
    }

    return make_prompt(filesystem::current_path(), home);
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
    ofstream file(filename, ios::app);
    return static_cast<bool>(file);
}

// clear COMMAND

void clearTerm()
{
    system("clear");
}

// Current Folder PATH COMMAND

void print_pwd()
{
    cout << filesystem::current_path().string() << "\n";
}

// List folder COMMAND

void cmd_ls(const filesystem::path &target = filesystem::current_path())
{
    error_code ec;
    filesystem::directory_iterator it(target, ec);

    if (ec)
    {
        cout << "\033[31mls: " << ec.message() << "\033[0m\n";
        return;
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

    const filesystem::path home = getHome();
    error_code ec;
    filesystem::current_path(home, ec);
    if (ec)
    {
        cerr << "Could not change to home directory: " << ec.message() << '\n';
        return 1;
    }

    string start_shell = make_prompt(filesystem::current_path(), home);

    while (true)
    {
        cout << start_shell;

        string input_line;
        if (!getline(cin, input_line))
        {
            cout << '\n';
            break;
        }

        istringstream iss(input_line);
        string command, arg;
        if (!(iss >> command))
            continue;

        if (command == "cd")
        {
            if (iss >> quoted(arg))
                start_shell = open_folder(arg, home);
            else
                cerr << "cd: path required\n";
        }
        else if (command == "open")
        {
            if (!(iss >> quoted(arg)))
            {
                cerr << "open: filename required\n";
                continue;
            }

            string text_file;
            cout << "write one line to append: ";
            if (!getline(cin, text_file))
                break;
            if (!open_file(arg, text_file))
                cerr << "open: could not write file: " << arg << '\n';
        }
        else if (command == "cat")
        {
            if (!(iss >> quoted(arg)))
                cerr << "cat: filename required\n";
            else if (!CatCommand(arg))
                cerr << "cat: could not read file: " << arg << '\n';
        }
        else if (command == "set-home")
        {
            filesystem::current_path(home, ec);
            if (ec)
                cerr << "set-home: " << ec.message() << '\n';
            else
                start_shell = make_prompt(filesystem::current_path(), home);
        }
        else if (command == "ls")
            cmd_ls();
        else if (command == "pwd")
            print_pwd();
        else if (command == "clear")
            clearTerm();
        else if (command == "touch")
        {
            if (!(iss >> quoted(arg)))
                cerr << "touch: filename required\n";
            else if (!create_file(arg))
                cerr << "touch: could not create file: " << arg << '\n';
        }
        else if (command == "mkdir")
        {
            if (!(iss >> quoted(arg)))
                cerr << "mkdir: directory name required\n";
            else if (!Create_Directory(arg))
                cerr << "mkdir: could not create directory: " << arg << '\n';
        }
        else if (command == "app")
        {
            if (!(iss >> quoted(arg)))
                cerr << "app: program name required\n";
            else if (!AppOpener::open(arg))
                cerr << "app: could not start: " << arg << '\n';
            else
                cout << "Started: " << arg << '\n';
        }
        else if (command == "rm")
        {
            if (!(iss >> quoted(arg)))
                cerr << "rm: path required\n";
            else if (!RemoveItems(arg))
                cerr << "rm: could not remove: " << arg << '\n';
        }
        else if (command == "exit")
        {
            cout << lines_char << "\nYou exited successfully\n" << lines_char << '\n';
            return 0;
        }
        else
            cerr << "Unknown command: " << command << '\n';
    }

    return 0;
}