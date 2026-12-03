#pragma once

#include <cstdlib>
#include <iostream>

using namespace std;

class GPPCodeRunner {
public:
    bool runGPPCode(const std::string& filePath) const {
        std::string command = "g++ \"" + filePath + "\" -o temp_executable && ./temp_executable";
        int rawStatus = std::system(command.c_str());

        if (rawStatus == -1) {
            std::cerr << "Error: Failed to invoke shell.\n";
            return false;
        }
        return true;
    }
};