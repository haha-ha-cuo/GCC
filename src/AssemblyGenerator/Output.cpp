#include "AssemblyGenerator/Output.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace fs = std::filesystem;

static fs::path outputPath(const char *input, const char *requested, const char *extension) {
    fs::path path;
    if (requested) {
        path = requested;
    } else {
        path = input ? fs::path(input).filename() : fs::path("a");
        path.replace_extension(extension);
    }
    if (!path.has_parent_path()) {
        auto root = fs::current_path();
        // CLion 的默认工作目录有时是 cmake-build-debug 或 cmake-build-release。
        if (root.filename().string().find("cmake-build-") == 0 &&
            fs::exists(root / "CMakeCache.txt")) {
            root = root.parent_path();
        }
        path = root / "build" / path;
    }
    path = fs::absolute(path);
    if (input && fs::exists(path) && fs::equivalent(path, input)) {
        throw std::runtime_error("refusing to overwrite the input file");
    }
    return path;
}

static void writeFile(const fs::path &path, const std::string &assembly) {
    std::ofstream file(path, std::ios::binary);
    file << assembly;
    file.close();
    if (!file)
        throw std::runtime_error("cannot write assembly to " + path.string());
}

void writeAssembly(const std::string &assembly, const char *input, const char *output) {
    const auto path = outputPath(input, output, ".s");
    fs::create_directories(path.parent_path());
    writeFile(path, assembly);
    if (!output)
        std::cout << assembly;
}

void buildExecutable(const std::string &assembly, const char *input, const char *requested) {
#ifdef _WIN32
    const auto output = outputPath(input, requested, ".exe");
    if (_wcsicmp(output.extension().c_str(), L".exe") != 0) {
        throw std::runtime_error("the --exe output must have an .exe extension");
    }
    fs::create_directories(output.parent_path());
    // 每次构建使用独立的临时文件，即使链接失败也清理本次生成的汇编。
    struct TemporaryAssembly {
        wchar_t name[MAX_PATH]{};
        TemporaryAssembly() {
            if (!GetTempFileNameW(fs::temp_directory_path().c_str(), L"gcc", 0, name)) {
                throw std::runtime_error("cannot create temporary assembly file");
            }
        }
        ~TemporaryAssembly() {
            DeleteFileW(name);
        }
    } temp;
    writeFile(temp.name, assembly);

    // 指定绝对路径，避免在 Windows 上把本项目的 GCC.exe 当成工具链的 gcc.exe。
    const auto driver = fs::u8path(ASSEMBLER_DRIVER).make_preferred().wstring();
    std::wstring command =
        L"\"" + driver + L"\" -x assembler \"" + temp.name + L"\" -o \"" + output.wstring() + L"\"";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(driver.c_str(), command.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr,
                        &startup, &process)) {
        throw std::runtime_error("cannot start " ASSEMBLER_DRIVER " (Windows error " +
                                 std::to_string(GetLastError()) + ")");
    }
    CloseHandle(process.hThread);
    DWORD status = 1;
    const bool finished = WaitForSingleObject(process.hProcess, INFINITE) == WAIT_OBJECT_0 &&
                          GetExitCodeProcess(process.hProcess, &status);
    CloseHandle(process.hProcess);
    if (!finished || status != 0)
        throw std::runtime_error("assembly or linking failed");
#else
    throw std::runtime_error("--exe requires a Windows x64 MinGW toolchain");
#endif
}
