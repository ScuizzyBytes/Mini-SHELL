#pragma once

#include <cstdlib>
#include <iostream>
#include <string>

#if defined(__unix__) || defined(__APPLE__)
#include <sys/wait.h>
#endif

class PythonFileRunner {
public:
    bool runPythonFile(const std::string& filePath,
                       const std::string& pythonExe = "python3") const {
        std::string command = "\"" + pythonExe + "\" \"" + filePath + "\"";
        int rawStatus = std::system(command.c_str());

        if (rawStatus == -1) {
            std::cerr << "Error: Failed to invoke shell.\n";
            return false;
        }

#if defined(__unix__) || defined(__APPLE__)
        if (WIFEXITED(rawStatus)) {
            int exitCode = WEXITSTATUS(rawStatus);
            if (exitCode != 0) {    
                std::cerr << "Error: Python exited with code " << exitCode << ".\n";
                return false;
            }
            return true;
        }
        std::cerr << "Error: Python terminated abnormally.\n";
        return false;
#else
        if (rawStatus != 0) {
            std::cerr << "Error: Failed to execute Python file.\n";
            return false;
        }
        return true;
#endif
    }
};