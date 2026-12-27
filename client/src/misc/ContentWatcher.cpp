/*
 * OpenKal - an open source KalOnline client and server.
 * Copyright (C) 2026 OpenKal contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#include "openkal/client/ContentWatcher.h"

#include <chrono>
#include <filesystem>
#include <functional>
#include <utility>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace openkal::client {
    namespace {

        [[nodiscard]] std::uint64_t fingerprint(const std::string& root) {
            std::uint64_t total = 0;
            std::error_code error;
            std::filesystem::recursive_directory_iterator it(root, error);
            for (; !error && it != std::filesystem::recursive_directory_iterator();
                 it.increment(error)) {
                std::error_code file_error;
                if (!it->is_regular_file(file_error)) {
                    continue;
                }
                std::uint64_t file = std::hash<std::string>{}(it->path().string());
                file = file * 31 + static_cast<std::uint64_t>(it->file_size(file_error));
                file = file * 31 + static_cast<std::uint64_t>(
                                       it->last_write_time(file_error).time_since_epoch().count());
                // Summing keeps the result independent of directory order.
                total += file;
            }
            return total;
        }

        [[nodiscard]] bool game_has_focus() {
#if defined(_WIN32)
            DWORD process = 0;
            GetWindowThreadProcessId(GetForegroundWindow(), &process);
            return process == GetCurrentProcessId();
#else
            return true;
#endif
        }

    }  // namespace

    ContentWatcher::ContentWatcher(std::string root)
        : m_root(std::move(root)), m_scan(std::async(std::launch::async, fingerprint, m_root)) {}

    bool ContentWatcher::changed() {
        const bool focused = game_has_focus();
        m_rescan = m_rescan || (focused && !m_focused);
        m_focused = focused;
        if (m_scan.valid()) {
            if (m_scan.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
                return false;
            }
            const std::uint64_t current = m_scan.get();
            if (m_have_original) {
                return current != m_original;
            }
            m_original = current;
            m_have_original = true;
        }
        if (m_rescan) {
            m_rescan = false;
            m_scan = std::async(std::launch::async, fingerprint, m_root);
        }
        return false;
    }

}  // namespace openkal::client
