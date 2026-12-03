<div align="center">

# `gsh`

### ZERO-BLOAT C++20 LINUX SHELL

[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](#)
[![Linux](https://img.shields.io/badge/Platform-Linux%20%7C%20POSIX-FCC624?style=for-the-badge&logo=linux&logoColor=black)](#)
[![Release](https://img.shields.io/badge/Release-v1.0.0-00FF88?style=for-the-badge)](#)
[![Author](https://img.shields.io/badge/Author-ScuizzyBytes-ff0055?style=for-the-badge)](https://github.com/ScuizzyBytes)

> **BORN NOT TO BE AVERAGE.** Кастомный Linux-шелл на чистом **C++20** поверх POSIX API и `std::filesystem` — прямой контроль над процессами, строгая проверка ошибок и никакой лишней тяжести.

</div>

---

<div align="center">

## ARCHITECTURE

</div>

```text
+-------------------------------------------------------------------+
|                            gsh v1.0.0                             |
+-------------------------------------------------------------------+
        |
        v
+-------------------------------------------------------------------+
|  Input & Tokenizer    | std::istringstream + std::quoted          |
+-------------------------------------------------------------------+
        |
        +-----------------------+-----------------------+
        v                       v                       v
+-------------------+   +-------------------+   +-------------------+
|  Filesystem       |   |  Signals & PIDs   |   |  Error Guards     |
|  std::filesystem  |   |  POSIX kill()     |   |  try/catch        |
|  cd / cd ~ / cd - |   |  std::stoi        |   |  errno (ESRCH,    |
|  pwd              |   |  SIGKILL / etc.   |   |  EPERM)           |
+-------------------+   +-------------------+   +-------------------+