/*
 * OpenKal - an open source KalOnline client and server.
 * Copyright (C) 2026 OpenKal contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "openkal/client/ClientApplication.h"

#include <iostream>

#if defined(_WIN32)
#include <cstdio>
#include <cstdlib>
#include <string>
#include <windows.h>

// Ask laptops with two graphics chips to use the faster one.
extern "C" {
__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) DWORD AmdPowerXpressRequestHighPerformance = 1;
}

namespace {
    /** Runs from the program's own folder, logs to a file and uses the profile stored there. */
    void prepare_windows() {
        std::wstring path(32768, L'\0');
        path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
        SetCurrentDirectoryW(path.substr(0, path.find_last_of(L'\\')).c_str());
        CreateDirectoryW(L"save", nullptr);
        if (std::freopen("save/openkal.log", "w", stdout) &&
            std::freopen("save/openkal-details.log", "w", stderr)) {
            std::setvbuf(stderr, nullptr, _IONBF, 0);
        }
        if (!std::getenv("OPENKAL_PROFILE")) {
            _putenv_s("OPENKAL_PROFILE", "openkal.profile");
        }
    }
}  // namespace
#endif

int main(int argc, char** argv) {
#if defined(_WIN32)
    prepare_windows();
    if (GetFileAttributesW(L"data") == INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesW(L"map") == INVALID_FILE_ATTRIBUTES) {
        MessageBoxW(nullptr,
                    L"The game data is not in this folder yet.\n\n"
                    L"Unzip the Game data zip into the same folder as OpenKal.exe, "
                    L"then start the game again.",
                    L"OpenKal",
                    MB_OK | MB_ICONINFORMATION);
        return 1;
    }
#endif
    std::cout << "OpenKal Version " OPENKAL_VERSION "\n"
              << "-------------------------------------------------------------\n"
              << "Engine: " OPENKAL_ENGINE_NAME "\n"
              << std::flush;

    openkal::client::ClientApplication client;
    const int result = client.run(argc, argv);
#if defined(_WIN32)
    if (result != 0) {
        MessageBoxW(nullptr,
                    L"OpenKal could not start or stopped with an error.\n\n"
                    L"Details are in save\\openkal-details.log.",
                    L"OpenKal",
                    MB_OK | MB_ICONERROR);
    }
#endif
    return result;
}
