/*
 * OpenKal - an open source KalOnline client and server.
 * Copyright (C) 2026 OpenKal contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#pragma once

#include <cstdint>
#include <future>
#include <string>

namespace openkal::client {

    /** Notices edited game data when the player switches back to the game window. */
    class ContentWatcher {
      public:
        /** Remembers the current state of every file below a folder.
         * @param root Loose configuration directory.
         */
        explicit ContentWatcher(std::string root);

        /** Checks for edits; call once per frame.
         * @return True once the files differ from the remembered state.
         */
        [[nodiscard]] bool changed();

      private:
        std::string m_root;
        std::uint64_t m_original = 0;
        std::future<std::uint64_t> m_scan;
        bool m_have_original = false;
        bool m_focused = true;
        bool m_rescan = false;
    };

}  // namespace openkal::client
